/* Copyright (C) 2026 aria2-next contributors. GPL-2.0-or-later. */
#include "http/SlowSpeedWatch.h"

#include <algorithm>

namespace aria2::http {

Clock::duration SlowSpeedWatch::settleFor(int reconnects)
{
  const auto scaled = settle * (int64_t{1} << std::min(reconnects, 4));
  return std::min<Clock::duration>(scaled, settleCap);
}

bool SlowSpeedWatch::observe(Clock::time_point now, int64_t bytes,
                             int64_t floor)
{
  if (floor <= 0) {
    forgetWindow();
    return false;
  }
  if (!begin_) {
    if (now < settleUntil_) {
      return false; // the connections were just replaced
    }
    begin_ = now;
    bytes_ = 0;
  }
  bytes_ += bytes;
  const auto elapsed = now - *begin_;
  if (elapsed < window) {
    return false;
  }
  const auto rate = static_cast<double>(bytes_) /
                    std::chrono::duration<double>(elapsed).count();
  begin_.reset();
  bytes_ = 0;
  if (rate >= static_cast<double>(floor)) {
    strikes_ = 0; // as fast as it was asked to be: start the back-off over
    return false;
  }
  return true;
}

void SlowSpeedWatch::reconnected(Clock::time_point now)
{
  settleUntil_ = now + settleFor(strikes_);
  ++strikes_;
  forgetWindow();
}

void SlowSpeedWatch::forgetWindow()
{
  begin_.reset();
  bytes_ = 0;
}

void SlowSpeedWatch::reset()
{
  forgetWindow();
  settleUntil_ = {};
  strikes_ = 0;
}

} // namespace aria2::http
