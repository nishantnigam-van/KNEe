#ifndef THEME_MANAGER_H
#define THEME_MANAGER_H

// TODO: more control over specific "theme-ing"

#include "ftxui/screen/color.hpp"
#include "toml++/toml.hpp"
#include <expected>

struct NodeTheme {
    ftxui::Color directory{ ftxui::Color::Red };
    ftxui::Color file{ ftxui::Color::Red };
    ftxui::Color hidden{ ftxui::Color::Red };
    ftxui::Color link{ ftxui::Color::Red };
    ftxui::Color focus{ ftxui::Color::Red };
};

struct IconTheme {
    std::string directory{ "[=]" };
    std::string file{ "[-]" };

    size_t size{ directory.size() };
};

struct Theme {
    NodeTheme node;
    IconTheme icons;

    static auto Default() -> Theme;
};

// not a constructor for Theme to remain aggregate-initializable
auto get_theme(const toml::table &cfg) -> std::expected<Theme, std::string>;

#endif
