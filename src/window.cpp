#include "window.hpp"
#include <span>
#include <utility>

namespace window {

MainWindow::EndpointInput::EndpointInput(const data::Map &map,
  const Glib::ustring &placeholder, const Glib::ustring &pick_label)
  : Gtk::Box(Gtk::Orientation::VERTICAL, 4), pick_button(pick_label), map(map) {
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
  matches = navigation::search(map, entry.get_text().raw());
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
  auto nodes = navigation::findNodes(map, entry.get_text().raw());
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

MainWindow::MainWindow()
  : map_image(Gdk::Pixbuf::create_from_file("images/outdoor.jpg")),
    map(data::buildMap("maps/map.yaml")),
    startInput(map, "起点名称或节点", "选起点"),
    destInput(map, "终点名称或节点", "选终点") {
  set_title("campus-nav");
  set_default_size(1000, 800);
  root.append(mainView);
  mainView.append(leftBox);
  mainView.append(rightBox);
  leftBox.append(mapCanvas);
  mainView.set_vexpand(true);
  leftBox.set_hexpand(true);
  rightBox.set_hexpand(false);
  mapCanvas.set_hexpand(true);
  mapCanvas.set_vexpand(true);
  rightBox.set_spacing(8);
  rightBox.set_margin(8);
  rightBox.append(startInput);
  rightBox.append(destInput);
  routeControls.append(routeMode);
  routeControls.append(confirmButton);
  rightBox.append(routeControls);
  rightBox.append(statusBar);
  confirmButton.set_halign(Gtk::Align::START);
  statusBar.append(routeStatus);
  routeStatus.set_hexpand(true);
  routeStatus.set_wrap(true);
  routeStatus.set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  routeStatus.set_max_width_chars(18);
  routeStatus.set_xalign(0);

  routeDetails.set_xalign(0);
  routeDetails.set_yalign(0);
  routeDetails.set_wrap(true);
  routeDetails.set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  routeDetails.set_max_width_chars(18);
  routeDetailsScroll.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
  routeDetailsScroll.set_vexpand(true);
  routeDetailsScroll.set_child(routeDetails);
  routeDetailsScroll.set_visible(false);
  rightBox.append(routeDetailsScroll);

  mapCanvas.set_draw_func(
    [this](const Cairo::RefPtr<Cairo::Context> &cr, int width, int height) {
      const auto view = drawing::fitMap(*map_image, width, height);
      drawing::drawMap(cr, map_image, map, {}, view);
      if (current_route) {
        drawing::drawRoute(cr, current_route->path, view);
      } else {
        if (const auto *point = startInput.point())
          drawing::drawRoute(cr, std::span{point, 1}, view);
        if (const auto *point = destInput.point())
          drawing::drawRoute(cr, std::span{point, 1}, view);
      }
    });

  const auto clearRoute = [this] {
    picking = nullptr;
    current_route.reset();
    routeStatus.set_text("");
    showRouteDetails();
    mapCanvas.queue_draw();
  };
  startInput.changed.connect(clearRoute);
  destInput.changed.connect(clearRoute);
  startInput.pick_requested.connect([this] {
    picking = &startInput;
    routeStatus.set_text("请在地图上点击起点");
  });
  destInput.pick_requested.connect([this] {
    picking = &destInput;
    routeStatus.set_text("请在地图上点击终点");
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
  set_child(root);
}

void MainWindow::pickPoint(double x, double y) {
  if (!picking)
    return;
  const auto view = drawing::fitMap(*map_image, mapCanvas.get_width(), mapCanvas.get_height());
  const double image_x = (x - view.left) / view.zoom;
  const double image_y = (y - view.top) / view.zoom;
  if (image_x < 0 || image_y < 0 || image_x >= map_image->get_width() ||
      image_y >= map_image->get_height())
    return;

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
    current_route = navigation::findRoute(map, *start, *dest, mode);
    if (current_route) {
      routeStatus.set_text(std::format("{:.1f} 米，预计耗时 {:.0f} 秒",
        current_route->distance, current_route->time));
    } else {
      routeStatus.set_text("起点与终点之间没有可达路线");
    }
  }
  showRouteDetails();
  mapCanvas.queue_draw();
}

void MainWindow::showRouteDetails() {
  if (!current_route ||
      (current_route->steps.empty() && current_route->start_entrance.empty() &&
        current_route->destination_entrance.empty())) {
    routeDetailsScroll.set_visible(false);
    return;
  }

  const auto &route = *current_route;
  std::string text = "路线明细\n\n";
  text += route.start_entrance.empty() ? "起点" : route.start_entrance;
  for (const auto &step : route.steps)
    text += std::format("\n→ {} - {:.1f} 米", step.name, step.distance);
  if (!route.steps.empty() || route.start_entrance != route.destination_entrance) {
    text += "\n→ ";
    text += route.destination_entrance.empty() ? "终点" : route.destination_entrance;
  }
  routeDetails.set_text(text);
  routeDetailsScroll.get_vadjustment()->set_value(0);
  routeDetailsScroll.set_visible(true);
}

} // namespace window
