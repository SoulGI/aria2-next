/* Copyright (C) 2026 aria2-next contributors. GPL-2.0-or-later. */
#pragma once

#include "core/Speed.h"

#include <chrono>
#include <cstdint>
#include <optional>

namespace aria2::http {

// Decides when a download that stays under a speed floor should drop its
// connections and open new ones. The rate is averaged over one window, so a
// burst cannot hide a slow window and a window never spans two attempts.
class SlowSpeedWatch {
public:
  // `bytes` more arrived at `now`; true when the download stayed below
  // `floor` bytes/s for a whole window of `seconds`. A floor of 0 disables
  // the watch and forgets the window.
  bool observe(Clock::time_point now, int64_t bytes, int64_t floor,
               int seconds);
  // Drops the window, so the next observation starts a new one. A reconnect
  // does this: its handshakes must not count against the connections that
  // just replaced it.
  void forgetWindow();

private:
  std::optional<Clock::time_point> begin_;
  int64_t bytes_ = 0;
};

} // namespace aria2::http
