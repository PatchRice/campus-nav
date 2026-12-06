#pragma once

#include "model.hpp"
#include <array>
#include <optional>
#include <unordered_map>

namespace data {

struct Layer {
  std::string name;
  std::string image;
  std::string building;
  std::string level;
  std::string annotation_image;
  std::vector<std::array<int, 4>> annotation_hidden;
  std::unordered_map<std::string, std::string> node_labels;
};

struct WalkableArea {
  std::string name;
  std::array<float, 4> bounds; // left, top, right, bottom in outdoor image pixels
  std::vector<model::NodeId> nodes;
  model::RoadId road_id;
};

struct Map {
  std::vector<model::Node> nodes;
  std::unordered_map<std::string, model::NodeId> node_index;
  std::vector<std::string> road_names;
  std::vector<model::Place> places;
  double scale = 1.0;
  std::vector<Layer> layers;
  std::optional<std::array<double, 2>> coordinates; // latitude, longitude
  std::optional<model::NodeId> easter_node;
  std::vector<WalkableArea> walkable_areas;
  std::optional<model::NodeId> sunset_node;
};

Map buildMap(const std::string& filename);
Map buildCampus(const std::string& filename);

} // namespace data
