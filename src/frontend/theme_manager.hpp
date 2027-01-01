#ifndef THEME_MANAGER_H
#define THEME_MANAGER_H

// TODO: more control over specific "theme-ing"

#include "ftxui/screen/color.hpp"
#include "toml++/toml.hpp"
#include <memory>

#include "core/response.hpp"

struct NodeTheme {
    ftxui::Color directory{ ftxui::Color::Red };
    ftxui::Color file{ ftxui::Color::Red };
    ftxui::Color hidden{ ftxui::Color::Red };
    ftxui::Color link{ ftxui::Color::Red };
    ftxui::Color focus{ ftxui::Color::Red };
};

struct IconTheme {
    std::string directory{ "{=}" };
    std::string file{ "{ }" };

    size_t size{ directory.size() };
};

struct Theme {
    NodeTheme node;
    IconTheme icons;
};

class ThemeManager {
  public:
    // using pImpl for compilation sake not necessarily for hiding implementation
    ThemeManager(std::shared_ptr<ResponseQueue> resp_queue);
    ~ThemeManager();

    ThemeManager(const ThemeManager &) = delete;
    ThemeManager operator=(const ThemeManager &) = delete;

    ThemeManager(ThemeManager &&) = delete;
    ThemeManager operator=(ThemeManager &&) = delete;

    auto get(const toml::table &cfg) -> Theme;

  private:
    struct Impl;
    const std::unique_ptr<Impl> pImpl;
};

#endif
