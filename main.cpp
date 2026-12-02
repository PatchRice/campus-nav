#include <gtkmm.h>
#include <gtkmm/application.h>
#include <gtkmm/box.h>
#include <gtkmm/entry.h>
#include <gtkmm/enums.h>
#include <string>

#include "src/window.hpp"

int main(int argc, char **argv) {
  if (argc > 1 and std::string(argv[1]) == "--edit") {
    std::string filename = "maps/map.yaml";
    auto app = Gtk::Application::create("com.campus-nav.editor");

    char *editor_argv[] = {argv[0], nullptr};

    return app->make_window_and_run<window::Editor>(1, editor_argv);
  }

  auto app = Gtk::Application::create("com.campus-nav.app");

  return app->make_window_and_run<window::MainWindow>(argc, argv);
}