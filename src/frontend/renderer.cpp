#include "renderer.hpp"

#include "ftxui/ftxui.hpp"
#include <algorithm>
#include <climits>
#include <format>
#include <ftxui/component/event.hpp>
#include <memory>
#include <ranges>

#include "event.hpp"
#include "virtual_menu.hpp"

namespace ui = ftxui;

namespace {

enum class Mode : std::uint8_t {
    NORMAL,
    SEARCH,
    CREATE,
    RENAME,
};

struct EntryData {
    bool remain_focus;
};

const auto DIR_FG{ ui::Color::LightSkyBlue1 };
const auto FILE_FG{ ui::Color::RGBA(0, 0, 0, 0) };
const auto FOCUS_BG{ ui::Color::RGBA(05, 05, 05, 255) };

} // namespace

struct Renderer::Impl {
  public:
    const Model &m_model;
    std::shared_ptr<EventQueue> m_event_queue;

  private:
    Mode m_mode{ Mode::NORMAL };

    // current MenuEntry selection
    int m_selected{ 0 };

    // holds persistent state, so anything can be changed any time
    std::vector<EntryData> m_entry_data;

    // this is only a container, the CatchEvent layer belongs to the parent
    // component set in _init_component()
    ui::Component m_menu{ ui::VirtualMenu(&m_selected, 20) };
    // ui::Component m_menu{ ui::Container::Vertical({}, &m_selected) };

    // Every vimline input component shares this buffer. This only works because
    // only one mode can be active any time (invaraint)
    std::string m_vimline_buf{};
    int m_cursor_position{ INT_MAX };

    // to display messages to user on vimline when in normal mode
    ui::Element m_vimline_out{ ui::text("") };

    // this is only a container, the CatchEvent layer belongs to the parent
    // component set in _init_component()
    ui::Component m_vimline{ ui::Container::Horizontal({}, nullptr) };

    /* storing different input modes rather than recomputing */
    const ui::Component m_input_search{ _make_input([this]() -> void {
        // NOTE: Maybe fuzzy-find? and in backend?

        const auto &model = this->m_model;
        const auto files = model.nodes | std::views::transform([](const FileNode &f) { return f.path.filename(); });

        if (auto found = std::find(files.begin(), files.end(), m_vimline_buf); found != files.end()) {
            m_selected = found - files.begin();
            m_vimline_out = ui::text(std::format("Found {}", (*found).string()));
        } else {
            m_vimline_out = ui::text("Could not find the requested node");
        }

        _set_mode(Mode::NORMAL);
    }) };

    const ui::Component m_input_create{ _make_input([this]() -> void {
        m_event_queue->emplace_back(EVENT::Create_File, EVENT::Data_Create_File{ .name = m_vimline_buf });

        m_selected = m_model.to_select;

        _set_mode(Mode::NORMAL);
    }) };

    const ui::Component m_input_rename{ _make_input(
        [this]() -> void {
            m_event_queue->emplace_back(
                EVENT::Rename, EVENT::Data_Rename{ .path = m_model.nodes[m_selected].path, .name = m_vimline_buf });
            _set_mode(Mode::NORMAL);
        },
        &m_cursor_position) };

    /* Modal related */
    ui::Component m_modal_comp{ ui::Container::Vertical({}) };
    bool m_modal_show{ false };

    ui::App m_app{ ui::App::TerminalOutput() };

    // The final component is not stored and instead passed directly to ui::Loop,
    // the Renderer only holds handles to components it would manage
    ui::Loop m_loop{ &m_app, _init_component() };

  public:
    Impl(const Model &model, std::shared_ptr<EventQueue> event_queue) : m_model(model), m_event_queue(event_queue) {
        m_app.ForceHandleCtrlC(false);
    }

    auto update_menu() -> void {
        m_menu->DetachAllChildren();

        const auto &files = m_model.nodes;
        if (files.size() == 0) {
            // NOTE: Adding a focusable child to m_menu so that event handling
            // doesn't bug out when there are no children
            m_menu->Add(ui::Renderer([](bool focused) { return ui::text("Nothing in here twin"); }));
        } else {
            m_entry_data.clear();
            m_entry_data.reserve(files.size());
            for (const auto &f : files) {
                m_entry_data.push_back(_gen_entry_data(f));
            }

            for (size_t i = 0; i < files.size(); i++) {
                m_menu->Add(_get_entry(files[i], m_entry_data[i]));
            }
        }

        m_selected = m_model.to_select;

        m_app.RequestAnimationFrame();
    }

    auto set_error(Error err) -> void {
        switch (err.level) {
            case Error::CONTINUE: {
                // TODO: will change, hopefully
                m_vimline_out = ui::text(std::format("[Continue?] {}", err.msg));
                break;
            }
            case Error::WARNING: {
                m_vimline_out = ui::text(std::format("[WARN] {}", err.msg)) | ui::color(ui::Color::Yellow3Bis);
                break;
            }
            case Error::FATAL: {
                // damage is already done :)
                break;
            }
        }
        m_app.RequestAnimationFrame();
    }

    auto run_once_block() -> void {
        m_loop.RunOnceBlocking();
    }

  private:
    static auto _gen_entry_data(const FileNode &f) -> EntryData {
        return EntryData{
            .remain_focus = false,
        };
    }

    static auto _get_entry(const FileNode &f, const EntryData &ed) -> ui::Component {
        const auto is_directory = f.is_directory;
        return ui::MenuEntry(f.path.filename().string(),
                             ui::MenuEntryOption{
                                 .transform = [&ed, is_directory](ui::EntryState state) -> ui::Element {
                                     char pfx{ '=' };
                                     ui::Color color{ FILE_FG };
                                     if (is_directory) {
                                         pfx = '>';
                                         color = DIR_FG;
                                         state.label += '/';
                                     }

                                     std::string entry{};
                                     entry.reserve(state.label.size() + 6);
                                     ui::Element e;
                                     if (state.focused || ed.remain_focus) {
                                         std::format_to(std::back_inserter(entry), "{}>  {}", pfx, state.label);
                                         e = ui::text(entry);
                                         e = e | ui::bold | ui::bgcolor(FOCUS_BG);
                                     } else {
                                         std::format_to(std::back_inserter(entry), "{}  {}", pfx, state.label);
                                         e = ui::text(entry);
                                     }
                                     e |= ui::color(color);

                                     return e;
                                 },
                             });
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
        return ui::Input(&m_vimline_buf, "  yo bro", option);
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
        static auto prev_selection = m_selected;

        m_mode = m;
        m_vimline->DetachAllChildren();
        switch (m_mode) {
            case Mode::NORMAL: {
                m_entry_data[prev_selection].remain_focus = false;
                m_vimline->Add(ui::Renderer([this]() {
                    return ui::hbox({
                               m_vimline_out | ui::flex,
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

                m_entry_data[m_selected].remain_focus = true;
                prev_selection = m_selected;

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
                m_vimline_buf = m_model.nodes[m_selected].path.filename().string();
                m_cursor_position = INT_MAX;

                m_entry_data[m_selected].remain_focus = true;
                prev_selection = m_selected;

                _set_vimline(m_input_rename, "RENAME");

                break;
            }
        }
    };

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
        return ui::Renderer([&](bool focused) {
            return ui::hbox({
                ui::text("DELETE  ") | ui::color(ui::Color::Red),
                ui::text(std::format("{}", to_delete.filename().string())),
            });
        });
    }

    auto _init_component() -> ui::Component {
        this->update_menu();

        _set_mode(Mode::NORMAL);

        auto menu_layout = ui::Renderer(m_menu, [this]() {
            return ui::vbox({
                window(ui::text(m_model.parent_path.string()) | ui::bold, m_menu->Render()),
            });
        });
        auto menu = ui::CatchEvent(menu_layout, [this](ui::Event ev) -> bool {
            struct input_state_t {
                uint8_t gg_count{ 0 };
            };
            static input_state_t inp{};

            switch (m_mode) {
                case Mode::NORMAL:
                    if (ev == ui::Event::q || ev == ui::Event::Q) {
                        m_event_queue->emplace_back(EVENT::QUIT, nullptr);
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
                    } else if (ev == ui::Event::J) {
                        const auto &files{ m_model.nodes };
                        const auto &to_open{ files[m_selected].path };
                        m_event_queue->emplace_back(EVENT::Open, EVENT::Data_OpenFolder{ .path = to_open });
                        return true;
                    } else if (ev == ui::Event::K) {
                        m_event_queue->emplace_back(EVENT::Open_Parent_Folder, nullptr);
                        return true;
                    } else if (ev == ui::Event::x || ev == ui::Event::X) {
                        const auto &files{ m_model.nodes };
                        const auto &to_delete{ files[m_selected].path };
                        const auto delete_modal = _delete_modal(to_delete);
                        _confirm_modal(
                            delete_modal,
                            [this, to_delete]() {
                                m_event_queue->emplace_back(EVENT::Delete, EVENT::Data_Delete{ .path = to_delete });
                            },
                            []() {});
                        return true;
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

        auto vimline_layout = ui::Renderer(m_vimline, [this]() {
            return ui::vbox({
                m_vimline->Render() | ui::border,
            });
        });
        auto vimline = ui::CatchEvent(vimline_layout, [this](ui::Event ev) -> bool {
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

        auto root = ui::Container::Vertical({ menu, vimline }) | ui::CatchEvent([this](ui::Event ev) -> bool {
                        if (ev == ui::Event::CtrlC) {
                            m_event_queue->emplace_back(EVENT::QUIT, nullptr);
                            m_app.Exit();
                            return true;
                        }
                        return false;
                    });

        return root | ui::Modal(m_modal_comp, &m_modal_show);
    }
};

Renderer::Renderer(const Model &m, std::shared_ptr<EventQueue> event_queue)
    : pImpl(std::make_unique<Renderer::Impl>(m, event_queue)) {
}

Renderer::~Renderer() = default;

auto Renderer::render() -> void {
    auto &impl{ this->pImpl };
    auto &model{ impl->m_model };

    if (model.err.has_value()) {
        impl->set_error(model.err.value());
    }

    if (model.updated) {
        impl->update_menu();
    }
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
 * */
