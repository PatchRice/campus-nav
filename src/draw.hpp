#pragma once

#include "data.hpp"
#include <cairomm/context.h>
#include <cairomm/refptr.h>
#include <gdkmm/pixbuf.h>
#include <glibmm/refptr.h>
#include <span>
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

Glib::RefPtr<Gdk::Pixbuf> loadLayerImage(const data::Layer &layer);

void drawMap(const Cairo::RefPtr<Cairo::Context> &cr,
  const Glib::RefPtr<Gdk::Pixbuf> &image, const data::Map &map,
  const std::vector<CanvasNode> &nodes, const MapView &view,
  std::size_t layer = 0, bool show_moon = false);

void drawRoute(const Cairo::RefPtr<Cairo::Context> &cr,
  std::span<const model::POS> path, const MapView &view);
void drawMoonRoute(const Cairo::RefPtr<Cairo::Context> &cr,
  std::span<const model::POS> path, const MapView &view, const model::POS &moon,
  double progress);

} // namespace drawing
