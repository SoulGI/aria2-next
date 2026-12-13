/* Copyright (C) 2026 aria2-next contributors. GPL-2.0-or-later. */
#include "http/SlowSpeedWatch.h"

#include <doctest/doctest.h>

#include <optional>

using aria2::Clock;
using aria2::http::SlowSpeedWatch;
using namespace std::chrono_literals;

namespace {

constexpr auto halfSecond = 500ms;
constexpr int64_t floor = 1 << 20; // 1 MiB/s

// Feeds `bytes` every half second, judging a `seconds` window, up to `ticks`
// times, and answers when the watch asked for a reconnect. `now` is left on
// the tick that answered.
std::optional<Clock::time_point> run(SlowSpeedWatch& watch,
                                     Clock::time_point& now, int64_t bytes,
                                     int seconds, int ticks = 400)
{
  for (int tick = 0; tick < ticks; ++tick) {
    if (watch.observe(now, bytes, floor, seconds)) {
      return now;
    }
    now += halfSecond;
  }
  return std::nullopt;
}

} // namespace

TEST_CASE("a download that stays under the floor reconnects after one window")
{
  SlowSpeedWatch watch;
  auto now = Clock::time_point{};
  // 1 KiB every half second is 2 KiB/s, far under the floor.
  const auto fired = run(watch, now, 1024, 10);
  REQUIRE(fired.has_value());
  CHECK(*fired - Clock::time_point{} == 10s);
}

TEST_CASE("the window lasts as long as the caller asks")
{
  SlowSpeedWatch watch;
  auto now = Clock::time_point{};
  const auto fired = run(watch, now, 1024, 3);
  REQUIRE(fired.has_value());
  CHECK(*fired - Clock::time_point{} == 3s);
}

TEST_CASE("a download above the floor is left alone")
{
  SlowSpeedWatch watch;
  auto now = Clock::time_point{};
  CHECK_FALSE(run(watch, now, 4 << 20, 10).has_value()); // 8 MiB/s for 200 s
}

TEST_CASE("the window averages its whole length")
{
  SlowSpeedWatch watch;
  auto now = Clock::time_point{};
  // Nine seconds at 2 KiB/s and one at 1 MiB/s average 309 KiB/s: under.
  CHECK_FALSE(run(watch, now, 1024, 10, 18).has_value());
  const auto fired = run(watch, now, 1 << 20, 10, 3);
  REQUIRE(fired.has_value());
  CHECK(*fired - Clock::time_point{} == 10s);
}

TEST_CASE("a download that stays slow reconnects every interval")
{
  SlowSpeedWatch watch;
  auto now = Clock::time_point{};
  REQUIRE(run(watch, now, 1024, 5).has_value()); // 5 s
  watch.forgetWindow(); // the connections were replaced
  const auto second = run(watch, now, 1024, 5);
  REQUIRE(second.has_value());
  CHECK(*second - Clock::time_point{} == 10s);
  watch.forgetWindow();
  const auto third = run(watch, now, 1024, 5);
  REQUIRE(third.has_value());
  CHECK(*third - Clock::time_point{} == 15s);
}

TEST_CASE("a state the rate says nothing about starts the window over")
{
  SlowSpeedWatch watch;
  auto now = Clock::time_point{};
  CHECK_FALSE(run(watch, now, 1024, 10, 18).has_value()); // 9 s measured
  watch.forgetWindow();                                   // the download paused
  CHECK_FALSE(run(watch, now, 1024, 10, 19).has_value()); // 9 s since restart
  CHECK_FALSE(run(watch, now, 1024, 10, 1).has_value());  // 9.5 s
  CHECK(run(watch, now, 1024, 10, 1).has_value());        // 10 s
}

TEST_CASE("a floor of 0 turns the watch off")
{
  SlowSpeedWatch watch;
  auto now = Clock::time_point{};
  CHECK_FALSE(run(watch, now, 1024, 10, 18).has_value()); // 9 s measured
  CHECK_FALSE(watch.observe(now, 1024, 0, 10));
  CHECK_FALSE(run(watch, now, 1024, 10, 19).has_value()); // measures from zero
}

TEST_CASE("an interval of 0 seconds turns the watch off")
{
  SlowSpeedWatch watch;
  auto now = Clock::time_point{};
  CHECK_FALSE(run(watch, now, 1024, 0, 40).has_value());
}
