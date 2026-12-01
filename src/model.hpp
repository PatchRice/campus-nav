#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace model {
using NodeId = std::size_t;
using RoadId = std::size_t;
using POS = std::tuple<float, float>;

struct Edge {
  NodeId dest_id;
  RoadId road_id;
  double weight;
};

struct Node {
  POS pos;
  std::vector<Edge> edges;

  explicit Node(POS pos) : pos(std::move(pos)) {}
};

struct Place {
  std::string name;
  std::vector<NodeId> entrances;
};

} // namespace model