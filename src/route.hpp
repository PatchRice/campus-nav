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
};

enum class RouteCmpBy { Time, Distance };

template <RouteCmpBy By>
std::optional<Route> calRoute(
  const data::Map &map, model::NodeId from, model::NodeId dest) {
  using QueueItem = std::pair<double, model::NodeId>;
  const double inf = std::numeric_limits<double>::infinity();
  const std::size_t node_count = map.nodes.size();
  std::vector<model::NodeId> prev(node_count, node_count);
  std::vector<double> dist(node_count, inf);
  std::vector<double> total_distance(node_count, 0.0);
  std::vector<double> total_time(node_count, 0.0);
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
        prev[v] = u;
        que.emplace(target_w, v);
        total_distance[v] = total_distance[u] + e.distance;
        total_time[v] = total_time[u] + e.time;
      }
    }
  }

  if (dist[dest] == inf)
    return std::nullopt;

  std::vector<model::NodeId> path;
  for (auto u = dest; u != node_count; u = prev[u]) {
    path.push_back(u);
  }
  std::reverse(path.begin(), path.end());
  return Route{std::move(path), total_distance[dest], total_time[dest]};
}
} // namespace route