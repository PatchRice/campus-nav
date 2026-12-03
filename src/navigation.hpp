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

struct Route {
  std::vector<model::POS> path;
  double distance;
  double time;
  std::vector<RoadStep> steps;
  std::string start_entrance;
  std::string destination_entrance;
};

std::vector<Candidate> search(const data::Map &map, const std::string &query);
std::vector<model::NodeId> findNodes(const data::Map &map,
  const std::string &query);
std::optional<Route> findRoute(const data::Map &map, const Endpoint &start,
  const Endpoint &finish, route::RouteCmpBy by = route::RouteCmpBy::Distance);

} // namespace navigation
