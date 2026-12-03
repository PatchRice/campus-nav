#include "draw.hpp"
#include <algorithm>
#include <cstddef>
#include <gdkmm/general.h>
#include <numbers>
#include <utility>

namespace drawing {

MapView fitMap(const Gdk::Pixbuf &image, int width, int height) {
  const double image_width = image.get_width();
  const double image_height = image.get_height();
  const double zoom = std::min(width / image_width, height / image_height);

  return {zoom, (width - image_width * zoom) / 2,
    (height - image_height * zoom) / 2};
}

void drawMap(const Cairo::RefPtr<Cairo::Context> &cr,
  const Glib::RefPtr<Gdk::Pixbuf> &image, const data::Map &map,
  const std::vector<CanvasNode> &nodes, const MapView &view) {
  cr->save();
  cr->translate(view.left, view.top);
  cr->scale(view.zoom, view.zoom);

  Gdk::Cairo::set_source_pixbuf(cr, image, 0, 0);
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

  for (const auto &node : nodes) {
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
}

void drawRoute(const Cairo::RefPtr<Cairo::Context> &cr, const data::Map &map,
  const std::vector<model::NodeId> &path, const MapView &view) {
  if (path.empty())
    return;

  const auto canvasPoint = [&map, &view](model::NodeId id) {
    const auto &[x, y] = map.nodes[id].pos;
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

  const auto drawEndpoint = [&cr, &canvasPoint](model::NodeId id) {
    const auto [x, y] = canvasPoint(id);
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

} // namespace drawing
