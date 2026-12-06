#pragma once

#include <chrono>
#include <optional>

namespace sunset {

// Astronomical sunset on the local calendar date of `now`, returned as UTC.
std::optional<std::chrono::system_clock::time_point> today(
  double latitude, double longitude,
  std::chrono::system_clock::time_point now);

struct Plan {
  std::chrono::system_clock::time_point arrival;
  std::chrono::system_clock::time_point sunset;
  std::chrono::seconds wait;
  bool in_time;
};

Plan plan(std::chrono::system_clock::time_point now, double travel_seconds,
  std::chrono::system_clock::time_point sunset_time);

} // namespace sunset
