#include "input_manager.hpp"

#include <memory>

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
        return { Error::CONTINUE, message.substr(3) };
    }
    if (message.rfind("2_" == 0)) {
        return { Error::WARNING, message.substr(3) };
    }
    return { Error::WARNING, std::move(message) };
}

Error parse_filesystem_error(const fs::filesystem_error &e) {
    const auto ec = e.code();
    const auto type = ec.default_error_condition();

    if (type == std::errc::not_enough_memory) {
        return { Error::FATAL, ec.message() };
    }

    if (type == std::errc::no_such_file_or_directory || type == std::errc::file_exists ||
        type == std::errc::permission_denied || type == std::errc::operation_not_permitted ||
        type == std::errc::directory_not_empty || type == std::errc::is_a_directory ||
        type == std::errc::not_a_directory || type == std::errc::filename_too_long ||
        type == std::errc::device_or_resource_busy || type == std::errc::cross_device_link) {
        return { Error::CONTINUE, ec.message() };
    }

    return { Error::WARNING, ec.message() };
}

} // namespace

struct InputManager::Impl {
  private:
    Model &m_model;
    std::shared_ptr<ResponseQueue> m_resp_queue;
    std::shared_ptr<RequestQueue> m_req_queue;

  public:
    Impl(Model &model, std::shared_ptr<RequestQueue> req_queue, std::shared_ptr<ResponseQueue> resp_queue)
        : m_model{ model },
          m_resp_queue{ resp_queue },
          m_req_queue{ req_queue } {
        std::error_code ec;
        const fs::path current_path = fs::current_path(ec);
        if (ec) {
            m_resp_queue->emplace_back(Response::Err, Error{
                                                          .level = Error::FATAL,
                                                          .msg = "Failed to get current directory: " + ec.message(),
                                                      });
            return;
        }

        update_model(current_path);
    }

    auto handle() -> bool {
        if (m_req_queue->empty()) return true;

        auto req = m_req_queue->front();
        m_req_queue->pop_front();
        switch (req.ac) {
        case Request::Quit: {
            return false;
        }
        case Request::Open: {
            action_open(req);
            break;
        }
        case Request::OpenFolder: {
            action_open_folder(req);
            break;
        }
        case Request::OpenParent: {
            action_open_parent_folder(req);
            break;
        }
        case Request::Delete: {
            const auto &data = get<Request::DataDelete>(req.data);

            action_delete(data.path);
            update_model(m_model.cwd);

            m_resp_queue->emplace_back(Response::Update, Response::DataUpdate{});

            break;
        }
        case Request::Rename: {
            const auto &data = get<Request::DataRename>(req.data);

            action_rename(data.path, data.path.parent_path() / data.name);
            update_model(m_model.cwd);

            m_resp_queue->emplace_back(Response::Update,
                                       Response::DataUpdate{
                                           .to_select = get_selection(m_model.nodes, m_model.cwd / data.name),
                                       });

            break;
        }
        case Request::Create: {
            const auto &data = get<Request::DataCreate>(req.data);

            action_create_file(m_model.cwd, data.name, data.is_directory);
            update_model(m_model.cwd);

            m_resp_queue->emplace_back(Response::Update,
                                       Response::DataUpdate{
                                           .to_select = get_selection(m_model.nodes, m_model.cwd / data.name),
                                       });

            break;
        }
        case Request::Execute: {
            // TODO: after fixing remove the comment
            /*
                handle_execution(get<Action::Data_Execute>(event.data));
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
            m_resp_queue->emplace_back(Response::Err, Error{
                                                          .level = Error::WARNING,
                                                          .msg = "Cannot open directory: " + ec.message(),
                                                      });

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

        return true;
    }

    void action_open(const Request &event) {
        const auto &data = std::get<Request::DataOpen>(event.data);
        const auto &path = data.path; // in the struct its in variable named path

        m_resp_queue->emplace_back(
            Response::RestoreIO,
            Response::DataRestoreIO{
                .after = [path]() -> std::expected<void, Error> {
                    if (!open_node(path)) {
                        return std::unexpected(Error{
                            Error::WARNING,
                            "Execution of the node failed",
                        }); // TODO: might think some better way to solve this! // like take the error from openfile
                    }
                    return {};
                },
            });
    }

    void action_open_folder(const Request &event) {
        const auto data{ std::get<Request::DataOpen>(event.data) };
        const auto &path{ data.path };

        if (!fs::is_directory(path)) {
            m_resp_queue->emplace_back(Response::Err, Error{
                                                          .level = Error::WARNING,
                                                          .msg = "Not a directory",
                                                      });

            return;
        }

        update_model(path);
        m_resp_queue->emplace_back(Response::Update, Response::DataUpdate{ .to_select = 0 });
    }

    void action_open_parent_folder(const Request &_) {
        const auto cwd = m_model.cwd;
        const auto &parent{ cwd.parent_path() };

        if (parent == cwd) {
            return;
        }

        if (!fs::is_directory(parent)) {
            m_resp_queue->emplace_back(Response::Err, Error{
                                                          .level = Error::WARNING,
                                                          .msg = "Not a directory",
                                                      });
            return;
        }

        if (update_model(parent)) {
            m_resp_queue->emplace_back(Response::Update,
                                       Response::DataUpdate{ .to_select = get_selection(m_model.nodes, cwd) });
        }
    }
};

InputManager::InputManager(Model &model,
                           std::shared_ptr<RequestQueue> req_queue,
                           std::shared_ptr<ResponseQueue> resp_queue)
    : pImpl(std::make_unique<Impl>(model, req_queue, resp_queue)) {
}

InputManager::~InputManager() {
}

auto InputManager::handle() -> bool {
    auto &impl = pImpl;

    return impl->handle();
}
