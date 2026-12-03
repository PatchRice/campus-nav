#include <cmath>
#include <cstddef>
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

  return {all_nodes, node_index, all_road_names, all_places, scale};
}
} // namespace data
