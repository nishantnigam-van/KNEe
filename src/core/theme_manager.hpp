#ifndef THEME_MANAGER_H
#define THEME_MANAGER_H

// TODO: more control over specific "theme-ing"

#include "ftxui/screen/color.hpp"
#include "toml++/toml.hpp"
#include <expected>

struct NodeTheme {
    ftxui::Color directory;
    ftxui::Color file;
    ftxui::Color hidden;
    ftxui::Color link;
};

struct Theme {
    NodeTheme node;

    static Theme Default();
};

// not a constructor for Theme to remain aggregate-initializable
std::expected<Theme, std::string> make_theme(const toml::table &cfg);

#endif
