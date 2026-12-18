#include "data.hpp"
#include <iomanip>
#include <iostream>

// Write a JS data file so the unpacked site also works over file://.
int main(int argc, char **) {
  const auto map = data::buildCampus("maps/links.yaml");
  using std::cout, std::quoted;
  if (argc > 1) {
    cout << "[";
    for (std::size_t i = 0; i < map.layers.size(); ++i)
      cout << (i ? "," : "") << quoted(map.layers[i].image);
    cout << "]";
    return 0;
  }
  cout << std::setprecision(15);
  cout << "const campus = {layers:[";
  for (const auto &layer : map.layers)
    cout << "[" << quoted(layer.name) << "," << quoted(layer.image) << "],";
  cout << "], nodes:[\n";
  std::vector<std::string> ids(map.nodes.size());
  for (const auto &[key, index] : map.node_index)
    ids[index] = key;
  for (std::size_t i = 0; i < map.nodes.size(); ++i) {
    const auto &node = map.nodes[i];
    const auto [x, y] = node.pos;
    const auto &labels = map.layers[node.layer].node_labels;
    cout << "{id:" << quoted(ids[i]) << ",x:" << x << ",y:" << y
         << ",layer:" << node.layer << ",label:"
         << quoted(labels.contains(ids[i]) ? labels.at(ids[i]) : "") << ",edges:[";
    for (const auto &e : node.edges)
      cout << "[" << e.dest_id << "," << e.distance << "," << e.time << ","
           << quoted(map.road_names[e.road_id]) << "],";
    cout << "]},\n";
  }
  cout << "],places:[\n";
  for (const auto &place : map.places)
    for (const auto &entry : place.entrances)
      cout << "[" << quoted(place.name) << "," << quoted(entry.name) << ","
           << entry.node_id << "],\n";
  cout << "],moon:" << map.easter_node.value() << ",sunset:"
       << map.sunset_node.value() << ",coords:[" << map.coordinates.value()[0]
       << "," << map.coordinates.value()[1] << "]};\n";
}
