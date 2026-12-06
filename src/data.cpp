#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <ranges>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>
#include <yaml-cpp/yaml.h>

#include "data.hpp"
#include "model.hpp"

namespace data {
/**
 * @brief 计算两个节点之间的距离（米）
 *
 * @param from 节点 1
 * @param dest 节点 2
 * @param scale 缩放系数，每像素换算多少米
 * @return 以米为单位的距离，double
 */
static double calDistance(
  const model::Node &from, const model::Node &dest, double scale) {
  auto [x1, y1] = from.pos;
  auto [x2, y2] = dest.pos;

  return std::hypot(x1 - x2, y1 - y2) * scale;
}

Map buildMap(const std::string &filename) {
  std::vector<model::Node> all_nodes;
  std::unordered_map<std::string, model::NodeId> node_index;
  std::vector<std::string> all_road_names;
  std::vector<model::Place> all_places;

  // read yaml
  YAML::Node doc = YAML::LoadFile(filename); // "maps/map.yaml"
  auto map_id = doc["id"].as<std::string>();
  auto map_name = doc["name"].as<std::string>();
  auto image_path = doc["image"].as<std::string>();
  auto scale = doc["scale"].as<double>();

  auto nodes = doc["nodes"];
  auto roads = doc["roads"];
  auto places = doc["places"];

  /*
  n {node: [pos]}
  */
  for (const auto &n : nodes) {
    auto node_id = n.first.as<std::string>();
    auto pos = n.second.as<std::vector<float>>();
    if (pos.size() != 2)
      throw std::runtime_error("坐标数量存在问题");
    auto [it, inserted] =
      node_index.try_emplace(map_id + '/' + node_id, all_nodes.size());
    if (!inserted)
      throw std::runtime_error("名称重复");
    all_nodes.emplace_back(model::POS{pos[0], pos[1]});
  }

  /*
  roads
  r {path[node, time, node...], optional name}
  */
  for (const auto &r : roads) {
    const auto name_node = r["name"];
    const auto name =
      name_node && !name_node.IsNull() ? name_node.as<std::string>() : std::string{};
    auto path = r["path"];
    if (!path || path.size() < 3 || path.size() % 2 == 0) {
      const auto label = name.empty()
        ? "道路 #" + std::to_string(all_road_names.size() + 1)
        : "道路 " + name;
      throw std::runtime_error(label + " 的 path 格式错误");
    }
    model::RoadId road_id = all_road_names.size();
    all_road_names.emplace_back(name);

    for (std::size_t i = 0; i < path.size() - 2; i += 2) {
      auto from = path[i].as<std::string>();
      auto time = path[i + 1].as<double>();
      auto dest = path[i + 2].as<std::string>();

      auto u = node_index.at(map_id + '/' + from);
      auto v = node_index.at(map_id + '/' + dest);

      // 计算距离
      model::Node node_from = all_nodes[u];
      model::Node node_dest = all_nodes[v];
      double distance = calDistance(node_from, node_dest, scale);

      all_nodes[u].edges.emplace_back(v, road_id, time, distance);
      all_nodes[v].edges.emplace_back(u, road_id, time, distance);
    }
  }

  /*
  places
  p {building: [nodes]}
  */
  for (const auto &p : places) {
    auto name = p.first.as<std::string>();
    auto related_nodes = p.second;
    std::vector<model::Entrance> entries;
    for (const auto &n : related_nodes) {
      auto node_name = n.first.as<std::string>();
      auto entry_name = n.second.as<std::string>();

      model::NodeId curnode_id = node_index.at(map_id + '/' + node_name);
      entries.emplace_back(curnode_id, entry_name);
    }
    all_places.emplace_back(name, entries);
  }

  Layer layer{map_name, image_path, doc["building"].as<std::string>(""),
    doc["level"].as<std::string>(map_name), doc["annotation_image"].as<std::string>(""),
    {}, {}};
  for (const auto &rect : doc["annotation_hidden"])
    layer.annotation_hidden.push_back(rect.as<std::array<int, 4>>());
  for (const auto &label : doc["node_labels"]) {
    const auto id = map_id + '/' + label.first.as<std::string>();
    if (!node_index.contains(id))
      throw std::runtime_error("图上标签的节点不存在：" + id);
    layer.node_labels.emplace(id, label.second.as<std::string>());
  }
  return {std::move(all_nodes), std::move(node_index), std::move(all_road_names),
    std::move(all_places), scale, {std::move(layer)}, std::nullopt, std::nullopt,
    {}, std::nullopt};
}

Map buildCampus(const std::string &filename) {
  const auto config = YAML::LoadFile(filename);
  const auto directory = std::filesystem::path(filename).parent_path();
  Map campus;
  if (const auto location = config["location"]) {
    const double latitude = location["latitude"].as<double>();
    const double longitude = location["longitude"].as<double>();
    if (!std::isfinite(latitude) || !std::isfinite(longitude) ||
        latitude < -90 || latitude > 90 || longitude < -180 || longitude > 180)
      throw std::runtime_error("校园经纬度无效：" + filename);
    campus.coordinates = std::array<double, 2>{latitude, longitude};
  }
  for (const auto &entry : config["maps"]) {
    auto part = buildMap((directory / entry.as<std::string>()).string());
    const auto layer = campus.layers.size();
    const auto node_offset = campus.nodes.size();
    const auto road_offset = campus.road_names.size();
    if (layer == 0)
      campus.scale = part.scale;
    campus.layers.push_back(std::move(part.layers.front()));
    for (auto &[key, id] : part.node_index)
      if (!campus.node_index.emplace(key, id + node_offset).second)
        throw std::runtime_error("地图节点重复：" + key);
    for (auto &node : part.nodes) {
      node.layer = layer;
      for (auto &edge : node.edges) {
        edge.dest_id += node_offset;
        edge.road_id += road_offset;
      }
      campus.nodes.push_back(std::move(node));
    }
    for (auto &name : part.road_names)
      campus.road_names.push_back(std::move(name));
    for (auto &place : part.places) {
      for (auto &entrance : place.entrances)
        entrance.node_id += node_offset;
      campus.places.push_back(std::move(place));
    }
  }
  if (campus.layers.empty())
    throw std::runtime_error("地图列表为空：" + filename);

  for (const auto &link : config["links"]) {
    const auto from = campus.node_index.at(link["from"].as<std::string>());
    const auto to = campus.node_index.at(link["to"].as<std::string>());
    const auto distance = link["distance"].as<double>();
    const auto time = link["time"].as<double>();
    if (campus.nodes[from].layer == campus.nodes[to].layer ||
        !std::isfinite(distance) || !std::isfinite(time) || distance < 0 || time < 0)
      throw std::runtime_error("地图间连接无效：" + filename);
    const auto road = campus.road_names.size();
    campus.road_names.push_back(link["name"].as<std::string>());
    campus.nodes[from].edges.emplace_back(to, road, time, distance);
    campus.nodes[to].edges.emplace_back(from, road, time, distance);
  }
  // The moon is deliberately outside the map image. Its very large cost keeps
  // ordinary campus routes from using it as a shortcut when the egg is enabled.
  if (const auto egg = config["easter_egg"]) {
    const auto id = egg["id"].as<std::string>();
    if (campus.node_index.contains(id))
      throw std::runtime_error("彩蛋节点重复：" + id);
    const auto pos = egg["position"].as<std::vector<float>>();
    if (pos.size() != 2)
      throw std::runtime_error("彩蛋坐标无效：" + filename);
    const auto distance = egg["distance"].as<double>();
    const auto time = egg["time"].as<double>();
    if (!std::isfinite(distance) || !std::isfinite(time) || distance <= 0 || time <= 0)
      throw std::runtime_error("彩蛋连接无效：" + filename);
    const auto moon = campus.nodes.size();
    campus.easter_node = moon;
    campus.node_index.emplace(id, moon);
    campus.nodes.emplace_back(model::POS{pos[0], pos[1]});
    const auto road = campus.road_names.size();
    campus.road_names.push_back(egg["name"].as<std::string>());
    for (model::NodeId node = 0; node < moon; ++node) {
      campus.nodes[node].edges.emplace_back(moon, road, time, distance);
      campus.nodes[moon].edges.emplace_back(node, road, time, distance);
    }
  }
  if (const auto point = config["sunset_point"]) {
    const auto pos = point["position"].as<std::vector<float>>();
    if (pos.size() != 2 || !std::isfinite(pos[0]) || !std::isfinite(pos[1]))
      throw std::runtime_error("夕阳点坐标无效：" + filename);
    const auto id = point["id"].as<std::string>();
    const auto name = point["name"].as<std::string>();
    if (campus.node_index.contains(id))
      throw std::runtime_error("夕阳点节点重复：" + id);
    const auto node = campus.nodes.size();
    campus.sunset_node = node;
    campus.node_index.emplace(id, node);
    campus.nodes.emplace_back(model::POS{pos[0], pos[1]});
    campus.places.push_back({name, {{node, name}}});
  }
  for (const auto &entry : config["walkable_areas"]) {
    const auto bounds = entry["bounds"].as<std::vector<float>>();
    if (bounds.size() != 4 || !std::ranges::all_of(bounds,
          [](float value) { return std::isfinite(value); }) ||
        bounds[0] >= bounds[2] || bounds[1] >= bounds[3])
      throw std::runtime_error("可步行区域边界无效：" + filename);
    WalkableArea area{entry["name"].as<std::string>(),
      {bounds[0], bounds[1], bounds[2], bounds[3]}, {}, campus.road_names.size()};
    for (const auto &id : entry["access_nodes"])
      area.nodes.push_back(campus.node_index.at(id.as<std::string>()));
    if (campus.sunset_node)
      area.nodes.push_back(*campus.sunset_node);
    if (area.nodes.size() < 2)
      throw std::runtime_error("可步行区域缺少连接节点：" + filename);
    for (const auto node : area.nodes) {
      const auto [x, y] = campus.nodes[node].pos;
      if (campus.nodes[node].layer != 0 || x < bounds[0] || x > bounds[2] ||
          y < bounds[1] || y > bounds[3])
        throw std::runtime_error("可步行区域节点超出边界：" + filename);
    }
    campus.road_names.push_back(area.name);
    for (std::size_t i = 0; i < area.nodes.size(); ++i) {
      for (std::size_t j = i + 1; j < area.nodes.size(); ++j) {
        const auto from = area.nodes[i], to = area.nodes[j];
        const auto [x1, y1] = campus.nodes[from].pos;
        const auto [x2, y2] = campus.nodes[to].pos;
        const double distance = std::hypot(x1 - x2, y1 - y2) * campus.scale;
        constexpr double walking_speed = 1.4;
        campus.nodes[from].edges.emplace_back(to, area.road_id,
          distance / walking_speed, distance);
        campus.nodes[to].edges.emplace_back(from, area.road_id,
          distance / walking_speed, distance);
      }
    }
    campus.walkable_areas.push_back(std::move(area));
  }
  return campus;
}
} // namespace data
