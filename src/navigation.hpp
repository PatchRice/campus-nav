#pragma once

#include "data.hpp"
#include "route.hpp"
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace navigation {

using Endpoint = std::variant<std::vector<model::NodeId>, model::POS>;

struct Candidate {
  std::string name;
  std::vector<model::NodeId> nodes;
};

struct RoadStep {
  std::string name;
  double distance;
};

struct RouteSegment {
  std::size_t layer;
  std::vector<model::POS> path;
};

struct Route {
  std::vector<RouteSegment> segments;
  double distance;
  double time;
  std::vector<RoadStep> steps;
  std::string start_entrance;
  std::string destination_entrance;
  bool moon_route = false;
};

std::vector<Candidate> search(const data::Map &map, const std::string &query,
  bool easter_enabled = false);
std::vector<model::NodeId> findNodes(const data::Map &map,
  const std::string &query, bool easter_enabled = false);
std::optional<Route> findRoute(const data::Map &map, const Endpoint &start,
  const Endpoint &finish, route::RouteCmpBy by = route::RouteCmpBy::Distance,
  bool easter_enabled = false);

} // namespace navigation
