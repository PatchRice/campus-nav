#pragma once

#include "data.hpp"
#include <cairomm/context.h>
#include <cairomm/refptr.h>
#include <gdkmm/pixbuf.h>
#include <glibmm/refptr.h>
#include <string>
#include <vector>

namespace drawing {

struct CanvasNode {
  double x;
  double y;
  std::string label;
};

struct MapView {
  double zoom;
  double left;
  double top;
};

MapView fitMap(const Gdk::Pixbuf &image, int width, int height);

void drawMap(const Cairo::RefPtr<Cairo::Context> &cr,
  const Glib::RefPtr<Gdk::Pixbuf> &image, const data::Map &map,
  const std::vector<CanvasNode> &nodes, const MapView &view);

void drawRoute(const Cairo::RefPtr<Cairo::Context> &cr, const data::Map &map,
  const std::vector<model::NodeId> &path, const MapView &view);

} // namespace drawing
