#include "sunset.hpp"
#include <cmath>
#include <ctime>
#include <numbers>

namespace sunset {

std::optional<std::chrono::system_clock::time_point> today(
  double latitude, double longitude,
  std::chrono::system_clock::time_point now) {
  if (!std::isfinite(latitude) || !std::isfinite(longitude) ||
      latitude < -90 || latitude > 90 || longitude < -180 || longitude > 180)
    return std::nullopt;

  const std::time_t stamp = std::chrono::system_clock::to_time_t(now);
  const std::tm local = *std::localtime(&stamp);
  const int day_of_year = local.tm_yday + 1;
  const double radians = std::numbers::pi / 180.0;
  const double gamma = 2 * std::numbers::pi / 365.0 * (day_of_year - 1);
  // NOAA solar equations: equation of time (minutes) and declination (radians).
  const double equation = 229.18 * (0.000075 + 0.001868 * std::cos(gamma)
    - 0.032077 * std::sin(gamma) - 0.014615 * std::cos(2 * gamma)
    - 0.040849 * std::sin(2 * gamma));
  const double declination = 0.006918 - 0.399912 * std::cos(gamma)
    + 0.070257 * std::sin(gamma) - 0.006758 * std::cos(2 * gamma)
    + 0.000907 * std::sin(2 * gamma) - 0.002697 * std::cos(3 * gamma)
    + 0.00148 * std::sin(3 * gamma);
  const double lat = latitude * radians;
  const double cos_hour = (std::cos(90.833 * radians) /
    (std::cos(lat) * std::cos(declination))) - std::tan(lat) * std::tan(declination);
  if (!std::isfinite(cos_hour) || cos_hour < -1 || cos_hour > 1)
    return std::nullopt;
  const double hour_angle = std::acos(cos_hour) / radians;
  const double utc_minutes = 720 - 4 * longitude - equation + 4 * hour_angle;
  using namespace std::chrono;
  const sys_days date = year{local.tm_year + 1900} /
    month{static_cast<unsigned>(local.tm_mon + 1)} /
    day{static_cast<unsigned>(local.tm_mday)};
  return date + duration_cast<system_clock::duration>(duration<double, std::ratio<60>>{utc_minutes});
}

Plan plan(std::chrono::system_clock::time_point now, double travel_seconds,
  std::chrono::system_clock::time_point sunset_time) {
  using namespace std::chrono;
  const auto arrival = now + duration_cast<system_clock::duration>(duration<double>{travel_seconds});
  const bool in_time = arrival <= sunset_time;
  const auto wait = in_time ? duration_cast<seconds>(sunset_time - arrival) : 0s;
  return {arrival, sunset_time, wait, in_time};
}

} // namespace sunset
