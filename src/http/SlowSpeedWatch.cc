/* Copyright (C) 2026 aria2-next contributors. GPL-2.0-or-later. */
#include "http/SlowSpeedWatch.h"

namespace aria2::http {

bool SlowSpeedWatch::observe(Clock::time_point now, int64_t bytes,
                             int64_t floor, int seconds)
{
  if (floor <= 0 || seconds <= 0) {
    forgetWindow();
    return false;
  }
  if (!begin_) {
    begin_ = now;
  }
  bytes_ += bytes;
  const auto elapsed = now - *begin_;
  if (elapsed < std::chrono::seconds(seconds)) {
    return false;
  }
  const auto rate = static_cast<double>(bytes_) /
                    std::chrono::duration<double>(elapsed).count();
  forgetWindow();
  return rate < static_cast<double>(floor);
}

void SlowSpeedWatch::forgetWindow()
{
  begin_.reset();
  bytes_ = 0;
}

} // namespace aria2::http
