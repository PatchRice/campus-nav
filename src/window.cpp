#include "window.hpp"
#include <chrono>
#include <ctime>
#include <span>
#include <utility>

namespace window {

namespace {

std::string localClock(std::chrono::system_clock::time_point instant) {
  const auto stamp = std::chrono::system_clock::to_time_t(instant);
  const auto local = *std::localtime(&stamp);
  char buffer[32];
  std::strftime(buffer, sizeof(buffer), "%m月%d日 %H:%M", &local);
  return buffer;
}

void styleNavigation() {
  const auto css = Gtk::CssProvider::create();
  css->load_from_data(R"css(
    .campus-nav { background: #f4f6f9; color: #1d2c3e; }
    .campus-nav .app-title {
      background: #172b42; color: white; font-size: 18px; font-weight: 700;
      padding: 13px 18px;
    }
    .campus-nav .floor-list { background: #edf2f8; padding: 14px 10px; }
    .campus-nav .group-title {
      color: #4b6078; font-weight: 700; margin-top: 10px; margin-left: 8px;
    }
    .campus-nav .floor-button {
      background: transparent; border: 1px solid transparent;
      border-radius: 7px; box-shadow: none; color: #243c56;
    }
    .campus-nav .floor-button:hover { background: #e1eaf5; }
    .campus-nav .floor-button:checked {
      background: #d7e9ff; border-color: #a6c7ec; color: #143f71;
      font-weight: 700;
    }
    .campus-nav .map-toolbar { background: #ffffff; padding: 8px 12px; }
    .campus-nav .map-title { font-size: 16px; font-weight: 700; }
    .campus-nav .route-panel { background: #ffffff; padding: 16px; }
    .campus-nav .route-title { font-size: 17px; font-weight: 700; }
    .campus-nav .route-status { color: #294f7b; font-weight: 700; }
    .campus-nav .route-layer.current-layer {
      background: #e0edff; color: #163f70;
    }
  )css");
  Gtk::StyleContext::add_provider_for_display(Gdk::Display::get_default(),
    css, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
}

} // namespace

MainWindow::EndpointInput::EndpointInput(const data::Map &map,
  const bool &easter_enabled,
  const Glib::ustring &placeholder, const Glib::ustring &pick_label)
  : Gtk::Box(Gtk::Orientation::VERTICAL, 4), pick_button(pick_label), map(map),
    easter_enabled(easter_enabled) {
  controls.set_spacing(4);
  entry.set_placeholder_text(placeholder);
  entry.set_width_chars(8);
  entry.set_max_width_chars(12);
  entry.set_hexpand(true);
  controls.append(entry);
  controls.append(search_button);
  controls.append(pick_button);
  append(controls);

  candidates.set_activate_on_single_click(true);
  results.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
  results.set_min_content_height(36);
  results.set_max_content_height(150);
  results.set_propagate_natural_height(true);
  results.set_child(candidates);
  results.set_visible(false);
  append(results);

  search_button.signal_clicked().connect(sigc::mem_fun(*this, &EndpointInput::showCandidates));
  entry.signal_activate().connect(sigc::mem_fun(*this, &EndpointInput::showCandidates));
  pick_button.signal_clicked().connect([this] { pick_requested.emit(); });
  entry_changed = entry.signal_changed().connect([this] {
    selected.reset();
    results.set_visible(false);
    changed.emit();
  });
  candidates.signal_row_activated().connect([this](Gtk::ListBoxRow *row) {
    if (matches.empty())
      return;
    const auto &match = matches.at(row->get_index());
    select(match.name, match.nodes);
  });
}

void MainWindow::EndpointInput::showCandidates() {
  matches = navigation::search(map, entry.get_text().raw(), easter_enabled);
  while (auto *row = candidates.get_row_at_index(0))
    candidates.remove(*row);

  if (matches.empty()) {
    candidates.append(*Gtk::make_managed<Gtk::Label>("没有匹配的地点或节点"));
  } else {
    for (const auto &match : matches) {
      auto *label = Gtk::make_managed<Gtk::Label>(match.name);
      label->set_xalign(0);
      label->set_wrap(true);
      label->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
      label->set_max_width_chars(18);
      label->set_margin(6);
      candidates.append(*label);
    }
  }
  results.set_visible(true);
}

void MainWindow::EndpointInput::select(const std::string &label,
  navigation::Endpoint endpoint) {
  entry_changed.block();
  entry.set_text(label);
  entry_changed.unblock();
  selected = std::move(endpoint);
  results.set_visible(false);
  changed.emit();
}

std::optional<navigation::Endpoint> MainWindow::EndpointInput::endpoint() const {
  if (selected)
    return selected;
  auto nodes = navigation::findNodes(map, entry.get_text().raw(), easter_enabled);
  if (nodes.empty())
    return std::nullopt;
  return navigation::Endpoint{std::move(nodes)};
}

const model::POS *MainWindow::EndpointInput::point() const {
  return selected ? std::get_if<model::POS>(&*selected) : nullptr;
}

void MainWindow::EndpointInput::setPoint(const model::POS &point) {
  const auto &[x, y] = point;
  select(std::format("地图点 ({:.0f}, {:.0f})", x, y), point);
}

void MainWindow::EndpointInput::setNode(const std::string &id, model::NodeId node) {
  select(id, std::vector<model::NodeId>{node});
}

MainWindow::MainWindow()
  : map(data::buildCampus("maps/links.yaml")),
    startInput(map, easter_enabled, "起点名称或节点", "选起点"),
    destInput(map, easter_enabled, "终点名称或节点", "选终点") {
  set_title("校园导航 · 楼层地图");
  set_default_size(1260, 800);
  styleNavigation();
  root.add_css_class("campus-nav");
  appTitle.add_css_class("app-title");
  appTitle.set_xalign(0);
  root.append(appTitle);
  root.append(mainView);
  floorList.add_css_class("floor-list");
  floorList.set_size_request(148, -1);
  mainView.append(floorList);
  mainView.append(leftBox);
  mainView.append(rightBox);
  std::string group;
  for (std::size_t i = 0; i < map.layers.size(); ++i) {
    const auto &layer = map.layers[i];
    const auto heading = layer.building.empty() ? "校园" : layer.building;
    if (group != heading) {
      auto *label = Gtk::make_managed<Gtk::Label>(heading);
      label->set_xalign(0);
      label->add_css_class("group-title");
      floorList.append(*label);
      group = heading;
    }
    auto *button = Gtk::make_managed<Gtk::ToggleButton>(layer.level);
    button->add_css_class("floor-button");
    if (!floor_buttons.empty())
      button->set_group(*floor_buttons.front());
    button->signal_toggled().connect([this, i, button] {
      if (button->get_active())
        showLayer(i);
    });
    button->set_tooltip_text(layer.name);
    floorList.append(*button);
    floor_buttons.push_back(button);
    map_images.push_back(drawing::loadLayerImage(layer));
  }
  layer_nodes.resize(map.layers.size());
  for (const auto &[id, index] : map.node_index) {
    const auto &node = map.nodes.at(index);
    const auto &labels = map.layers[node.layer].node_labels;
    const auto label = labels.find(id);
    if (node.layer == 0 && label == labels.end())
      continue;
    const auto [x, y] = node.pos;
    layer_nodes[node.layer].push_back({x, y, label == labels.end() ? "" : label->second});
  }
  mapToolbar.add_css_class("map-toolbar");
  mapTitle.add_css_class("map-title");
  mapTitle.set_xalign(0);
  mapTitle.set_hexpand(true);
  mapTitle.set_ellipsize(Pango::EllipsizeMode::END);
  mapToolbar.append(mapTitle);
  mapToolbar.append(zoomOut);
  mapToolbar.append(zoomIn);
  mapToolbar.append(zoomReset);
  zoomOut.set_tooltip_text("缩小地图");
  zoomIn.set_tooltip_text("放大地图；放大后可用右键拖动");
  leftBox.append(mapToolbar);
  leftBox.append(mapCanvas);
  mainView.set_vexpand(true);
  leftBox.set_hexpand(true);
  rightBox.set_hexpand(false);
  mapCanvas.set_hexpand(true);
  mapCanvas.set_vexpand(true);
  rightBox.set_spacing(10);
  rightBox.set_size_request(282, -1);
  rightBox.add_css_class("route-panel");
  routeTitle.set_xalign(0);
  routeTitle.add_css_class("route-title");
  startLabel.set_xalign(0);
  destLabel.set_xalign(0);
  rightBox.append(routeTitle);
  rightBox.append(startLabel);
  rightBox.append(startInput);
  rightBox.append(destLabel);
  rightBox.append(destInput);
  rightBox.append(sunsetMode);
  rightBox.append(easterMode);
  easterMode.set_tooltip_text("开启后可搜索月球彩蛋点，并显示它与各节点的连接");
  routeControls.append(routeMode);
  routeControls.append(confirmButton);
  rightBox.append(routeControls);
  rightBox.append(routeStatus);
  timeDetails.set_xalign(0);
  timeDetails.set_wrap(true);
  timeDetails.set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  timeDetails.set_max_width_chars(24);
  rightBox.append(timeDetails);
  confirmButton.add_css_class("suggested-action");
  routeStatus.set_hexpand(true);
  routeStatus.set_wrap(true);
  routeStatus.set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  routeStatus.set_max_width_chars(24);
  routeStatus.set_xalign(0);
  routeStatus.add_css_class("route-status");

  routeDetails.set_xalign(0);
  routeDetails.set_yalign(0);
  routeDetails.set_wrap(true);
  routeDetails.set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  routeDetails.set_max_width_chars(24);
  routeDetailsScroll.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
  routeDetailsScroll.set_vexpand(true);
  routeContent.append(routeLayers);
  routeContent.append(routeDetails);
  routeDetailsScroll.set_child(routeContent);
  routeDetailsScroll.set_visible(false);
  rightBox.append(routeDetailsScroll);

  mapCanvas.set_draw_func(
    [this](const Cairo::RefPtr<Cairo::Context> &cr, int width, int height) {
      if (width <= 0 || height <= 0)
        return;
      cr->set_source_rgb(0.91, 0.93, 0.96);
      cr->paint();
      const auto layer = active_layer;
      const auto &image = map_images.at(layer);
      const auto view = mapView(width, height);
      drawing::drawMap(cr, image, map, layer_nodes[layer], view, layer,
        easter_enabled);
      if (current_route) {
        for (const auto &segment : current_route->segments)
          if (segment.layer == layer)
            drawing::drawRoute(cr, segment.path, view);
      } else if (layer == 0) {
        if (const auto *point = startInput.point())
          drawing::drawRoute(cr, std::span{point, 1}, view);
        if (const auto *point = destInput.point())
          drawing::drawRoute(cr, std::span{point, 1}, view);
      }
    });
  mapCanvas.set_has_tooltip(true);
  mapCanvas.signal_query_tooltip().connect(
    [this](int x, int y, bool keyboard_mode, const Glib::RefPtr<Gtk::Tooltip> &tooltip) {
      if (keyboard_mode || active_layer == 0)
        return false;
      const auto view = mapView(mapCanvas.get_width(), mapCanvas.get_height());
      const auto *node = indoorNodeAt(x, y, view);
      if (!node)
        return false;
      for (const auto &place : map.places) {
        for (const auto &entry : place.entrances) {
          if (entry.node_id == node->second && !entry.name.empty()) {
            tooltip->set_text(entry.name + "\n" + node->first);
            return true;
          }
        }
      }
      tooltip->set_text(node->first);
      return true;
    }, false);
  zoomIn.signal_clicked().connect([this] { changeZoom(1.35); });
  zoomOut.signal_clicked().connect([this] { changeZoom(1.0 / 1.35); });
  zoomReset.signal_clicked().connect([this] {
    zoom_factor = 1;
    pan_x = pan_y = 0;
    mapCanvas.queue_draw();
  });
  auto drag = Gtk::GestureDrag::create();
  drag->set_button(GDK_BUTTON_SECONDARY);
  drag->signal_drag_begin().connect([this](double, double) {
    const int width = mapCanvas.get_width();
    const int height = mapCanvas.get_height();
    const auto &image = *map_images.at(active_layer);
    const auto view = mapView(width, height);
    drag_start_x = view.left - (width - image.get_width() * view.zoom) / 2;
    drag_start_y = view.top - (height - image.get_height() * view.zoom) / 2;
  });
  drag->signal_drag_update().connect([this](double dx, double dy) {
    pan_x = drag_start_x + dx;
    pan_y = drag_start_y + dy;
    mapCanvas.queue_draw();
  });
  mapCanvas.add_controller(drag);

  const auto clearRoute = [this] {
    picking = nullptr;
    current_route.reset();
    routeStatus.set_text("");
    timeDetails.set_text("");
    showRouteDetails();
    mapCanvas.queue_draw();
  };
  startInput.changed.connect(clearRoute);
  destInput.changed.connect(clearRoute);
  startInput.pick_requested.connect([this] {
    picking = &startInput;
    routeStatus.set_text("请在地图上点击起点，室内请选择已标节点");
  });
  destInput.pick_requested.connect([this] {
    picking = &destInput;
    routeStatus.set_text("请在地图上点击终点，室内请选择已标节点");
  });
  auto click = Gtk::GestureClick::create();
  click->set_button(GDK_BUTTON_PRIMARY);
  click->signal_pressed().connect([this](int, double x, double y) { pickPoint(x, y); });
  mapCanvas.add_controller(click);
  confirmButton.signal_clicked().connect(sigc::mem_fun(*this, &MainWindow::updateRoute));
  routeMode.property_selected().signal_changed().connect([this] {
    if (current_route)
      updateRoute();
  });
  sunsetMode.signal_toggled().connect([this] {
    if (sunsetMode.get_active() && map.sunset_node && !destInput.endpoint())
      destInput.setNode("足球场夕阳观景点", *map.sunset_node);
    updateTimePlan();
  });
  easterMode.signal_toggled().connect([this] {
    easter_enabled = easterMode.get_active();
    current_route.reset();
    routeStatus.set_text(easter_enabled ? "彩蛋已开启：可搜索 MOON" : "彩蛋已关闭");
    timeDetails.set_text("");
    showRouteDetails();
    mapCanvas.queue_draw();
  });
  set_child(root);
  showLayer(0);
}

void MainWindow::showLayer(std::size_t layer) {
  if (active_layer != layer) {
    zoom_factor = 1;
    pan_x = pan_y = 0;
  }
  active_layer = layer;
  floor_buttons.at(layer)->set_active(true);
  mapTitle.set_text(map.layers.at(layer).name);
  for (const auto &[button, target] : route_buttons) {
    if (target == layer)
      button->add_css_class("current-layer");
    else
      button->remove_css_class("current-layer");
  }
  mapCanvas.queue_draw();
}

drawing::MapView MainWindow::mapView(int width, int height) const {
  const auto &image = *map_images.at(active_layer);
  if (easter_enabled && active_layer == 0 && map.easter_node) {
    const double sky = -std::get<1>(map.nodes[*map.easter_node].pos) + 80;
    const double zoom = std::min(width / static_cast<double>(image.get_width()),
      height / (image.get_height() + sky)) * zoom_factor;
    const double left = (width - image.get_width() * zoom) / 2;
    const double top = (height - (image.get_height() + sky) * zoom) / 2 + sky * zoom;
    return {zoom, left + pan_x, top + pan_y};
  }
  const double zoom = drawing::fitMap(image, width, height).zoom * zoom_factor;
  const double left = (width - image.get_width() * zoom) / 2;
  const double top = (height - image.get_height() * zoom) / 2;
  const double limit_x = std::max(0.0, -left);
  const double limit_y = std::max(0.0, -top);
  return {zoom, left + std::clamp(pan_x, -limit_x, limit_x),
    top + std::clamp(pan_y, -limit_y, limit_y)};
}

void MainWindow::changeZoom(double factor) {
  const double next = std::clamp(zoom_factor * factor, 1.0, 8.0);
  const int width = mapCanvas.get_width();
  const int height = mapCanvas.get_height();
  const auto &image = *map_images.at(active_layer);
  const auto view = mapView(width, height);
  pan_x = (view.left - (width - image.get_width() * view.zoom) / 2) * next / zoom_factor;
  pan_y = (view.top - (height - image.get_height() * view.zoom) / 2) * next / zoom_factor;
  zoom_factor = next;
  mapCanvas.queue_draw();
}

const std::pair<const std::string, model::NodeId> *MainWindow::indoorNodeAt(
  double x, double y, const drawing::MapView &view) const {
  if (view.zoom <= 0)
    return nullptr;
  const std::pair<const std::string, model::NodeId> *nearest = nullptr;
  double best = 10;
  for (const auto &entry : map.node_index) {
    const auto &node = map.nodes[entry.second];
    if (node.layer != active_layer)
      continue;
    const auto [nx, ny] = node.pos;
    const auto distance = std::hypot(x - (view.left + nx * view.zoom),
      y - (view.top + ny * view.zoom));
    if (distance < best) {
      nearest = &entry;
      best = distance;
    }
  }
  return nearest;
}

void MainWindow::pickPoint(double x, double y) {
  if (!picking)
    return;
  const auto layer = active_layer;
  const auto &image = map_images.at(layer);
  const auto view = mapView(mapCanvas.get_width(), mapCanvas.get_height());
  if (view.zoom <= 0)
    return;
  if (layer == 0 && easter_enabled && map.easter_node) {
    const auto moon = *map.easter_node;
    const auto [mx, my] = map.nodes[moon].pos;
    if (std::hypot(x - (view.left + mx * view.zoom),
        y - (view.top + my * view.zoom)) < 18) {
      auto *input = std::exchange(picking, nullptr);
      input->setNode("outdoor/MOON", moon);
      routeStatus.set_text("已选择月球彩蛋点");
      return;
    }
  }
  const double image_x = (x - view.left) / view.zoom;
  const double image_y = (y - view.top) / view.zoom;
  if (image_x < 0 || image_y < 0 || image_x >= image->get_width() ||
      image_y >= image->get_height())
    return;

  if (layer != 0) {
    const auto *nearest = indoorNodeAt(x, y, view);
    if (!nearest) {
      routeStatus.set_text("请点击已有的室内节点");
      return;
    }
    auto *input = std::exchange(picking, nullptr);
    input->setNode(nearest->first, nearest->second);
    routeStatus.set_text(input == &startInput ? "已设置起点节点" : "已设置终点节点");
    return;
  }

  auto *input = std::exchange(picking, nullptr);
  input->setPoint(model::POS{image_x, image_y});
  routeStatus.set_text(input == &startInput ? "已设置起点坐标" : "已设置终点坐标");
}

void MainWindow::updateRoute() {
  picking = nullptr;
  current_route.reset();
  const auto start = startInput.endpoint();
  const auto dest = destInput.endpoint();
  if (!start) {
    routeStatus.set_text("请选择起点，或输入完整地点名或节点 ID");
  } else if (!dest) {
    routeStatus.set_text("请选择终点，或输入完整地点名或节点 ID");
  } else {
    const auto mode = routeMode.get_selected() == 1
      ? route::RouteCmpBy::Time : route::RouteCmpBy::Distance;
    current_route = navigation::findRoute(map, *start, *dest, mode,
      easter_enabled);
    if (current_route) {
      if (std::ranges::none_of(current_route->segments,
          [this](const auto &segment) { return segment.layer == active_layer; }))
        showLayer(current_route->segments.front().layer);
      if (current_route->moon_route) {
        constexpr double seconds_per_year = 365.25 * 24 * 60 * 60;
        routeStatus.set_text(std::format("{:.1f} 公里，预计耗时 {:.2f} 年",
          current_route->distance / 1000, current_route->time / seconds_per_year));
      } else {
        routeStatus.set_text(std::format("{:.1f} 米，预计耗时 {:.0f} 秒",
          current_route->distance, current_route->time));
      }
    } else {
      routeStatus.set_text("起点与终点之间没有可达路线");
    }
  }
  showRouteDetails();
  updateTimePlan();
  mapCanvas.queue_draw();
}

void MainWindow::updateTimePlan() {
  timeDetails.set_text("");
  if (!sunsetMode.get_active() || !current_route)
    return;
  if (current_route->moon_route) {
    timeDetails.set_text("月球彩蛋路线不适用今日赏夕阳计划");
    return;
  }
  if (current_route->segments.empty() || current_route->segments.back().layer != 0) {
    timeDetails.set_text("赏夕阳请把终点选在室外地图上");
    return;
  }
  if (!map.coordinates) {
    timeDetails.set_text("请先在 maps/links.yaml 中设置校园经纬度");
    return;
  }
  const auto now = std::chrono::system_clock::now();
  const auto sun = sunset::today((*map.coordinates)[0], (*map.coordinates)[1], now);
  if (!sun) {
    timeDetails.set_text("今天该位置无法计算日落时刻");
    return;
  }
  const auto schedule = sunset::plan(now, current_route->time, *sun);
  std::string text = "今日赏夕阳计划\n";
  text += "出发：" + localClock(now) + "\n";
  text += "到达：" + localClock(schedule.arrival) + "\n";
  text += "预计日落：" + localClock(schedule.sunset) + "\n";
  if (schedule.in_time) {
    const auto minutes = std::chrono::duration_cast<std::chrono::minutes>(
      schedule.sunset - schedule.arrival + std::chrono::seconds{59}).count();
    text += std::format("到达后等候约 {} 分钟，等到日落时刻", minutes);
  } else {
    text += "按当前时间出发会错过今天的日落";
  }
  text += "\n实际能否看见取决于天气和遮挡";
  timeDetails.set_text(text);
}

void MainWindow::showRouteDetails() {
  route_buttons.clear();
  while (auto *child = routeLayers.get_first_child())
    routeLayers.remove(*child);
  if (!current_route ||
      (current_route->steps.empty() && current_route->start_entrance.empty() &&
        current_route->destination_entrance.empty())) {
    routeDetailsScroll.set_visible(false);
    return;
  }

  const auto &route = *current_route;
  if (route.segments.size() > 1) {
    for (std::size_t i = 0; i < route.segments.size(); ++i) {
      const auto layer = route.segments[i].layer;
      auto *button = Gtk::make_managed<Gtk::Button>(
        std::format("{}  {}", i + 1, map.layers.at(layer).name));
      button->add_css_class("route-layer");
      if (layer == active_layer)
        button->add_css_class("current-layer");
      button->signal_clicked().connect([this, layer] { showLayer(layer); });
      routeLayers.append(*button);
      route_buttons.emplace_back(button, layer);
    }
  }
  std::string text = "路线明细\n\n";
  text += route.start_entrance.empty() ? "起点" : route.start_entrance;
  for (const auto &step : route.steps) {
    text += "\n→ " + step.name;
    if (step.distance > 0)
      text += route.moon_route
        ? std::format(" - {:.1f} 公里", step.distance / 1000)
        : std::format(" - {:.1f} 米", step.distance);
  }
  if (!route.steps.empty() || route.start_entrance != route.destination_entrance) {
    text += "\n→ ";
    text += route.destination_entrance.empty() ? "终点" : route.destination_entrance;
  }
  routeDetails.set_text(text);
  routeDetailsScroll.get_vadjustment()->set_value(0);
  routeDetailsScroll.set_visible(true);
}

} // namespace window
