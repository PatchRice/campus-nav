#pragma once

#include "data.hpp"
#include <gtkmm.h>
#include <gtkmm/applicationwindow.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/enums.h>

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

class Editor : public Gtk::ApplicationWindow {
  Gtk::Box root{Gtk::Orientation::VERTICAL};
  Gtk::Box toolBar{Gtk::Orientation::HORIZONTAL};
  Gtk::Button saveButton{"保存"};
  Gtk::DrawingArea canvas;
  Gtk::Box statusBar{Gtk::Orientation::HORIZONTAL};

public:
  Editor() {
    root.append(toolBar);
    toolBar.append(saveButton);
    root.append(canvas);
    root.append(statusBar);

    set_child(root);
  }
};
} // namespace window