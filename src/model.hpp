#pragma once

#include <cstddef>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace model {
using NodeId = std::size_t;
using RoadId = std::size_t;
using POS = std::tuple<float, float>;

struct Edge {
  NodeId dest_id;
  RoadId road_id;
  double time;     // 秒
  double distance; // 米
};

struct Node {
  POS pos;
  std::vector<Edge> edges;
  std::size_t layer = 0;

  explicit Node(POS pos, std::size_t layer = 0)
    : pos(std::move(pos)), layer(layer) {}
};

struct Entrance {
  NodeId node_id;
  std::string name;
};

struct Place {
  std::string name;
  std::vector<Entrance> entrances;
};

} // namespace model
