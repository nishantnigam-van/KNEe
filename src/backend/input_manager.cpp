#include "input_manager.hpp"

#include <memory>
#include <optional>

#include "event.hpp"
#include "file_opener.hpp"
#include "filesystem_ops.hpp"

namespace fs = std::filesystem;

namespace { // HELPER

std::string reading_perms(std::filesystem::perms p) {
    std::string Perm;
    using std::filesystem::perms;
    auto show = [&](char op, perms perm) { Perm.push_back(perms::none == (perm & p) ? '-' : op); };
    show('r', perms::owner_read);
    show('w', perms::owner_write);
    show('x', perms::owner_exec);
    show('r', perms::group_read);
    show('w', perms::group_write);
    show('x', perms::group_exec);
    show('r', perms::others_read);
    show('w', perms::others_write);
    show('x', perms::others_exec);
    return Perm;
}

void sort_files(std::vector<FSNode> &nodes) {
    std::sort(nodes.begin(), nodes.end(), [](FSNode x, FSNode y) -> int {
        if (x.is_directory && y.is_directory) {
            return x.path < y.path;
        } else if (x.is_directory) {
            return true;
        } else if (y.is_directory) {
            return false;
        } else {
            return x.path < y.path;
        }
    });
}

// TODO: currently returns 0 if nothing else
int get_selection(std::vector<FSNode> &nodes, fs::path path) {
    for (size_t i = 0; i < nodes.size(); i++) {
        if (nodes[i].path == path) {
            return i;
        }
    }

    return 0;
}

} // namespace

namespace { // ERROR

Error parse_runtime_error(const std::runtime_error &e) {
    std::string message = e.what();
    if (message.rfind("1_" == 0)) {
        return { Error::CONTINUE, message.substr(3), 1 };
    }
    if (message.rfind("2_" == 0)) {
        return { Error::WARNING, message.substr(3), 2 };
    }
    return { Error::WARNING, std::move(message), -1 };
}

Error parse_filesystem_error(const fs::filesystem_error &e) {
    const auto ec = e.code();
    const auto type = ec.default_error_condition();

    if (type == std::errc::not_enough_memory) {
        return { Error::FATAL, ec.message(), ec.value() };
    }

    if (type == std::errc::no_such_file_or_directory || type == std::errc::file_exists ||
        type == std::errc::permission_denied || type == std::errc::operation_not_permitted ||
        type == std::errc::directory_not_empty || type == std::errc::is_a_directory ||
        type == std::errc::not_a_directory || type == std::errc::filename_too_long ||
        type == std::errc::device_or_resource_busy || type == std::errc::cross_device_link) {
        return { Error::CONTINUE, ec.message(), ec.value() };
    }

    return { Error::WARNING, ec.message(), ec.value() };
}

} // namespace

struct InputManager::Impl {
  public:
    Model &m_model;
    std::shared_ptr<EventQueue> m_event_queue;

    Impl(Model &model, std::shared_ptr<EventQueue> event_queue) : m_model(model), m_event_queue(event_queue) {
        std::error_code ec;
        const fs::path current_path = fs::current_path(ec);
        if (ec) {
            m_model.err = {
                Error::FATAL,
                "Failed to get current directory: " + ec.message(),
                ec.value(),
            };
            return;
        }

        update_model(current_path);
    }

    auto reset_defaults() noexcept -> void {
        m_model.updated = false;
        m_model.err = std::nullopt;
        m_model.to_select = 0;
    }

    auto handle() -> bool {
        if (m_event_queue->empty()) return true;

        m_model.err = std::nullopt;
        auto event = m_event_queue->front();
        m_event_queue->pop_front();
        switch (event.ev) {
            case EVENT::Quit: {
                return false;
            }
            case EVENT::Open: {
                action_open(event);
                break;
            }
            case EVENT::OpenFolder: {
                action_open_folder(event);
                break;
            }
            case EVENT::OpenParent: {
                action_open_parent_folder(event);
                break;
            }
            case EVENT::Delete: {
                const auto &data = get<EVENT::Data_Delete>(event.data);
                action_delete(data.path);
                update_model(m_model.cwd);
                break;
            }
            case EVENT::Rename: {
                const auto &data = get<EVENT::Data_Rename>(event.data);
                action_rename(data.path, data.path.parent_path() / data.name);
                update_model(m_model.cwd);
                m_model.to_select = get_selection(m_model.nodes, m_model.cwd / data.name);
                break;
            }
            case EVENT::Create: {
                const auto &data = get<EVENT::Data_Create>(event.data);
                action_create_file(m_model.cwd, data.name, data.is_directory);
                update_model(m_model.cwd);
                m_model.to_select = get_selection(m_model.nodes, m_model.cwd / data.name);
                break;
            }
            case EVENT::Execute: {
                // TODO: after fixing remove the comment
                /*
                    handle_execution(get<EVENT::Data_Execute>(event.data));
                */
                break;
            }
        }

        return true;
    }

  private:
    bool update_model(const fs::path &path) {
        std::error_code ec;
        fs::directory_iterator opened_dir(path, ec);
        if (ec) {
            m_model.err = {
                Error::WARNING,
                "Cannot open directory: " + ec.message(),
                ec.value(),
            };
            return false;
        }

        m_model.cwd = path;

        m_model.nodes.clear();
        for (const auto &entry : opened_dir) {
            bool is_directory = entry.is_directory();
            std::uintmax_t size = is_directory ? 0 : entry.file_size();
            std::string perms_str = reading_perms(entry.status().permissions());

            m_model.nodes.emplace_back(FSNode{ entry.path(), is_directory, size, std::move(perms_str) });
        }
        sort_files(m_model.nodes);

        m_model.updated = true;

        return true;
    }

    void action_open(const Event &event) {
        const auto &data = std::get<EVENT::Data_Open>(event.data);
        const auto &path = data.path; // in the struct its in variable named path

        if (!open_node(path)) {
            m_model.err = {
                Error::WARNING,
                "Execution of the node failed",
                -1,
            }; // TODO: might think some better way to solve this! // like take the error from openfile
        }
    }

    void action_open_folder(const Event &event) {
        const auto data{ std::get<EVENT::Data_Open>(event.data) };
        const auto &path{ data.path };

        if (!fs::is_directory(path)) {
            m_model.err = {
                Error::WARNING,
                "Not a directory",
                -1,
            };
            return;
        }

        update_model(path);
    }

    void action_open_parent_folder(const Event &_) {
        const auto cwd = m_model.cwd;
        const auto &parent{ cwd.parent_path() };

        if (parent == cwd) {
            return;
        }

        if (!fs::is_directory(parent)) {
            m_model.err = {
                Error::WARNING,
                "Not a directory",
                -1,
            };
            return;
        }

        if (update_model(parent)) {
            m_model.to_select = get_selection(m_model.nodes, cwd);
        }
    }

    // TODO: this is not right!!
    void handle_execution(const auto &event) {
        switch (event.task) {
            case EVENT::Data_Execute::APPLY:
                while (!m_event_queue->empty()) {
                    try {
                        const auto &data_type = m_event_queue->front().ev;
                        switch (data_type) {
                            case EVENT::Delete: {
                                const auto &data = get<EVENT::Data_Delete>(m_event_queue->front().data);
                                action_delete(data.path);
                                break;
                            }
                            case EVENT::Rename: {
                                const auto &data = get<EVENT::Data_Rename>(m_event_queue->front().data);
                                action_rename(data.path, data.path.parent_path() / data.name);
                                break;
                            }
                            case EVENT::Create: {
                                const auto &data = get<EVENT::Data_Create>(m_event_queue->front().data);
                                // removed parent_path from data
                                // action_create_file(data.parent_path, data.name, data.is_directory);
                                break;
                            }
                            default:
                                break;
                        }

                        m_event_queue->pop_front();

                    } catch (const fs::filesystem_error &e) { // handle fs error
                        m_model.err = parse_filesystem_error(e);
                        break;
                    } catch (const std::runtime_error &e) { // handle manual error i gave
                        m_model.err = parse_runtime_error(e);
                        break;
                    } catch (const std::exception &e) { // handle the runtime exception
                        m_model.err = { Error::WARNING, e.what(), -1 };
                        break;
                    }
                }
                update_model(m_model.cwd);
                break;
            case EVENT::Data_Execute::UNDO:
                if (!m_event_queue->empty()) m_event_queue->pop_back();
                break;
            case EVENT::Data_Execute::SKIP:
                if (!m_event_queue->empty()) m_event_queue->pop_front();
                handle_execution(EVENT::Data_Execute{ EVENT::Data_Execute::APPLY });
                break;
            case EVENT::Data_Execute::SKIP_ALL:
                if (!m_event_queue->empty()) m_event_queue->clear();
                break;
            default:
                break;
        }
    }
};

InputManager::InputManager(Model &model, std::shared_ptr<EventQueue> event_queue)
    : pImpl(std::make_unique<Impl>(model, event_queue)) {
}

InputManager::~InputManager() {
}

auto InputManager::handle() -> bool {
    auto &impl = pImpl;

    impl->reset_defaults();
    return impl->handle();
}
