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

const data::WalkableArea *walkableAt(const data::Map &map,
  const model::POS &point) {
  const auto [x, y] = point;
  for (const auto &area : map.walkable_areas) {
    const auto &[left, top, right, bottom] = area.bounds;
    if (x >= left && x <= right && y >= top && y <= bottom)
      return &area;
  }
  return nullptr;
}

double directDistance(const data::Map &map, const model::POS &a,
  const model::POS &b) {
  return std::hypot(std::get<0>(a) - std::get<0>(b),
    std::get<1>(a) - std::get<1>(b)) * map.scale;
}

std::optional<RoadProjection> closestRoad(const data::Map &map,
  const model::POS &point) {
  std::optional<RoadProjection> closest;
  double best_offset = std::numeric_limits<double>::infinity();
  const auto [px, py] = point;

  for (model::NodeId from = 0; from < map.nodes.size(); ++from) {
    if (map.nodes[from].layer != 0)
      continue;
    const auto &[ax, ay] = map.nodes[from].pos;
    for (const auto &edge : map.nodes[from].edges) {
      if (std::ranges::any_of(map.walkable_areas, [&edge](const auto &area) {
            return edge.road_id == area.road_id;
          }))
        continue;
      if (map.easter_node && (from == *map.easter_node || edge.dest_id == *map.easter_node))
        continue;
      if (from >= edge.dest_id || map.nodes[edge.dest_id].layer != 0)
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
  if (const auto *area = walkableAt(map, point)) {
    const auto clicked_node = graph.nodes.size();
    graph.nodes.emplace_back(point);
    constexpr double walking_speed = 1.4;
    for (const auto node : area->nodes) {
      const double distance = directDistance(map, point, graph.nodes[node].pos);
      addSegment(graph, clicked_node, node, area->road_id, distance,
        distance / walking_speed);
    }
    return {{clicked_node}, std::nullopt};
  }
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

std::vector<Candidate> search(const data::Map &map, const std::string &query,
  bool easter_enabled) {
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
    if ((easter_enabled || !map.easter_node || node != *map.easter_node) &&
        id.find(query) != std::string::npos)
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
  const std::string &query, bool easter_enabled) {
  if (const auto exact = map.node_index.find(query); exact != map.node_index.end()) {
    if (map.easter_node && !easter_enabled && exact->second == *map.easter_node)
      return {};
    return {exact->second};
  }
  // Keep bare outdoor codes working when an entrance is also marked indoors.
  if (const auto outdoor = map.node_index.find("outdoor/" + query);
      outdoor != map.node_index.end() &&
      (easter_enabled || !map.easter_node || outdoor->second != *map.easter_node))
    return {outdoor->second};
  for (const auto &candidate : search(map, query, easter_enabled))
    if (candidate.name == query || shortId(candidate.name) == query)
      return candidate.nodes;
  return {};
}

std::optional<Route> findRoute(const data::Map &map, const Endpoint &start,
  const Endpoint &finish, route::RouteCmpBy by, bool easter_enabled) {
  const auto contains_moon = [&map](const Endpoint &endpoint) {
    if (!map.easter_node)
      return false;
    if (const auto *nodes = std::get_if<std::vector<model::NodeId>>(&endpoint))
      return std::ranges::find(*nodes, *map.easter_node) != nodes->end();
    return false;
  };
  if (!easter_enabled && (contains_moon(start) || contains_moon(finish)))
    return std::nullopt;
  if (const auto *point = std::get_if<model::POS>(&start); point && start == finish)
    return Route{{{0, {*point}}}, 0, 0, {}, {}, {}, false};

  auto graph = map;
  if (map.easter_node) {
    const auto moon = *map.easter_node;
    const bool use_moon = easter_enabled &&
      (contains_moon(start) || contains_moon(finish));
    if (!use_moon) {
      graph.nodes[moon].edges.clear();
      for (auto &node : graph.nodes)
        std::erase_if(node.edges, [moon](const model::Edge &edge) {
          return edge.dest_id == moon;
        });
    }
  }
  const auto first = attachEndpoint(map, graph, start);
  const auto last = attachEndpoint(map, graph, finish);
  if (const auto *a = std::get_if<model::POS>(&start)) {
    if (const auto *b = std::get_if<model::POS>(&finish)) {
      const auto *area = walkableAt(map, *a);
      if (area && area == walkableAt(map, *b)) {
        const double distance = directDistance(map, *a, *b);
        constexpr double walking_speed = 1.4;
        addSegment(graph, first.nodes.front(), last.nodes.front(), area->road_id,
          distance, distance / walking_speed);
      }
    }
  }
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

  const bool moon_route = map.easter_node &&
    std::ranges::find(best->nodes, *map.easter_node) != best->nodes.end();
  Route result{{}, best->distance, best->time, {},
    entranceName(map, best->nodes.front()), entranceName(map, best->nodes.back()),
    moon_route};
  for (const auto id : best->nodes) {
    const auto &node = graph.nodes[id];
    if (result.segments.empty() || result.segments.back().layer != node.layer)
      result.segments.push_back({node.layer, {}});
    result.segments.back().path.push_back(node.pos);
  }

  for (const auto &edge : best->edges) {
    const auto &name = graph.road_names[edge.road_id];
    if (edge.distance == 0 && name.empty())
      continue;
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
