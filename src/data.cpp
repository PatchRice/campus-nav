#include <cstddef>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>
#include <yaml-cpp/yaml.h>

#include "data.hpp"
#include "model.hpp"

namespace world {
std::vector<model::Node> all_nodes;
std::unordered_map<std::string, model::NodeId> node_index;
std::vector<std::string> all_road_names;
std::vector<model::Place> all_places;
} // namespace world

namespace data {
void buildMap() {
  // read yaml
  YAML::Node doc = YAML::LoadFile("maps/map.yaml");
  auto map_id = doc["id"].as<std::string>();
  auto map_name = doc["name"].as<std::string>();
  auto image_path = doc["image"].as<std::string>();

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
    auto [it, inserted] = world::node_index.try_emplace(
      map_id + '/' + node_id, world::all_nodes.size());
    if (!inserted)
      throw std::runtime_error("名称重复");
    world::all_nodes.emplace_back(model::POS{pos[0], pos[1]});
  }

  /*
  roads
  r {name, path[node, weight, node...]}
  */
  for (const auto &r : roads) {
    auto name = r["name"].as<std::string>();
    auto path = r["path"];
    model::RoadId road_id = world::all_road_names.size();
    world::all_road_names.emplace_back(name);

    for (std::size_t i = 0; i < path.size() - 2; i += 2) {
      auto from = path[i].as<std::string>();
      auto weight = path[i + 1].as<double>();
      auto dest = path[i + 2].as<std::string>();

      auto u = world::node_index.at(from);
      auto v = world::node_index.at(dest);

      world::all_nodes[u].edges.emplace_back(v, road_id, weight);
      world::all_nodes[v].edges.emplace_back(u, road_id, weight);
    }
  }

  /*
  places
  p {building: [nodes]}
  */
  for (const auto &p : places) {
    auto name = p.first.as<std::string>();
    auto related_nodes = p.second.as<std::vector<std::string>>();
    std::vector<model::NodeId> ents;
    for (const auto &n : related_nodes) {
      ents.emplace_back(world::node_index.at(n));
    }
    world::all_places.emplace_back(name, ents);
  }
}
} // namespace data