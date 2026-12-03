#pragma once

#include "data.hpp"
#include "model.hpp"
#include <algorithm>
#include <functional>
#include <limits>
#include <optional>
#include <queue>
#include <stdexcept>
#include <utility>
#include <vector>

namespace route {
struct Route {
  std::vector<model::NodeId> nodes;
  double distance;
  double time;
  std::vector<model::Edge> edges;
};

enum class RouteCmpBy { Time, Distance };

template <RouteCmpBy By>
std::optional<Route> calRoute(
  const data::Map &map, model::NodeId from, model::NodeId dest) {
  using QueueItem = std::pair<double, model::NodeId>;
  struct PreviousStep {
    model::NodeId node;
    const model::Edge *edge;
  };
  const double inf = std::numeric_limits<double>::infinity();
  const std::size_t node_count = map.nodes.size();
  std::vector<PreviousStep> prev(node_count, {node_count, nullptr});
  std::vector<double> dist(node_count, inf);
  std::priority_queue<QueueItem, std::vector<QueueItem>,
    std::greater<QueueItem>>
    que;

  dist[from] = 0;
  que.emplace(0, from);

  while (!que.empty()) {
    const auto [weight, u] = que.top();
    que.pop();

    if (weight > dist[u])
      continue;

    if (u == dest)
      break;

    for (const auto &e : map.nodes[u].edges) {
      const auto v = e.dest_id;
      double target_w;
      if (By == RouteCmpBy::Distance) {
        target_w = weight + e.distance;
      } else if (By == RouteCmpBy::Time) {
        target_w = weight + e.time;
      } else {
        throw std::logic_error("只能按照距离或时间排序");
      }
      if (target_w < dist[v]) {
        dist[v] = target_w;
        prev[v] = {u, &e};
        que.emplace(target_w, v);
      }
    }
  }

  if (dist[dest] == inf)
    return std::nullopt;

  Route result{{}, 0, 0, {}};
  for (auto u = dest; u != node_count; u = prev[u].node) {
    result.nodes.push_back(u);
    if (const auto *edge = prev[u].edge)
      result.edges.push_back(*edge);
  }
  std::reverse(result.nodes.begin(), result.nodes.end());
  std::reverse(result.edges.begin(), result.edges.end());
  for (const auto &edge : result.edges) {
    result.distance += edge.distance;
    result.time += edge.time;
  }
  return result;
}
} // namespace route
