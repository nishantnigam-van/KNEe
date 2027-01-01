#include "theme_manager.hpp"

#include <cassert>
#include <string_view>
#include <unordered_map>

using namespace std::string_view_literals;

namespace ui = ftxui;

// https://github.com/tinted-theming/schemes
// using base24 colors

// no base24 abstraction because not all base values need to represent a similar color so each is selected
// separately here but generally:
//
// Theme := {
//    node := {
//        directory = base0D
//        file      = base0E
//        hidden    = base05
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

// TODO: more default themese

auto _init_nodes() -> std::unordered_map<std::string_view, NodeTheme> {
    std::unordered_map<std::string_view, NodeTheme> themes;
    themes.reserve(20);

    auto &tokyonight_dark = themes["tokyonight-dark"];
    tokyonight_dark.directory = _get_color("#2ac3de");
    tokyonight_dark.file = _get_color("#bb9af7");
    tokyonight_dark.hidden = _get_color("#a9b1d6");
    tokyonight_dark.link = _get_color("#ff9e64");
    tokyonight_dark.focus = _get_color("#16161e");
    // actual color for link (base09) is #a9b1d6 which doesn't make sense and the
    // official repo looks dead so using from a 1-year old pull request :)
    // https://github.com/folke/tokyonight.nvim/pull/716/files

    auto &tokyonight_light = themes["tokyonight-light"];
    tokyonight_light.directory = _get_color("#34548a");
    tokyonight_light.file = _get_color("#5a4a78");
    tokyonight_light.hidden = _get_color("#343b59");
    tokyonight_light.link = _get_color("#965027");
    tokyonight_light.focus = _get_color("#e9e9ed");

    auto &tokyonight_moon = themes["tokyonight-moon"];
    tokyonight_moon.directory = _get_color("#82aaff");
    tokyonight_moon.file = _get_color("#fca7ea");
    tokyonight_moon.hidden = _get_color("#c8d3f5");
    tokyonight_moon.link = _get_color("#ffc777");
    tokyonight_moon.focus = _get_color("#1e2030");

    auto &brogrammer = themes["brogrammer"];
    brogrammer.directory = _get_color("#2a84d2");
    brogrammer.file = _get_color("#4e59b7");
    brogrammer.hidden = _get_color("#c1c8d7");
    brogrammer.link = _get_color("#ecb90f");
    brogrammer.focus = _get_color("#0a0a0a");

    return themes;
}

auto _init_icons() -> IconTheme {
    auto icons = IconTheme{
        .directory = "\uf115",
        .file = "\uf44f",
    };

    assert(icons.directory.size() == icons.file.size());

    icons.size = icons.directory.size();

    return icons;
}

} // namespace

struct ThemeManager::Impl {
  private:
    inline static const auto m_nodes{ _init_nodes() };
    inline static const auto m_icons{ _init_icons() };

    inline static const Theme m_default_theme{
        .node = m_nodes.at("tokyonight-dark"),
        .icons = IconTheme{}, // can't guess if nerd-fonts work so using ascii defaults
    };

    std::shared_ptr<ResponseQueue> m_resp_queue;

  public:
    Impl(std::shared_ptr<ResponseQueue> resp_queue) : m_resp_queue(resp_queue) {
    }

    auto get_theme(const toml::table &cfg) -> Theme {
        std::string_view theme;
        if (auto _theme = cfg["display"]["theme"]; _theme.is_string()) {
            theme = _theme.value_or("tokyonight-dark"sv);
        } else {
            _error(std::format("display.theme must be a string, found \"{}\"", theme));
            return m_default_theme;
        }

        if (not m_nodes.contains(theme)) {
            _error(std::format("{} does not match any builtin themes", theme));
            return m_default_theme;
        }

        bool nerdfont;
        if (auto _nerdfont = cfg["display"]["nerd-font"]; _nerdfont.is_boolean()) {
            nerdfont = _nerdfont.value_or(false);
        } else {
            _error("display.nerd-font must be a boolean");
            return m_default_theme;
        }

        auto node = m_nodes.at(theme);
        auto icons = nerdfont ? m_icons : IconTheme{};

        return Theme{
            .node = node,
            .icons = icons,
        };
    }

  private:
    void _error(std::string msg) {
        m_resp_queue->emplace_back(Response::Err, Error{ .msg = msg, .level = Error::Err });
    }
};

ThemeManager::ThemeManager(std::shared_ptr<ResponseQueue> resp_queue)
    : pImpl(std::make_unique<ThemeManager::Impl>(resp_queue)) {
}

ThemeManager::~ThemeManager() {
}

auto ThemeManager::get(const toml::table &cfg) -> Theme {
    return pImpl->get_theme(cfg);
}
