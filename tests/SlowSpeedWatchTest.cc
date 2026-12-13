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

// Feeds `bytes` every half second, up to `ticks` times, and answers when the
// watch asked for a reconnect. `now` is left on the tick that answered.
std::optional<Clock::time_point> run(SlowSpeedWatch& watch,
                                     Clock::time_point& now, int64_t bytes,
                                     int ticks = 200)
{
  for (int tick = 0; tick < ticks; ++tick) {
    if (watch.observe(now, bytes, floor)) {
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
  const auto fired = run(watch, now, 1024);
  REQUIRE(fired.has_value());
  CHECK(*fired - Clock::time_point{} == 10s);
}

TEST_CASE("a download above the floor is left alone")
{
  SlowSpeedWatch watch;
  auto now = Clock::time_point{};
  CHECK_FALSE(run(watch, now, 4 << 20).has_value()); // 8 MiB/s for 100 s
}

TEST_CASE("the window averages its whole length")
{
  SlowSpeedWatch watch;
  auto now = Clock::time_point{};
  // Nine seconds at 2 KiB/s and one at the floor average 316 KiB/s: under.
  CHECK_FALSE(run(watch, now, 1024, 18).has_value());
  const auto fired = run(watch, now, 1 << 20, 3);
  REQUIRE(fired.has_value());
  CHECK(*fired - Clock::time_point{} == 10s);
}

TEST_CASE("a reconnect that did not help waits longer before the next window")
{
  SlowSpeedWatch watch;
  auto now = Clock::time_point{};
  REQUIRE(run(watch, now, 1024, 21).has_value()); // one window
  // The first reconnect settles for 10 s and the next window takes 10 s.
  watch.reconnected(now);
  const auto second = run(watch, now, 1024);
  REQUIRE(second.has_value());
  CHECK(*second - Clock::time_point{} == 30s);
  // The second settles for 20 s: the wait doubles with every strike.
  watch.reconnected(now);
  const auto third = run(watch, now, 1024);
  REQUIRE(third.has_value());
  CHECK(*third - Clock::time_point{} == 60s);
  watch.reconnected(now);
  const auto fourth = run(watch, now, 1024);
  REQUIRE(fourth.has_value());
  CHECK(*fourth - Clock::time_point{} == 110s);
}

TEST_CASE("a window that meets the floor clears the reconnect history")
{
  SlowSpeedWatch watch;
  auto now = Clock::time_point{};
  REQUIRE(run(watch, now, 1024, 21).has_value());
  watch.reconnected(now); // settles for 10 s
  // One window at 8 MiB/s, from the end of the settle period.
  CHECK_FALSE(run(watch, now, 4 << 20, 41).has_value());
  // Under the floor again, the next reconnect comes after one window, not
  // after the back-off of the strike the fast window cleared.
  const auto before = now;
  const auto fired = run(watch, now, 1024);
  REQUIRE(fired.has_value());
  CHECK(*fired - before == 10s);
}

TEST_CASE("a state the rate says nothing about starts the window over")
{
  SlowSpeedWatch watch;
  auto now = Clock::time_point{};
  CHECK_FALSE(run(watch, now, 1024, 18).has_value()); // 9 s measured
  watch.forgetWindow();                               // the download paused
  CHECK_FALSE(run(watch, now, 1024, 19).has_value()); // 9.5 s: no window yet
  CHECK(run(watch, now, 1024, 2).has_value());        // 10 s
}

TEST_CASE("a floor of 0 turns the watch off")
{
  SlowSpeedWatch watch;
  auto now = Clock::time_point{};
  CHECK_FALSE(run(watch, now, 1024, 18).has_value()); // 9 s measured
  CHECK_FALSE(watch.observe(now, 1024, 0));
  CHECK_FALSE(run(watch, now, 1024, 19).has_value()); // measures from zero
}
