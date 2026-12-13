#include "renderer.hpp"

#include "ftxui/ftxui.hpp"
#include <algorithm>
#include <climits>
#include <format>
#include <ftxui/component/app.hpp>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_options.hpp>
#include <memory>

#include "event.hpp"

namespace ui = ftxui;

namespace {

enum class Mode : std::uint8_t {
    NORMAL,
    SEARCH,
    CREATE,
    RENAME,
};

} // namespace

struct Renderer::Impl {
  public:
    const Model &m_model;
    EventQueue m_event_queue;

    Mode m_mode{ Mode::NORMAL };

    int m_selected{ 0 };

    // Every vimline input component shares this buffer. This only works because
    // only one mode can be active any time (invaraint)
    std::string m_vimline_buf{};
    int m_cursor_position{ INT_MAX };

  private:
    inline static const auto dir_fg{ ui::Color::LightSkyBlue1 };
    inline static const auto file_fg{ ui::Color::RGBA(0, 0, 0, 0) };
    inline static const auto focus_bg{ ui::Color(05, 05, 05, 255) };

    ui::App m_screen{ ui::App::TerminalOutput() };

    // this is only a container, the CatchEvent layer belongs to the parent
    // component set in _init_component()
    ui::Component m_menu{ ui::Container::Vertical({}, &m_selected) };

    // this is only a container, the CatchEvent layer belongs to the parent
    // component set in _init_component()
    ui::Component m_vimline{ ui::Container::Horizontal({}, nullptr) };

    /* storing different input modes rather than recomputing */
    const ui::Component m_input_search{ _make_input([this]() -> void {
        // NOTE: Maybe fuzzy-find? and in backend?

        const auto &model = this->m_model;
        const auto files = model.files | std::views::transform([](const FileNode &f) { return f.path.filename(); });
        if (auto found = std::find(files.begin(), files.end(), m_vimline_buf); found != files.end()) {
            m_selected = found - files.begin();
            m_vimline_buf = std::format("Found {}", (*found).string());
        } else {
            m_vimline_buf = "Could not find the requested node";
        }
        _set_mode(Mode::NORMAL);
    }) };

    const ui::Component m_input_create{ _make_input([this]() -> void {
        m_event_queue->emplace(EVENT::Create_File, EVENT::Data_Create_File{ .name = m_vimline_buf });
        m_vimline_buf.clear();
        _set_mode(Mode::NORMAL);
    }) };

    const ui::Component m_input_rename{ _make_input(
        [this]() -> void {
            m_event_queue->emplace(EVENT::Rename,
                                   EVENT::Data_Rename{ .path = m_model.files[m_selected].path, .name = m_vimline_buf });
            _set_mode(Mode::NORMAL);
        },
        &m_cursor_position) };

    // The final component is not stored and instead passed directly to ui::Loop,
    // the Renderer only holds handles to components it would manage
    ui::Loop m_loop{ &m_screen, _init_component() };

  public:
    Impl(const Model &model, EventQueue event_queue) : m_model(model), m_event_queue(event_queue) {
    }

    auto update_menu() -> void {
        m_menu->DetachAllChildren();

        const auto &files = m_model.files;
        if (files.size() == 0) {
            // NOTE: Adding a focusable child to m_menu so that event handling doesn't bug out
            // when there are no children
            m_menu->Add(ui::Renderer([](bool focused) { return ui::text("Nothing in here twin"); }));
        } else {
            for (const auto &f : files) {
                m_menu->Add(_get_entry(f));
            }
        }
        m_selected = m_model.to_select;

        m_screen.RequestAnimationFrame();
    }

    auto run_once_block() -> void {
        m_loop.RunOnceBlocking();
    }

  private:
    static auto _get_entry(const FileNode &f) -> ui::Component {
        struct Attr {
            ui::Color color;
            char icon;
            char suffix;
        };
        static const auto attributes = std::array{
            Attr{ file_fg, '=', '\0' },
            Attr{ dir_fg, '>', '/' },
        };

        const auto [color, icon, suffix] = attributes[f.is_directory];
        const auto prefix = [icon](const bool focused) -> std::string_view {
            // NOTE: works only for single-thread and not sure if good design but ehh
            static char ret[] = "00";

            ret[0] = icon;

            if (focused) {
                ret[1] = '>';
            } else {
                ret[1] = '\0';
            }
            return ret;
        };

        return ui::MenuEntry(
            f.path.filename().string(),
            ui::MenuEntryOption{ .transform = [prefix, color, suffix](ui::EntryState state) -> ui::Element {
                state.label = std::format("{}  {}{}", prefix(state.focused), state.label, suffix);
                ui::Element e = ui::text(state.label);

                e |= ui::color(color);

                if (state.focused) {
                    e |= ui::bgcolor(focus_bg);
                    e |= ui::bold;
                }

                return e;
            } });
    }

    auto _make_input(std::function<void()> on_enter, ui::Ref<int> cursor_position = INT_MAX) -> ui::Component {
        return ui::Input(&m_vimline_buf, "  yo bro",
                         ui::InputOption{
                             .transform = [](ui::InputState s) { return s.element; }, // no transform
                             .multiline = false,
                             .on_enter = on_enter,
                             .cursor_position = cursor_position,
                         });
    }
    auto _make_input(ui::InputOption option) -> ui::Component {
        return ui::Input(&m_vimline_buf, "", option);
    }

    auto _set_vimline(ui::Component input, std::string_view input_type) -> void {
        m_vimline->Add(ui::Renderer(input, [input, input_type]() {
            return ui::hbox({
                       input->Render() | ui::flex,
                       ui::separator(),
                       ui::text(input_type),
                   }) |
                   ui::xflex;
        }));

        input->TakeFocus();
    }

    auto _set_mode(Mode m) -> void {
        m_mode = m;
        m_vimline->DetachAllChildren();
        switch (m_mode) {
            case Mode::NORMAL: {
                m_vimline->Add(ui::Renderer([this]() {
                    return ui::hbox({
                               ui::text(this->m_vimline_buf) | ui::flex,
                               ui::filler(),
                               ui::separator(),
                               ui::text("NORMAL"),
                           }) |
                           ui::xflex;
                }));
                m_menu->TakeFocus();
                break;
            }

            case Mode::SEARCH: {
                m_vimline_buf.clear();
                _set_vimline(m_input_search, "SEARCH");
                break;
            }

            case Mode::CREATE: {
                m_vimline_buf.clear();
                _set_vimline(m_input_create, "CREATE");
                break;
            }

            case Mode::RENAME: {
                m_vimline_buf.clear();
                m_vimline_buf = m_model.files[m_selected].path.filename().string();
                m_cursor_position = INT_MAX;
                _set_vimline(m_input_rename, "RENAME");
                break;
            }
        }
    };

    auto _init_component() -> ui::Component {
        this->update_menu();
        _set_mode(Mode::NORMAL);

        // TODO: when there are too many entries, it just lags the hell out so the plan is to add some form of
        // virtualization thingy to only give ftxui the visible+extra entries so it doesn't lag the f out
        auto menu = ui::Renderer(m_menu, [this]() {
            return ui::vbox({
                window(ui::text(m_model.parent_path.string()) | ui::bold,
                       m_menu->Render() | ui::vscroll_indicator | ui::frame | ui::size(ui::HEIGHT, ui::LESS_THAN, 20)),
            });
        });
        auto final_menu = ui::CatchEvent(menu, [this](ftxui::Event ev) {
            switch (m_mode) {
                case Mode::NORMAL:
                    if (ev == ftxui::Event::q || ev == ftxui::Event::Q) {
                        m_event_queue->push({ EVENT::QUIT, {} });
                        m_screen.Exit();
                        return true;
                    } else if (ev == ui::Event::J) {
                        const auto &files = m_model.files;
                        const auto &to_open = files[m_selected].path;
                        m_event_queue->emplace(EVENT::Open, EVENT::Data_OpenFolder{ .path = to_open });
                        return true;
                    } else if (ev == ui::Event::K) {
                        m_event_queue->emplace(EVENT::Open_Parent_Folder, nullptr);
                        return true;
                    } else if (ev == ui::Event::x || ev == ui::Event::X) {
                        /*
                        NOTE: Too risky right now for this

                        const auto &files = rdata->model.files;
                        const auto &to_delete = files[rdata->selected].path;
                        m_event_queue->emplace(EVENT::Delete, EVENT::Data_Delete{ .path = to_delete });
                        return true;
                        */
                    } else if (ev == ui::Event::Character('/')) {
                        _set_mode(Mode::SEARCH);
                        return true;
                    } else if (ev == ui::Event::o || ev == ui::Event::O) {
                        _set_mode(Mode::CREATE);
                        return true;
                    } else if (ev == ui::Event::r || ev == ui::Event::R) {
                        _set_mode(Mode::RENAME);
                        return true;
                    }
                default:
                    return false;
            }

            return false;
        });

        auto vimline = ui::Renderer(m_vimline, [this]() {
            return ui::vbox({
                m_vimline->Render() | ui::border,
            });
        });
        auto final_vimline = ui::CatchEvent(vimline, [this](ui::Event ev) {
            if (ev == ui::Event::Escape) {
                _set_mode(Mode::NORMAL);
                return true;
            }
            switch (m_mode) {
                // TODO: stuff
                default: {
                }
            }

            return false;
        });

        return ui::Container::Vertical({ final_menu, final_vimline });
    }

    // TODO: A component to confirm the actions taken till now
};

Renderer::Renderer(const Model &m, EventQueue event_queue) : pImpl(std::make_unique<Renderer::Impl>(m, event_queue)) {
}

Renderer::~Renderer() = default;

auto Renderer::render() -> void {
    auto &impl = this->pImpl;
    const auto &model = impl->m_model;
    if (model.updated) {
        impl->update_menu();
    }
    impl->run_once_block();
}
