#include "navigation.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <string_view>
#include <utility>

namespace {

std::vector<model::NodeId> entranceNodes(const model::Place &place) {
  std::vector<model::NodeId> nodes;
  for (const auto &entrance : place.entrances)
    nodes.push_back(entrance.node_id);
  return nodes;
}

std::string entranceName(const data::Map &map, model::NodeId node) {
  for (const auto &place : map.places) {
    const auto entrance = std::ranges::find(place.entrances, node,
      &model::Entrance::node_id);
    if (entrance != place.entrances.end())
      return entrance->name.empty() ? place.name + "入口" : entrance->name;
  }
  return {};
}

std::string_view shortId(std::string_view id) {
  const auto slash = id.rfind('/');
  return slash == std::string_view::npos ? id : id.substr(slash + 1);
}

struct RoadProjection {
  model::NodeId from;
  model::Edge edge;
  model::POS position;
  double fraction;
  double offset_pixels;
};

std::optional<RoadProjection> closestRoad(const data::Map &map,
  const model::POS &point) {
  std::optional<RoadProjection> closest;
  double best_offset = std::numeric_limits<double>::infinity();
  const auto [px, py] = point;

  for (model::NodeId from = 0; from < map.nodes.size(); ++from) {
    const auto &[ax, ay] = map.nodes[from].pos;
    for (const auto &edge : map.nodes[from].edges) {
      if (from >= edge.dest_id)
        continue;
      const auto &[bx, by] = map.nodes[edge.dest_id].pos;
      const double dx = static_cast<double>(bx) - ax;
      const double dy = static_cast<double>(by) - ay;
      const double length_squared = dx * dx + dy * dy;
      const double fraction = length_squared == 0 ? 0 :
        std::clamp(((px - ax) * dx + (py - ay) * dy) / length_squared, 0.0, 1.0);
      const double x = ax + fraction * dx;
      const double y = ay + fraction * dy;
      const double offset = std::hypot(px - x, py - y);
      if (offset < best_offset) {
        best_offset = offset;
        closest = RoadProjection{from, edge, model::POS{x, y}, fraction, offset};
      }
    }
  }
  return closest;
}

void addSegment(data::Map &graph, model::NodeId from, model::NodeId to,
  model::RoadId road_id, double distance, double time) {
  graph.nodes[from].edges.emplace_back(to, road_id, time, distance);
  graph.nodes[to].edges.emplace_back(from, road_id, time, distance);
}

struct AttachedEndpoint {
  std::vector<model::NodeId> nodes;
  std::optional<RoadProjection> road;
  model::NodeId projected_node{};
};

AttachedEndpoint attachEndpoint(const data::Map &map, data::Map &graph,
  const navigation::Endpoint &endpoint) {
  if (const auto *nodes = std::get_if<std::vector<model::NodeId>>(&endpoint))
    return {*nodes, std::nullopt};

  const auto &point = std::get<model::POS>(endpoint);
  const auto road = closestRoad(map, point);
  if (!road)
    return {};

  const auto projected_node = graph.nodes.size();
  graph.nodes.emplace_back(road->position);
  const auto &edge = road->edge;
  addSegment(graph, projected_node, road->from, edge.road_id,
    edge.distance * road->fraction, edge.time * road->fraction);
  addSegment(graph, projected_node, edge.dest_id, edge.road_id,
    edge.distance * (1 - road->fraction), edge.time * (1 - road->fraction));

  if (road->offset_pixels == 0)
    return {{projected_node}, road, projected_node};

  const auto clicked_node = graph.nodes.size();
  graph.nodes.emplace_back(point);
  const auto connector_id = graph.road_names.size();
  graph.road_names.emplace_back();
  const double offset = road->offset_pixels * map.scale;
  constexpr double walking_speed = 1.4;
  addSegment(graph, clicked_node, projected_node, connector_id, offset,
    offset / walking_speed);
  return {{clicked_node}, road, projected_node};
}

} // namespace

namespace navigation {

std::vector<Candidate> search(const data::Map &map, const std::string &query) {
  std::vector<Candidate> matches;
  if (query.empty())
    return matches;

  for (const auto &place : map.places) {
    if (place.name.find(query) != std::string::npos) {
      matches.push_back({place.name, entranceNodes(place)});
    } else {
      for (const auto &entrance : place.entrances)
        if (entrance.name.find(query) != std::string::npos)
          matches.push_back({entrance.name, {entrance.node_id}});
    }
  }
  for (const auto &[id, node] : map.node_index)
    if (id.find(query) != std::string::npos)
      matches.push_back({id, {node}});
  std::ranges::sort(matches, [&](const Candidate &a, const Candidate &b) {
    const bool a_exact = a.name == query || shortId(a.name) == query;
    const bool b_exact = b.name == query || shortId(b.name) == query;
    if (a_exact != b_exact)
      return a_exact;
    return a.name < b.name;
  });
  return matches;
}

std::vector<model::NodeId> findNodes(const data::Map &map,
  const std::string &query) {
  for (const auto &candidate : search(map, query))
    if (candidate.name == query || shortId(candidate.name) == query)
      return candidate.nodes;
  return {};
}

std::optional<Route> findRoute(const data::Map &map, const Endpoint &start,
  const Endpoint &finish, route::RouteCmpBy by) {
  if (const auto *point = std::get_if<model::POS>(&start); point && start == finish)
    return Route{{*point}, 0, 0, {}, {}, {}};

  auto graph = map;
  const auto first = attachEndpoint(map, graph, start);
  const auto last = attachEndpoint(map, graph, finish);
  if (first.road && last.road && first.road->from == last.road->from &&
      first.road->edge.dest_id == last.road->edge.dest_id &&
      first.road->edge.road_id == last.road->edge.road_id) {
    const auto &edge = first.road->edge;
    const double fraction = std::abs(first.road->fraction - last.road->fraction);
    addSegment(graph, first.projected_node, last.projected_node, edge.road_id,
      edge.distance * fraction, edge.time * fraction);
  }

  const bool by_time = by == route::RouteCmpBy::Time;
  const auto cost = [by_time](const route::Route &trip) {
    return by_time ? trip.time : trip.distance;
  };
  std::optional<route::Route> best;
  for (const auto from : first.nodes) {
    for (const auto to : last.nodes) {
      auto candidate = by_time
        ? route::calRoute<route::RouteCmpBy::Time>(graph, from, to)
        : route::calRoute<route::RouteCmpBy::Distance>(graph, from, to);
      if (candidate && (!best || cost(*candidate) < cost(*best)))
        best = std::move(candidate);
    }
  }
  if (!best)
    return std::nullopt;

  Route result{{}, best->distance, best->time, {},
    entranceName(map, best->nodes.front()), entranceName(map, best->nodes.back())};
  result.path.reserve(best->nodes.size());
  for (const auto id : best->nodes)
    result.path.push_back(graph.nodes[id].pos);

  for (const auto &edge : best->edges) {
    if (edge.distance == 0)
      continue;
    const auto &name = graph.road_names[edge.road_id];
    const std::string label = edge.road_id >= map.road_names.size()
      ? "直线接驳" : (name.empty() ? "无名道路" : name);
    if (!result.steps.empty() && result.steps.back().name == label)
      result.steps.back().distance += edge.distance;
    else
      result.steps.push_back({label, edge.distance});
  }
  return result;
}

} // namespace navigation
