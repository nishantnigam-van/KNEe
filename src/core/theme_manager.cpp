#include "core/theme_manager.hpp"

#include <ftxui/screen/color.hpp>
#include <print>
#include <string>
#include <unordered_map>

namespace ui = ftxui;

// https://github.com/tinted-theming
// using base24 colors

// no base24 abstraction because not all base values need to represent a similar color so each is selected
// separately here but generally:
//
// Theme := {
//    node := {
//        directory = base0D
//        file      = base0E
//        hidden    = base06
//        link      = base09
//        focus     = base10
//    }
// }

namespace {

constexpr ui::Color _get_color(const std::string &hex) {
    const auto r = static_cast<uint8_t>(std::stoul(hex.substr(1, 2), nullptr, 16));
    const auto g = static_cast<uint8_t>(std::stoul(hex.substr(3, 2), nullptr, 16));
    const auto b = static_cast<uint8_t>(std::stoul(hex.substr(5, 2), nullptr, 16));
    return ui::Color::RGBA(r, g, b, 255);
}

// TODO: more default themese, and maybe a function initializing rather than this

// default themes
const std::unordered_map<std::string_view, Theme> themes = {
    { "tokyonight-dark", { .node = {
                                    .directory = _get_color("#2ac3de"),
                                    .file = _get_color("#bb9af7"),
                                    .hidden = _get_color("#cbccd1"),
                                    .link = _get_color("#a9b1d6"),
                                    },
                        },
    },
    { "tokyonight-light", { .node = {
                                    .directory = _get_color("#34548a"),
                                    .file = _get_color("#5a4a78"),
                                    .hidden = _get_color("#1a1b26"),
                                    .link = _get_color("#965027"),
                                    },
                        },
    },
    { "tokyonight-moon", { .node = {
                                    .directory = _get_color("#82aaff"),
                                    .file = _get_color("#fca7ea"),
                                    .hidden = _get_color("#b4c2f0"),
                                    .link = _get_color("#ffc777"),
                                    },
                        },
    },
    { "brogrammer", { .node = {
                                    .directory = _get_color("#2a84d2"),
                                    .file = _get_color("#4e59b7"),
                                    .hidden = _get_color("#e3e6ed"),
                                    .link = _get_color("#ecb90f"),
                                    },
                        },
    },
};

const Theme tokyonight_moon{ .node = {} };

} // namespace

Theme Theme::Default() {
    return themes.at("tokyonight-dark");
}

std::expected<Theme, std::string> make_theme(const toml::table &cfg) {
    auto opt_theme = cfg["display"]["theme"].value<std::string_view>();
    if (!opt_theme.has_value()) {
        return std::unexpected("\"theme\" value not found in configuration");
    }

    auto theme = opt_theme.value();
    if (themes.contains(theme)) {
        return themes.at(theme);
    } else {
        return std::unexpected("\"theme\" does not match any known themes");
    }
}
