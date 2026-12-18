#pragma once

#include "data.hpp"
#include "draw.hpp"
#include "navigation.hpp"
#include "sunset.hpp"
#include <algorithm>
#include <cairomm/context.h>
#include <cairomm/refptr.h>
#include <cmath>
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
    const bool &easter_enabled;
    sigc::slot<bool(const std::string &)> search_override;
    std::vector<navigation::Candidate> matches;
    std::optional<navigation::Endpoint> selected;
    sigc::connection entry_changed;

    void showCandidates();
    void select(const std::string &label, navigation::Endpoint endpoint);

  public:
    sigc::signal<void()> changed;
    sigc::signal<void()> pick_requested;

    EndpointInput(const data::Map &map, const bool &easter_enabled,
      const Glib::ustring &placeholder, const Glib::ustring &pick_label,
      sigc::slot<bool(const std::string &)> search_override = {});
    std::optional<navigation::Endpoint> endpoint() const;
    std::string text() const;
    bool hasSelectedNode(model::NodeId node) const;
    const model::POS *point() const;
    void setPoint(const model::POS &point);
    void setNode(const std::string &id, model::NodeId node);
  };

  Gtk::Box root{Gtk::Orientation::VERTICAL};
  Gtk::Label appTitle{"校园导航"};
  Gtk::Box mainView{Gtk::Orientation::HORIZONTAL};
  Gtk::Box floorList{Gtk::Orientation::VERTICAL, 6};
  Gtk::Box leftBox{Gtk::Orientation::VERTICAL};
  Gtk::Box mapToolbar{Gtk::Orientation::HORIZONTAL, 6};
  Gtk::Label mapTitle;
  Gtk::Button zoomOut{"−"};
  Gtk::Button zoomIn{"+"};
  Gtk::Button zoomReset{"适应窗口"};
  Gtk::Box rightBox{Gtk::Orientation::VERTICAL};
  Gtk::Overlay mapOverlay;
  Gtk::DrawingArea mapCanvas;
  Gtk::Button moonHint{"☾"};
  Gtk::Revealer moonAward;
  Gtk::CenterBox moonAwardBackdrop;
  Gtk::Box moonAwardCard{Gtk::Orientation::VERTICAL, 8};
  Gtk::Label moonAwardHeading{"隐藏成就解锁"};
  Gtk::Label moonAwardTitle{"校园之外"};
  Gtk::Label moonAwardTrip;
  Gtk::Label moonAwardDistance;
  Gtk::Label moonAwardTime;
  Gtk::Button moonAwardClose{"返回地图"};
  Gtk::Label routeTitle{"路线规划"};
  Gtk::Label startLabel{"起点"};
  Gtk::Label destLabel{"终点"};
  Gtk::Label routeStatus;
  Gtk::Button moonBadge{"☾  校园之外"};
  Gtk::Label timeDetails;
  Gtk::ScrolledWindow routeDetailsScroll;
  Gtk::Box routeContent{Gtk::Orientation::VERTICAL, 8};
  Gtk::Box routeLayers{Gtk::Orientation::VERTICAL, 4};
  Gtk::Label routeDetails;
  Gtk::Box routeControls{Gtk::Orientation::HORIZONTAL, 8};
  Gtk::DropDown routeMode{std::vector<Glib::ustring>{"最短路程", "最短时间"}};
  Gtk::CheckButton sunsetMode{"赏夕阳（今日）"};
  Gtk::Button confirmButton{"规划路线"};

  data::Map map;
  bool easter_enabled = false;
  bool moon_unlocked = false;
  guint moon_tick = 0;
  double moon_route_progress = 1.0;
  std::vector<Glib::RefPtr<Gdk::Pixbuf>> map_images;
  std::vector<std::vector<drawing::CanvasNode>> layer_nodes;
  std::vector<Gtk::ToggleButton *> floor_buttons;
  std::vector<std::pair<Gtk::Button *, std::size_t>> route_buttons;
  std::size_t active_layer = 0;
  double zoom_factor = 1;
  double pan_x = 0;
  double pan_y = 0;
  double drag_start_x = 0;
  double drag_start_y = 0;
  EndpointInput startInput;
  EndpointInput destInput;
  EndpointInput *picking = nullptr;
  std::optional<navigation::Route> current_route;

  void pickPoint(double x, double y);
  const std::pair<const std::string, model::NodeId> *indoorNodeAt(
    double x, double y, const drawing::MapView &view) const;
  void showLayer(std::size_t layer);
  void resetMapView();
  void changeZoom(double factor);
  drawing::MapView mapView(int width, int height, bool apply_pan = true) const;
  bool showMoonOnMap() const;
  bool selectMoonKeyword(const std::string &query);
  void selectMoon();
  void setupMoonControls();
  void clearMoonAward();
  void updateMoonAward();
  void showMoonAward();
  void closeMoonAward();
  void updateRoute();
  void updateTimePlan();
  void showRouteDetails();

public:
  MainWindow();
};

class Editor : public Gtk::ApplicationWindow {
  Gtk::Box root{Gtk::Orientation::VERTICAL};
  Gtk::Box toolBar{Gtk::Orientation::HORIZONTAL};
  Gtk::Button saveButton{"保存"};
  Gtk::Button undoButton{"撤销"};
  Gtk::Button zoomOutButton{"缩小 −"};
  Gtk::Button zoomInButton{"放大 +"};
  Gtk::Button resetZoomButton{"适应窗口"};
  Gtk::Label zoomLabel{"100%"};
  Gtk::DrawingArea canvas;
  Gtk::Box statusBar{Gtk::Orientation::HORIZONTAL};
  Gtk::Label helpLabel{"滚轮缩放 · 右键拖动平移 · 左键标点"};

  std::vector<drawing::CanvasNode> canvas_nodes;
  std::size_t saved_node_count = 0;
  Glib::RefPtr<Gdk::Pixbuf> map_image;

  data::Map map;
  double zoom_factor = 1.0;
  double pan_x = 0.0;
  double pan_y = 0.0;
  double drag_start_x = 0.0;
  double drag_start_y = 0.0;
  double pointer_x = 0.0;
  double pointer_y = 0.0;

  drawing::MapView currentView() const {
    auto view = drawing::fitMap(*map_image, canvas.get_width(), canvas.get_height());
    view.zoom *= zoom_factor;
    view.left = (canvas.get_width() - map_image->get_width() * view.zoom) / 2 + pan_x;
    view.top = (canvas.get_height() - map_image->get_height() * view.zoom) / 2 + pan_y;
    return view;
  }

  void zoomAt(double factor, double x, double y) {
    if (canvas.get_width() <= 0 || canvas.get_height() <= 0)
      return;

    const auto before = currentView();
    const double image_x = (x - before.left) / before.zoom;
    const double image_y = (y - before.top) / before.zoom;
    const double next_zoom = std::clamp(zoom_factor * factor, 1.0, 8.0);
    if (next_zoom == zoom_factor)
      return;

    zoom_factor = next_zoom;
    const auto after = currentView();
    pan_x += x - (after.left + image_x * after.zoom);
    pan_y += y - (after.top + image_y * after.zoom);
    zoomLabel.set_text(std::to_string(static_cast<int>(std::round(zoom_factor * 100))) + "%");
    canvas.queue_draw();
  }

public:
  Editor() {
    set_title("campus-nav 标点编辑器");
    set_default_size(1000, 800);
    root.append(toolBar);
    toolBar.append(saveButton);
    toolBar.append(undoButton);
    toolBar.append(zoomOutButton);
    toolBar.append(zoomLabel);
    toolBar.append(zoomInButton);
    toolBar.append(resetZoomButton);
    root.append(canvas);
    root.append(statusBar);
    statusBar.append(helpLabel);

    const std::string filename = "maps/map.yaml";

    auto lclick = Gtk::GestureClick::create();
    lclick->set_button(GDK_BUTTON_PRIMARY);
    lclick->signal_pressed().connect([this](int, double x, double y) {
      if (canvas.get_width() <= 0 || canvas.get_height() <= 0)
        return;
      const auto view = currentView();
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

    zoomInButton.signal_clicked().connect([this]() {
      zoomAt(1.25, canvas.get_width() / 2.0, canvas.get_height() / 2.0);
    });
    zoomOutButton.signal_clicked().connect([this]() {
      zoomAt(1.0 / 1.25, canvas.get_width() / 2.0, canvas.get_height() / 2.0);
    });
    resetZoomButton.signal_clicked().connect([this]() {
      zoom_factor = 1.0;
      pan_x = 0.0;
      pan_y = 0.0;
      zoomLabel.set_text("100%");
      canvas.queue_draw();
    });

    auto motion = Gtk::EventControllerMotion::create();
    motion->signal_motion().connect([this](double x, double y) {
      pointer_x = x;
      pointer_y = y;
    });
    canvas.add_controller(motion);

    auto scroll = Gtk::EventControllerScroll::create();
    scroll->set_flags(Gtk::EventControllerScroll::Flags::VERTICAL);
    scroll->signal_scroll().connect([this](double, double dy) {
      const double x = pointer_x == 0.0 ? canvas.get_width() / 2.0 : pointer_x;
      const double y = pointer_y == 0.0 ? canvas.get_height() / 2.0 : pointer_y;
      zoomAt(std::exp(-dy * 0.12), x, y);
      return true;
    }, false);
    canvas.add_controller(scroll);

    auto drag = Gtk::GestureDrag::create();
    drag->set_button(GDK_BUTTON_SECONDARY);
    drag->signal_drag_begin().connect([this](double, double) {
      drag_start_x = pan_x;
      drag_start_y = pan_y;
    });
    drag->signal_drag_update().connect([this](double dx, double dy) {
      pan_x = drag_start_x + dx;
      pan_y = drag_start_y + dy;
      canvas.queue_draw();
    });
    canvas.add_controller(drag);

    map_image = Gdk::Pixbuf::create_from_file("images/outdoor.jpg");
    map = data::buildMap(filename);
    for (const auto &[key, index] : map.node_index) {
      const auto &[x, y] = map.nodes.at(index).pos;
      canvas_nodes.emplace_back(x, y, key.substr(key.find('/') + 1));
    }
    saved_node_count = canvas_nodes.size();
    canvas.set_hexpand(true);
    canvas.set_vexpand(true);
    canvas.set_draw_func(
      [this](const Cairo::RefPtr<Cairo::Context> &cr, int width, int height) {
        if (width <= 0 || height <= 0)
          return;
        const auto view = currentView();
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
