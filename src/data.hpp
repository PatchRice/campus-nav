#pragma once

#include "model.hpp"
#include <unordered_map>

namespace data {

struct Map {
  std::vector<model::Node> nodes;
  std::unordered_map<std::string, model::NodeId> node_index;
  std::vector<std::string> road_names;
  std::vector<model::Place> places;
  double scale = 1.0;
};

Map buildMap(const std::string& filename);

} // namespace data
