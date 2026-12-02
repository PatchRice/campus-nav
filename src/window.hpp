#pragma once

#include "data.hpp"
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
#include <string>
#include <vector>
#include <yaml-cpp/yaml.h>

namespace window {
class MainWindow : public Gtk::ApplicationWindow {
  Gtk::Box root{Gtk::Orientation::VERTICAL};
  Gtk::Box mainView{Gtk::Orientation::HORIZONTAL};
  Gtk::Box leftBox{Gtk::Orientation::VERTICAL};
  Gtk::Box rightBox{Gtk::Orientation::VERTICAL};
  Gtk::Box inputHeaderBox{Gtk::Orientation::HORIZONTAL};
  Gtk::Box startAndDestInputBox{Gtk::Orientation::VERTICAL};
  Gtk::Box statusBar{Gtk::Orientation::HORIZONTAL};

  Gtk::Entry startEntry;
  Gtk::Entry destEntry;
  Gtk::Button confirmButton{"确定"};

public:
  MainWindow() {
    auto map = data::buildMap("maps/map.yaml");

    set_title("campus-nav");
    set_default_size(1000, 800);
    root.append(mainView);
    mainView.append(leftBox);
    mainView.append(rightBox);
    rightBox.append(inputHeaderBox);
    inputHeaderBox.append(startAndDestInputBox);
    startEntry.set_placeholder_text("请输入始发地");
    destEntry.set_placeholder_text("请输入目的地");
    startAndDestInputBox.append(startEntry);
    startAndDestInputBox.append(destEntry);
    inputHeaderBox.append(confirmButton);
    root.append(statusBar);
    set_child(root);
  }
};

struct CanvasNode {
  double x;
  double y;
  std::string label;
};

class Editor : public Gtk::ApplicationWindow {
  Gtk::Box root{Gtk::Orientation::VERTICAL};
  Gtk::Box toolBar{Gtk::Orientation::HORIZONTAL};
  Gtk::Button saveButton{"保存"};
  Gtk::Button undoButton{"撤销"};
  Gtk::DrawingArea canvas;
  Gtk::Box statusBar{Gtk::Orientation::HORIZONTAL};

  std::vector<CanvasNode> canvas_nodes;
  std::size_t saved_node_count = 0;
  Glib::RefPtr<Gdk::Pixbuf> map_image;

  data::Map map;

  struct MapView {
    double zoom;
    double left;
    double top;
  };

  MapView fitMap(int width, int height) const {
    const double image_width = map_image->get_width();
    const double image_height = map_image->get_height();
    const double zoom = std::min(width / image_width, height / image_height);

    return {zoom, (width - image_width * zoom) / 2,
      (height - image_height * zoom) / 2};
  }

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
      const auto view = fitMap(canvas.get_width(), canvas.get_height());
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
        const auto view = fitMap(width, height);
        cr->save();
        cr->translate(view.left, view.top);
        cr->scale(view.zoom, view.zoom);

        Gdk::Cairo::set_source_pixbuf(cr, map_image, 0, 0);
        cr->paint();
        cr->restore();

        cr->set_source_rgb(0.1, 0.4, 0.8);
        cr->set_line_width(3);
        for (std::size_t from = 0; from < map.nodes.size(); ++from) {
          const auto &node = map.nodes[from];
          const auto &[x1, y1] = node.pos;

          for (const auto &edge : node.edges) {
            if (from >= edge.dest_id)
              continue;

            const auto &[x2, y2] = map.nodes[edge.dest_id].pos;
            cr->move_to(view.left + x1 * view.zoom, view.top + y1 * view.zoom);
            cr->line_to(view.left + x2 * view.zoom, view.top + y2 * view.zoom);
          }
        }
        cr->stroke();

        for (const auto &node : canvas_nodes) {
          const double x = view.left + node.x * view.zoom;
          const double y = view.top + node.y * view.zoom;

          cr->arc(x, y, 4, 0, 2 * std::numbers::pi);
          cr->set_source_rgb(0.1, 0.4, 0.8);
          cr->fill_preserve();

          cr->set_source_rgb(1, 1, 1);
          cr->set_line_width(2);
          cr->stroke();

          cr->set_font_size(14);
          cr->move_to(x + 9, y + 4);
          cr->text_path(node.label);
          cr->set_source_rgb(1, 1, 1);
          cr->set_line_width(3);
          cr->stroke_preserve();
          cr->set_source_rgb(0.08, 0.12, 0.18);
          cr->fill();
        }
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
