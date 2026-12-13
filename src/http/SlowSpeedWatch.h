/* Copyright (C) 2026 aria2-next contributors. GPL-2.0-or-later. */
#pragma once

#include "core/Speed.h"

#include <chrono>
#include <cstdint>
#include <optional>

namespace aria2::http {

// Decides when a download that stays under a speed floor should drop its
// connections and open new ones. It measures the payload rate over a window,
// and after a reconnect waits before it measures again, so a server whose
// speed is what it is is not asked to reconnect every window.
class SlowSpeedWatch {
public:
  // `bytes` more arrived at `now`; true when the download stayed below
  // `floor` bytes/s for a whole window and should reconnect. A floor of 0
  // disables the watch and forgets the window.
  bool observe(Clock::time_point now, int64_t bytes, int64_t floor);
  // The connections were replaced at `now`. The next window opens after a
  // settle period that doubles with every reconnect that did not help.
  void reconnected(Clock::time_point now);
  // Nothing is judged in this state (one connection, a speed limit, a full
  // write queue): the window starts over, the reconnect history is kept.
  void forgetWindow();
  // A new attempt for the task: forgets the window and the history.
  void reset();

private:
  // Long enough that one burst does not hide a slow download, short enough to
  // act well before --timeout gives up on a connection.
  static constexpr auto window = std::chrono::seconds(10);
  // A new connection shows its speed within a few seconds; measuring during
  // the handshakes would count them as slowness.
  static constexpr auto settle = std::chrono::seconds(10);
  static constexpr auto settleCap = std::chrono::seconds(120);
  // Delay before measuring again after `reconnects` in a row.
  static Clock::duration settleFor(int reconnects);

  std::optional<Clock::time_point> begin_;
  Clock::time_point settleUntil_{};
  int64_t bytes_ = 0;
  int strikes_ = 0;
};

} // namespace aria2::http
