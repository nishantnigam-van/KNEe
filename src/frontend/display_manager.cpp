#include "display_manager.hpp"

#include "ftxui/ftxui.hpp"
#include <format>
#include <memory>

#include "theme_manager.hpp"
#include "virtual_menu.hpp"

namespace ui = ftxui;

namespace {

enum class Mode : uint8_t {
    NORMAL,
    SEARCH,
    CREATE,
    RENAME,
};

struct EntryData {
    std::string marker;
    std::string pfx;
    std::string entry;
    ui::Decorator pfx_decorator;
    ui::Decorator entry_decorator;
    bool remain_focus;

    // EntryData exists to give fine grained control over the visual of menu entries, allows updating
    // an entry without building a new menu just for maintaining focus or changing a marker
    //
    // this ofcourse is a tradeoff for performance since each frame we might be building the same thing
    // over and over again but it is worth it
};

} // namespace

struct DisplayManager::Impl {
  public:
    const Model &m_model;
    std::shared_ptr<RequestQueue> m_req_queue;
    std::shared_ptr<ResponseQueue> m_resp_queue;

  private:
    Mode m_mode{ Mode::NORMAL };

    ThemeManager theme_manager{ m_resp_queue };
    Theme m_theme{ theme_manager.get(m_model.cfg) };

    void _reload() {
        m_theme = theme_manager.get(m_model.cfg);
        update_frame();
    }

    // current MenuEntry selection
    size_t m_selected{ 0 };

    // holds persistent state, so anything can be changed any time
    std::vector<EntryData> m_entry_data;

    // this is only the layout container, the CatchEvent layer belongs to the parent
    // component set in _init_component()
    ui::Component m_menu{ ui::VirtualMenu(&m_selected, 25) };
    // ui::Component m_menu{ ui::Container::Vertical({}, &m_selected) };

    // Every vimline input component shares this buffer. This only works because
    // only one mode can be active any time (invaraint)
    std::string m_vimline_buf{};
    int m_cursor_position{ INT_MAX };

    // to display messages to user on vimline when in normal mode
    ui::Element m_vimline_out{ ui::text("") };

    // this is only the layout container, the CatchEvent layer belongs to the parent
    // component set in _init_component()
    ui::Component m_vimline{ ui::Container::Horizontal({}, nullptr) };

    /* storing different input modes rather than recomputing */
    std::vector<size_t> m_search_finds{};
    const ui::Component m_input_search{
        _make_input([this]() -> void {
            // NOTE: Maybe fuzzy-find? and in backend?
            m_search_finds.clear();

            const auto &nodes = this->m_model.nodes;
            const auto search = std::string_view(m_vimline_buf);
            for (size_t i = 0; i < nodes.size(); i++) {
                const auto &node = nodes[i];
                if (node.name.string().contains(search)) {
                    m_search_finds.push_back(i);
                }
            }

            for (auto &ed : m_entry_data) {
                ed.marker = ' ';
            }
            for (auto i : m_search_finds) {
                m_entry_data[i].marker = '#';
            }

            if (m_search_finds.empty()) {
                m_vimline_out = ui::text("Could not find the requested node");
            } else {
                m_selected = m_search_finds.front();
            }

            _set_mode(Mode::NORMAL);
        }),
    };

    const ui::Component m_input_create{
        _make_input([this]() -> void {
            m_req_queue->emplace_back(Request::Create, Request::DataCreate{
                                                           .name = m_vimline_buf,
                                                       });

            _set_mode(Mode::NORMAL);
        }),
    };

    const ui::Component m_input_rename{
        _make_input(
            [this]() -> void {
                m_req_queue->emplace_back(Request::Rename, Request::DataRename{
                                                               .which = m_selected,
                                                               .name = m_vimline_buf,
                                                           });
                _set_mode(Mode::NORMAL);
            },
            &m_cursor_position),
    };

    /* Modal related */
    ui::Component m_modal_comp{ ui::Container::Vertical({}) };
    bool m_modal_show{ false };

    ui::App m_app{ ui::App::FullscreenAlternateScreen() };

    // The final component is not stored and instead passed directly to ui::Loop,
    // the DisplayManager only holds handles to components it would manage
    ui::Loop m_loop{ &m_app, _init_component() };

    //

  public:
    Impl(const Model &model, std::shared_ptr<RequestQueue> req_queue, std::shared_ptr<ResponseQueue> resp_queue)
        : m_model(model),
          m_req_queue(req_queue),
          m_resp_queue(resp_queue) {
        m_app.ForceHandleCtrlC(false);
    }

    auto handle() -> void {
        while (!m_resp_queue->empty()) {
            auto resp = m_resp_queue->front();
            m_resp_queue->pop_front();

            switch (resp.ev) {
            case Response::RestoreIO: {
                auto data = std::get<Response::DataRestoreIO>(resp.data);

                m_app.WithRestoredIO([this, open = std::move(data.open)]() {
                    if (auto res = open(); !res.has_value()) {
                        set_error(std::move(res.error()));
                    }
                })();

                break;
            }
            case Response::Update: {
                auto data = std::get<Response::DataUpdate>(resp.data);

                update_frame();
                m_selected = data.to_select;

                m_app.RequestAnimationFrame();

                break;
            }
            case Response::Err: {
                auto data = std::get<Error>(resp.data);

                set_error(std::move(data));

                break;
            }
            case Response::Reload: {
                _reload();
            }
            }
        }
    }

    auto update_frame() -> void {
        m_menu->DetachAllChildren();
        const auto &nodes = m_model.nodes;
        if (nodes.size() == 0) {
            // NOTE: Adding a focusable child to m_menu so that event handling
            // doesn't bug out when there are no children
            m_menu->Add(ui::Renderer([](bool _) { return ui::text("Nothing in here twin"); }));
        } else {
            m_entry_data.clear();
            m_entry_data.reserve(nodes.size());
            for (const auto &f : nodes) {
                m_entry_data.push_back(_gen_entry_data(f));
            }

            for (size_t i = 0; i < m_entry_data.size(); i++) {
                m_menu->Add(_get_entry(m_entry_data[i]));
            }
        }

        m_vimline_out = ui::text("");
        m_search_finds.clear();
    }

    auto set_error(Error &&err) -> void {
        switch (err.level) {
        case Error::Warning: {
            m_vimline_out = ui::text(std::format("[Warn]: {}", std::move(err.msg))) | ui::color(ui::Color::Yellow3Bis);

            break;
        }
        case Error::Err: {
            // TODO: will change, hopefully
            m_vimline_out = ui::text(std::format("[Error]: {}", std::move(err.msg))) | ui::color(ui::Color::Red3Bis);

            break;
        }
        }

        m_app.RequestAnimationFrame();
    }

    auto run() -> void {
        m_loop.Run();
    }

    auto run_once() -> void {
        m_loop.RunOnce();
    }

    auto run_once_block() -> void {
        m_loop.RunOnceBlocking();
    }

  private:
    auto _gen_entry_data(const FSNode &f) -> EntryData {
        auto name{ f.name.string() };
        auto color{ m_theme.node.file };
        auto pfx{ std::format("{}", m_theme.icons.file) }; // [marker][space][icon]
        ui::Decorator pfx_decorator{ ui::nothing }, entry_decorator{ ui::nothing };

        if (f.is_directory) {
            pfx.replace(0, m_theme.icons.size, m_theme.icons.directory);
            name += '/';
            color = m_theme.node.directory;
        }

        if (name.starts_with('.')) {
            color = m_theme.node.hidden;
            entry_decorator = entry_decorator | ui::dim;
        }

        pfx_decorator = pfx_decorator | ui::color(color);
        entry_decorator = entry_decorator | ui::color(color);

        return EntryData{
            .marker = " ",
            .pfx = pfx,
            .entry = name,
            .pfx_decorator = pfx_decorator,
            .entry_decorator = entry_decorator,
            .remain_focus = false,
        };
    }

    auto _get_entry(const EntryData &ed) -> ui::Component {
        const auto focus = m_theme.node.focus;

        auto option = ui::MenuEntryOption{
            .transform = [&ed, focus](ui::EntryState state) -> ui::Element {
                auto marker{ std::format("[{}] ", ed.marker) };
                auto pfx{ ed.pfx }, entry{ ed.entry };
                auto pfx_decorator{ ed.pfx_decorator }, entry_decorator{ ed.entry_decorator };

                ui::Decorator decorator = ui::nothing;
                if (state.focused || ed.remain_focus) {
                    decorator = ui::bold | ui::bgcolor(focus);
                    marker.back() = '$';
                }

                return ui::hbox({
                           ui::text(marker),
                           ui::text("  "),
                           ui::text(pfx) | pfx_decorator,
                           ui::text("  "),
                           ui::text(entry) | entry_decorator,
                       }) |
                       decorator;
            },
            .animated_colors = {},
        };
        return ui::MenuEntry(option);
    }

    auto _make_input(std::function<void()> on_enter, ui::Ref<int> cursor_position = INT_MAX) -> ui::Component {
        return ui::Input(&m_vimline_buf, "",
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

    auto _set_vimline(ui::Component input_mode, ui::Component input) -> void {
        m_vimline->Add(ui::Renderer(input, [input, input_mode]() {
            return ui::hbox({
                input_mode->Render(),
                input->Render() | ui::flex,
            });
        }));

        input->TakeFocus();
    }

    auto _set_mode(Mode m) -> void {
        static auto prev_selection = m_selected;

        m_mode = m;
        m_vimline->DetachAllChildren();
        switch (m_mode) {
        case Mode::NORMAL: {
            static const auto mode_normal = ui::Renderer([]() {
                return ui::hbox({
                    ui::text("NORMAL"),
                    ui::separator(),
                });
            });

            m_entry_data[prev_selection].remain_focus = false;

            m_vimline->Add(ui::Renderer([this]() {
                return ui::hbox({
                    mode_normal->Render(),
                    m_vimline_out | ui::flex,
                });
            }));
            m_menu->TakeFocus();

            break;
        }

        case Mode::SEARCH: {
            static const auto mode_search = ui::Renderer([]() {
                return ui::hflow({
                    ui::text("SEARCH"),
                    ui::separator(),
                    ui::text("/"),
                });
            });

            m_vimline_buf.clear();

            m_entry_data[m_selected].remain_focus = true;
            prev_selection = m_selected;

            _set_vimline(mode_search, m_input_search);

            break;
        }

        case Mode::CREATE: {
            static const auto mode_create = ui::Renderer([]() {
                return ui::hbox({
                    ui::text("CREATE"),
                    ui::separator(),
                });
            });

            m_vimline_buf.clear();

            _set_vimline(mode_create, m_input_create);

            break;
        }

        case Mode::RENAME: {
            static const auto mode_rename = ui::Renderer([]() {
                return ui::hbox({
                    ui::text("RENAME"),
                    ui::separator(),
                });
            });

            m_vimline_buf.clear();
            m_vimline_buf = m_model.nodes[m_selected].name.string();
            m_cursor_position = INT_MAX;

            m_entry_data[m_selected].remain_focus = true;
            prev_selection = m_selected;

            _set_vimline(mode_rename, m_input_rename);

            break;
        }
        }
    }

    auto _help_modal() {
        m_modal_comp->DetachAllChildren();

        auto modal_layout = ui::Renderer([](bool _) {
            return ui::vbox({
                       ui::text("?     help"),
                       ui::text("J     move down to selected directory"),
                       ui::text("K     move up to parent directory"),
                       ui::text("d     delete the current selected node"),
                       ui::text("o|O   create a new node"),
                       ui::text("r|R   rename the current selected node"),
                       ui::text("<C-l> reload configuration"),
                       ui::text("Enter open the current selected node"),
                   }) |
                   ui::border;
        });
        auto modal = modal_layout | ui::CatchEvent([this](ui::Event ev) -> bool {
                         if (ev == ui::Event::Escape || ev == ui::Event::q) {
                             m_modal_show = false;
                             return true;
                         }
                         return false;
                     });

        m_modal_comp->Add(modal);
        m_modal_show = true;
    }

    auto _confirm_modal(ui::Component rd, std::function<void(void)> yes, std::function<void(void)> no) -> void {
        m_modal_comp->DetachAllChildren();

        auto modal_layout = ui::Renderer(rd, [rd]() {
            return ui::vbox({
                       ui::text("Are you sure?") | ui::center,
                       ui::text(""),
                       rd->Render() | ui::flex,
                       ui::text(""),
                       ui::hbox({
                           ui::text("[y]es  "),
                           ui::text("  [n]o"),
                       }) | ui::center,
                   }) |
                   ui::border;
        });
        auto modal =
            modal_layout | ui::CatchEvent([this, yes = std::move(yes), no = std::move(no)](ui::Event ev) -> bool {
                if (ev == ui::Event::Escape || ev == ui::Event::n) {
                    no();
                    m_modal_show = false;
                    return true;
                } else if (ev == ui::Event::y) {
                    yes();
                    m_modal_show = false;
                    return true;
                }
                return false;
            });

        m_modal_comp->Add(modal);
        m_modal_show = true;
    }

    auto _delete_modal(const std::filesystem::path &to_delete) -> ui::Component {
        return ui::Renderer([&](bool _) {
            return ui::hbox({
                ui::text("DELETE  ") | ui::color(ui::Color::Red),
                ui::text(std::format("{}", to_delete.filename().string())),
            });
        });
    }

    auto _init_component() -> ui::Component {
        this->update_frame();

        _set_mode(Mode::NORMAL);

        auto menu = ui::CatchEvent(m_menu, [this](ui::Event ev) -> bool {
            struct input_state_t {
                size_t find_i{ 0 };
                uint8_t gg_count{ 0 };
            };
            static input_state_t inp{};

            switch (m_mode) {
            case Mode::NORMAL: {
                if (ev == ui::Event::q || ev == ui::Event::Q) {
                    m_req_queue->emplace_back(Request::Quit, nullptr);
                    m_app.Exit();

                    return true;
                } else if (ev == ui::Event::G) {
                    m_selected = INT_MAX;
                } else if (ev == ui::Event::g) {
                    inp.gg_count++;
                    if (inp.gg_count == 2) {
                        m_selected = 0;
                        inp.gg_count = 0;
                    }

                    return true;
                } else if (ev == ui::Event::J) {
                    auto data = Request::DataOpen{ .which = m_selected };
                    m_req_queue->emplace_back(Request::OpenFolder, std::move(data));

                    return true;
                } else if (ev == ui::Event::K) {
                    m_req_queue->emplace_back(Request::OpenParent, nullptr);

                    return true;
                } else if (ev == ui::Event::Return) {
                    auto data = Request::DataOpen{ .which = m_selected };
                    m_req_queue->emplace_back(Request::Open, std::move(data));

                    return true;
                } else if (ev == ui::Event::d) {
                    const auto &nodes{ m_model.nodes };
                    const auto delete_modal = _delete_modal(nodes[m_selected].name);

                    auto data = Request::DataDelete{ .which = m_selected };
                    auto yes = [this, data]() { m_req_queue->emplace_back(Request::Delete, data); };
                    auto no = [] {};
                    _confirm_modal(delete_modal, std::move(yes), std::move(no));

                    return true;
                } else if (ev == ui::Event::Character('/')) {
                    inp.find_i = 0;
                    _set_mode(Mode::SEARCH);

                    return true;
                } else if (ev == ui::Event::n) {
                    const auto finds = m_search_finds.size();
                    if (inp.find_i < finds) {
                        inp.find_i = (inp.find_i + 1) % finds;
                        m_selected = m_search_finds[inp.find_i];
                    } else { // could happen when changing directories
                        inp.find_i = static_cast<size_t>(m_selected);
                    }

                    return true;
                } else if (ev == ui::Event::N) {
                    const auto finds = m_search_finds.size();
                    if (inp.find_i < finds) {
                        if (inp.find_i == 0) {
                            inp.find_i = finds - 1;
                        } else {
                            inp.find_i = (inp.find_i - 1) % finds;
                        }
                        m_selected = m_search_finds[inp.find_i];
                    } else { // could happen when changing directories
                        inp.find_i = static_cast<size_t>(m_selected);
                    }

                    return true;
                } else if (ev == ui::Event::o || ev == ui::Event::O) {
                    _set_mode(Mode::CREATE);

                    return true;
                } else if (ev == ui::Event::r || ev == ui::Event::R) {
                    _set_mode(Mode::RENAME);

                    return true;
                } else if (ev == ui::Event::Character("?")) {
                    _help_modal();

                    return true;
                } else if (ev == ui::Event::CtrlL) {
                    m_req_queue->emplace_back(Request::ReloadConfig, nullptr);

                    return true;
                }

                return false;
            }

            default:
                return false;
            }
        });
        menu |= ui::Modal(m_modal_comp, &m_modal_show);

        auto vimline = ui::CatchEvent(m_vimline, [this](ui::Event ev) -> bool {
            if (ev == ui::Event::Escape) {
                m_vimline_buf.clear();
                m_vimline_out = ui::text("");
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

        // ui::text(m_model.cwd.string()) | ui::bold
        auto root_layout = ui::Renderer(ui::Container::Vertical({ menu, vimline }), [this, menu, vimline]() {
            const auto heading = ui::text(m_model.cwd.string()) | ui::bold;
            const auto menu_and_vimline = ui::vbox({
                menu->Render(),
                ui::separator(),
                vimline->Render(),
            });

            // NOTE: wrapping around a vbox for "shrink-to-fit" effect
            // remove it to understand
            return ui::vbox({ ui::window(heading, menu_and_vimline) });
        });
        auto root = ui::CatchEvent(root_layout, [this](ui::Event ev) -> bool {
            if (ev == ui::Event::CtrlC) {
                m_req_queue->emplace_back(Request::Quit, nullptr);
                m_app.Exit();
                return true;
            }
            return false;
        });

        return root;
    }
};

DisplayManager::DisplayManager(const Model &m,
                               std::shared_ptr<RequestQueue> req_queue,
                               std::shared_ptr<ResponseQueue> resp_queue)
    : pImpl(std::make_unique<DisplayManager::Impl>(m, req_queue, resp_queue)) {
}

DisplayManager::~DisplayManager() = default;

auto DisplayManager::render() -> void {
    auto &impl{ this->pImpl };

    impl->handle();
    impl->run_once_block();
}

/* How it works? */
/*
 * Writing this so I don't forget in future
 *
 * 2 main components => menu + vimline
 *
 * menu     => [MenuEntry {EntryData}] (each entry has a EntryData state, so each entry can be seperately
 * manipulated) vimline  => Input (m_vimlne_buf, a common buffer shared by each state, works cuz only mode is
 * ever active)
 *
 * these are then wrapped with CatchEvent for input handling, the input_state_t is for multi-key stuff
 * the input handling is weird but simple enough for the scope
 *
 * modal    => confirm_modal
 *
 */
