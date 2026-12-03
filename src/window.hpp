#pragma once

#include "data.hpp"
#include "draw.hpp"
#include "navigation.hpp"
#include <cairomm/context.h>
#include <cairomm/refptr.h>
#include <cstddef>
#include <exception>
#include <format>
#include <gdk/gdk.h>
#include <gdkmm/pixbuf.h>
#include <glibmm/fileutils.h>
#include <gtkmm.h>
#include <iostream>
#include <optional>
#include <string>
#include <vector>
#include <yaml-cpp/yaml.h>

namespace window {
class MainWindow : public Gtk::ApplicationWindow {
  class EndpointInput : public Gtk::Box {
    Gtk::Box controls{Gtk::Orientation::HORIZONTAL};
    Gtk::Entry entry;
    Gtk::Button search_button{"搜索"};
    Gtk::Button pick_button;
    Gtk::ScrolledWindow results;
    Gtk::ListBox candidates;
    const data::Map &map;
    std::vector<navigation::Candidate> matches;
    std::optional<navigation::Endpoint> selected;
    sigc::connection entry_changed;

    void showCandidates();
    void select(const std::string &label, navigation::Endpoint endpoint);

  public:
    sigc::signal<void()> changed;
    sigc::signal<void()> pick_requested;

    EndpointInput(const data::Map &map, const Glib::ustring &placeholder,
      const Glib::ustring &pick_label);
    std::optional<navigation::Endpoint> endpoint() const;
    const model::POS *point() const;
    void setPoint(const model::POS &point);
  };

  Gtk::Box root{Gtk::Orientation::VERTICAL};
  Gtk::Box mainView{Gtk::Orientation::HORIZONTAL};
  Gtk::Box leftBox{Gtk::Orientation::VERTICAL};
  Gtk::Box rightBox{Gtk::Orientation::VERTICAL};
  Gtk::Box statusBar{Gtk::Orientation::HORIZONTAL};
  Gtk::DrawingArea mapCanvas;
  Gtk::Label routeStatus;
  Gtk::ScrolledWindow routeDetailsScroll;
  Gtk::Label routeDetails;
  Gtk::Box routeControls{Gtk::Orientation::HORIZONTAL, 8};
  Gtk::DropDown routeMode{std::vector<Glib::ustring>{"最短路程", "最短时间"}};
  Gtk::Button confirmButton{"确定"};

  Glib::RefPtr<Gdk::Pixbuf> map_image;
  data::Map map;
  EndpointInput startInput;
  EndpointInput destInput;
  EndpointInput *picking = nullptr;
  std::optional<navigation::Route> current_route;

  void pickPoint(double x, double y);
  void updateRoute();
  void showRouteDetails();

public:
  MainWindow();
};

class Editor : public Gtk::ApplicationWindow {
  Gtk::Box root{Gtk::Orientation::VERTICAL};
  Gtk::Box toolBar{Gtk::Orientation::HORIZONTAL};
  Gtk::Button saveButton{"保存"};
  Gtk::Button undoButton{"撤销"};
  Gtk::DrawingArea canvas;
  Gtk::Box statusBar{Gtk::Orientation::HORIZONTAL};

  std::vector<drawing::CanvasNode> canvas_nodes;
  std::size_t saved_node_count = 0;
  Glib::RefPtr<Gdk::Pixbuf> map_image;

  data::Map map;

public:
  Editor() {
    root.append(toolBar);
    toolBar.append(saveButton);
    toolBar.append(undoButton);
    root.append(canvas);
    root.append(statusBar);

    const std::string filename = "maps/map.yaml";

    auto lclick = Gtk::GestureClick::create();
    lclick->set_button(GDK_BUTTON_PRIMARY);
    lclick->signal_pressed().connect([this](int, double x, double y) {
      const auto view =
        drawing::fitMap(*map_image, canvas.get_width(), canvas.get_height());
      const double image_x = (x - view.left) / view.zoom;
      const double image_y = (y - view.top) / view.zoom;

      if (image_x < 0 or image_y < 0 or image_x >= map_image->get_width() or
        image_y >= map_image->get_height()) {
        return;
      }

      canvas_nodes.emplace_back(
        image_x, image_y, 'N' + std::to_string(canvas_nodes.size() + 1));
      canvas.queue_draw();
    });
    canvas.add_controller(lclick);

    map_image = Gdk::Pixbuf::create_from_file("images/outdoor.jpg");
    map = data::buildMap(filename);
    for (const auto &[key, index] : map.node_index) {
      const auto &[x, y] = map.nodes.at(index).pos;
      canvas_nodes.emplace_back(x, y, key.substr(key.find('/') + 1));
    }
    saved_node_count = canvas_nodes.size();
    canvas.set_vexpand(true);
    canvas.set_draw_func(
      [this](const Cairo::RefPtr<Cairo::Context> &cr, int width, int height) {
        const auto view = drawing::fitMap(*map_image, width, height);
        drawing::drawMap(cr, map_image, map, canvas_nodes, view);
      });

    undoButton.signal_clicked().connect([this]() {
      if (canvas_nodes.size() <= saved_node_count)
        return;

      canvas_nodes.pop_back();
      canvas.queue_draw();
    });

    saveButton.signal_clicked().connect([this, filename]() {
      if (canvas_nodes.size() == saved_node_count)
        return;

      try {
        auto doc = YAML::LoadFile(filename);
        auto map_nodes = doc["nodes"];
        for (std::size_t i = saved_node_count; i < canvas_nodes.size(); ++i) {
          const auto &node = canvas_nodes[i];
          if (map_nodes[node.label])
            throw std::runtime_error("节点 " + node.label + " 的 ID 已存在");

          YAML::Node position(YAML::NodeType::Sequence);
          position.SetStyle(YAML::EmitterStyle::Flow);
          position.push_back(std::format("{}", node.x));
          position.push_back(std::format("{}", node.y));
          map_nodes[node.label] = position;
        }
        Glib::file_set_contents(filename, YAML::Dump(doc) + '\n');
        saved_node_count = canvas_nodes.size();
      } catch (std::exception &err) {
        std::cerr << "保存失败" << err.what() << '\n';
      }
    });

    set_child(root);
  }
};
} // namespace window
