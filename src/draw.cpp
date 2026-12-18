#include "draw.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <gdkmm/general.h>
#include <numbers>
#include <pangomm/layout.h>
#include <utility>

namespace drawing {

Glib::RefPtr<Gdk::Pixbuf> loadLayerImage(const data::Layer &layer) {
  auto base = Gdk::Pixbuf::create_from_file(layer.image);
  if (layer.annotation_image.empty())
    return base;

  auto ink = Gdk::Pixbuf::create_from_file(layer.annotation_image)->add_alpha(false, 0, 0, 0);
  const int width = ink->get_width();
  const int height = ink->get_height();
  auto *pixels = ink->get_pixels();
  for (int y = 0; y < height; ++y) {
    auto *pixel = pixels + y * ink->get_rowstride();
    for (int x = 0; x < width; ++x, pixel += 4) {
      const int r = pixel[0], g = pixel[1], b = pixel[2];
      const bool blue = b >= 120 && b - r >= 25 && b - g >= 14;
      const bool hidden = std::ranges::any_of(layer.annotation_hidden, [x, y](const auto &rect) {
        return x >= rect[0] && x < rect[2] && y >= rect[1] && y < rect[3];
      });
      // Extract the dark ink from the white paper, leaving the base and graph as
      // separate inputs. The brightest channel also suppresses blue edge pixels.
      pixel[3] = blue || hidden ? 0 : 255 - std::max({r, g, b});
      pixel[0] = pixel[1] = pixel[2] = 0;
    }
  }
  const int base_width = base->get_width();
  const int base_height = base->get_height();
  ink->composite(base, 0, 0, base_width, base_height, 0, 0,
    static_cast<double>(base_width) / width, static_cast<double>(base_height) / height,
    Gdk::InterpType::BILINEAR, 255);
  return base;
}

MapView fitMap(const Gdk::Pixbuf &image, int width, int height) {
  const double image_width = image.get_width();
  const double image_height = image.get_height();
  const double zoom = std::min(width / image_width, height / image_height);

  return {zoom, (width - image_width * zoom) / 2,
    (height - image_height * zoom) / 2};
}

void drawMap(const Cairo::RefPtr<Cairo::Context> &cr,
  const Glib::RefPtr<Gdk::Pixbuf> &image, const data::Map &map,
  const std::vector<CanvasNode> &nodes, const MapView &view, std::size_t layer,
  bool show_moon) {
  cr->save();
  cr->translate(view.left, view.top);
  cr->scale(view.zoom, view.zoom);

  Gdk::Cairo::set_source_pixbuf(cr, image, 0, 0);
  cr->paint();
  cr->restore();

  if (layer == 0) {
    for (const auto &area : map.walkable_areas) {
      const auto &[left, top, right, bottom] = area.bounds;
      cr->rectangle(view.left + left * view.zoom, view.top + top * view.zoom,
        (right - left) * view.zoom, (bottom - top) * view.zoom);
      cr->set_source_rgba(0.99, 0.69, 0.15, 0.16);
      cr->fill_preserve();
      cr->set_source_rgba(0.82, 0.42, 0.08, 0.8);
      cr->set_line_width(2);
      cr->stroke();
      auto label = Pango::Layout::create(cr);
      label->set_text(area.name);
      cr->move_to(view.left + left * view.zoom + 6,
        view.top + top * view.zoom + 6);
      cr->set_source_rgb(0.42, 0.22, 0.04);
      label->show_in_cairo_context(cr);
    }
  }

  const bool indoor = layer != 0;
  const double dot_radius = indoor ? std::clamp(3.7 * view.zoom, 1.7, 3.0) : 4.0;
  if (indoor) {
    // Lay the outline under the edges so short connections remain visible.
    cr->set_source_rgb(1, 1, 1);
    for (const auto &node : nodes) {
      cr->arc(view.left + node.x * view.zoom, view.top + node.y * view.zoom,
        dot_radius + 0.8, 0, 2 * std::numbers::pi);
      cr->fill();
    }
  }

  cr->set_source_rgb(0.1, 0.4, 0.8);
  cr->set_line_width(3);
  for (std::size_t from = 0; from < map.nodes.size(); ++from) {
    const auto &node = map.nodes[from];
    if (node.layer != layer)
      continue;
    const auto &[x1, y1] = node.pos;

    for (const auto &edge : node.edges) {
      if (std::ranges::any_of(map.walkable_areas, [&edge](const auto &area) {
            return edge.road_id == area.road_id;
          }))
        continue;
      if (map.easter_node && (from == *map.easter_node || edge.dest_id == *map.easter_node))
        continue;
      if (from >= edge.dest_id || map.nodes[edge.dest_id].layer != layer)
        continue;

      const auto &[x2, y2] = map.nodes[edge.dest_id].pos;
      cr->move_to(view.left + x1 * view.zoom, view.top + y1 * view.zoom);
      cr->line_to(view.left + x2 * view.zoom, view.top + y2 * view.zoom);
    }
  }
  cr->stroke();

  if (show_moon && layer == 0 && map.easter_node) {
    const auto [mx, my] = map.nodes[*map.easter_node].pos;
    const double moon_x = view.left + mx * view.zoom;
    const double moon_y = view.top + my * view.zoom;
    cr->save();
    cr->arc(moon_x, moon_y, 13, 0, 2 * std::numbers::pi);
    cr->set_source_rgb(1.0, 0.92, 0.68);
    cr->fill_preserve();
    cr->set_source_rgb(0.46, 0.33, 0.14);
    cr->set_line_width(2);
    cr->stroke();
    auto label = Pango::Layout::create(cr);
    label->set_text("月球 · MOON");
    cr->move_to(moon_x + 19, moon_y - 9);
    cr->set_source_rgb(0.18, 0.26, 0.43);
    label->show_in_cairo_context(cr);
    cr->begin_new_path();
    cr->restore();
  }

  Glib::RefPtr<Pango::Layout> layout;
  for (const auto &node : nodes) {
    const double x = view.left + node.x * view.zoom;
    const double y = view.top + node.y * view.zoom;

    cr->arc(x, y, dot_radius, 0, 2 * std::numbers::pi);
    cr->set_source_rgb(0.1, 0.4, 0.8);
    if (indoor) {
      cr->fill();
    } else {
      cr->fill_preserve();
      cr->set_source_rgb(1, 1, 1);
      cr->set_line_width(2);
      cr->stroke();
    }

    if (node.label.empty())
      continue;
    if (!layout) {
      layout = Pango::Layout::create(cr);
      auto font = Pango::FontDescription("Sans");
      font.set_absolute_size(13 * Pango::SCALE);
      layout->set_font_description(font);
    }
    layout->set_text(node.label);
    cr->move_to(x + 8, y - 8);
    layout->add_to_cairo_context(cr);
    cr->set_source_rgb(1, 1, 1);
    cr->set_line_width(3);
    cr->stroke_preserve();
    cr->set_source_rgb(0.08, 0.12, 0.18);
    cr->fill();
  }
  if (layer == 0 && map.sunset_node) {
    const auto [x, y] = map.nodes[*map.sunset_node].pos;
    const double sx = view.left + x * view.zoom;
    const double sy = view.top + y * view.zoom;
    cr->arc(sx, sy, 9, 0, 2 * std::numbers::pi);
    cr->set_source_rgb(1.0, 0.67, 0.09);
    cr->fill_preserve();
    cr->set_source_rgb(0.55, 0.24, 0.02);
    cr->set_line_width(2);
    cr->stroke();
    auto label = Pango::Layout::create(cr);
    label->set_text("夕阳观景点");
    cr->move_to(sx + 13, sy - 8);
    cr->set_source_rgb(0.32, 0.17, 0.04);
    label->show_in_cairo_context(cr);
  }
}

void drawRoute(const Cairo::RefPtr<Cairo::Context> &cr,
  std::span<const model::POS> path, const MapView &view) {
  if (path.empty())
    return;

  const auto canvasPoint = [&view](const model::POS &point) {
    const auto &[x, y] = point;
    return std::pair{view.left + x * view.zoom, view.top + y * view.zoom};
  };

  cr->save();
  cr->set_line_cap(Cairo::Context::LineCap::ROUND);
  cr->set_line_join(Cairo::Context::LineJoin::ROUND);
  const auto [start_x, start_y] = canvasPoint(path.front());
  cr->move_to(start_x, start_y);
  for (std::size_t i = 1; i < path.size(); ++i) {
    const auto [x, y] = canvasPoint(path[i]);
    cr->line_to(x, y);
  }
  cr->set_source_rgb(1, 1, 1);
  cr->set_line_width(8);
  cr->stroke_preserve();
  cr->set_source_rgb(0.88, 0.25, 0.06);
  cr->set_line_width(5);
  cr->stroke();

  const auto drawEndpoint = [&cr, &canvasPoint](const model::POS &point) {
    const auto [x, y] = canvasPoint(point);
    cr->arc(x, y, 6, 0, 2 * std::numbers::pi);
    cr->set_source_rgb(0.88, 0.25, 0.06);
    cr->fill_preserve();
    cr->set_source_rgb(1, 1, 1);
    cr->set_line_width(2);
    cr->stroke();
  };
  drawEndpoint(path.front());
  if (path.back() != path.front())
    drawEndpoint(path.back());
  cr->restore();
}

void drawMoonRoute(const Cairo::RefPtr<Cairo::Context> &cr,
  std::span<const model::POS> path, const MapView &view, const model::POS &moon,
  double progress) {
  if (path.empty())
    return;
  const bool from_moon = path.front() == moon;
  const bool to_moon = path.back() == moon;
  if (!from_moon && !to_moon) {
    drawRoute(cr, path, view);
    return;
  }
  if (path.size() < 2)
    return;

  const auto campus = from_moon ? path.subspan(1) : path.first(path.size() - 1);
  drawRoute(cr, campus, view);
  if (progress <= 0)
    return;
  const auto &[x1, y1] = from_moon ? moon : campus.back();
  const auto &[x2, y2] = from_moon ? campus.front() : moon;
  cr->save();
  cr->set_line_cap(Cairo::Context::LineCap::ROUND);
  cr->set_dash(std::vector<double>{7, 7}, 0);
  cr->move_to(view.left + x1 * view.zoom, view.top + y1 * view.zoom);
  cr->line_to(view.left + std::lerp(x1, x2, progress) * view.zoom,
    view.top + std::lerp(y1, y2, progress) * view.zoom);
  cr->set_source_rgb(0.42, 0.29, 0.10);
  cr->set_line_width(5);
  cr->stroke_preserve();
  cr->set_source_rgb(1.0, 0.83, 0.38);
  cr->set_line_width(3);
  cr->stroke();
  cr->restore();
}

} // namespace drawing
