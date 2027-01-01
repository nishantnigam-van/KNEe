#include "input_manager.hpp"

#include "core/response.hpp"
#include "toml++/toml.hpp"
#include <algorithm>
#include <filesystem>
#include <memory>
#include <print>
#include <string>

#include "core/config.hpp"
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
            return x.name < y.name;
        } else if (x.is_directory) {
            return true;
        } else if (y.is_directory) {
            return false;
        } else {
            return x.name < y.name;
        }
    });
}

fs::path path_from_string(std::string_view s) {
    // in windows, fs::path construction from std::string uses ANSI and not utf8 which is the default in POSIX,
    // so for cross-compatibility we convert to std::u8string and then construct fs::path since this is gauranteed
    // to use utf8
    return fs::path(std::u8string(s.begin(), s.end()));
}

// TODO: currently returns 0 if nothing else
size_t get_selection(std::vector<FSNode> &nodes, fs::path path) {
    for (size_t i = 0; i < nodes.size(); i++) {
        if (nodes[i].name == path) {
            return i;
        }
    }

    return 0;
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
        update_config();

        std::error_code ec;
        const fs::path current_path = fs::current_path(ec);
        if (ec) {
            std::println("Failed to get current directory");
            return;
        }

        if (!update_view(current_path)) {}
    }

    auto handle() -> bool {
        while (!m_req_queue->empty()) {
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
                const auto &[which] = get<Request::DataDelete>(req.data);
                const auto &cwd = m_model.cwd;

                action_delete(cwd / m_model.nodes[which].name);
                update_view(cwd);

                m_resp_queue->emplace_back(Response::Update,
                                           Response::DataUpdate{
                                               .to_select = std::clamp<size_t>(which, 0, m_model.nodes.size()),
                                           });

                break;
            }
            case Request::Rename: {
                const auto &[which, name] = get<Request::DataRename>(req.data);
                if (name.empty()) {
                    m_resp_queue->emplace_back(Response::Err, Error{
                                                                  .msg = "Node name can't be empty",
                                                                  .level = Error::Warning,
                                                              });
                    return true;
                }

                const auto &cwd = m_model.cwd;
                const auto old_path = m_model.nodes[which].name;
                const auto new_path = path_from_string(name);

                action_rename(cwd / old_path, cwd / new_path);
                update_view(m_model.cwd);

                m_resp_queue->emplace_back(Response::Update, Response::DataUpdate{
                                                                 .to_select = get_selection(m_model.nodes, new_path),
                                                             });

                break;
            }
            case Request::Create: {
                // TODO: only works for files
                const auto &[name] = get<Request::DataCreate>(req.data);
                if (name.empty()) {
                    m_resp_queue->emplace_back(Response::Err, Error{
                                                                  .msg = "Node name can't be empty",
                                                                  .level = Error::Warning,
                                                              });
                    return true;
                }

                const auto path = path_from_string(name);

                action_create_file(m_model.cwd, path, fs::is_directory(path));
                update_view(m_model.cwd);

                m_resp_queue->emplace_back(Response::Update, Response::DataUpdate{
                                                                 .to_select = get_selection(m_model.nodes, path),
                                                             });

                break;
            }
            case Request::ReloadConfig: {
                update_config();
                m_resp_queue->emplace_back(Response::Reload, nullptr);

                break;
            }
            }
        }

        return true;
    }

  private:
    void update_config() {
        auto &cfg = m_model.cfg;

        // TODO: cross-compatible correct config paths
        auto parse_result = toml::parse_file("src/core/.knee.toml");
        if (parse_result.failed()) {
            // TODO: not good enough error
            m_resp_queue->emplace_back(Response::Err, Error{
                                                          .msg = "Config file could not be parsed",
                                                          .level = Error::Err,
                                                      });

            parse_result = toml::parse(DEFAULT_CONFIG);
        }

        cfg = std::move(parse_result).table();
    }

    bool update_view(const fs::path &path) {
        std::error_code ec;
        fs::directory_iterator opened_dir(path, ec);
        if (ec) {
            m_resp_queue->emplace_back(Response::Err, Error{
                                                          .msg = "Cannot open directory: " + ec.message(),
                                                          .level = Error::Warning,

                                                      });

            return false;
        }

        m_model.cwd = path;

        m_model.nodes.clear();
        for (const auto &entry : opened_dir) {
            bool is_directory = entry.is_directory();
            std::uintmax_t size = is_directory ? 0 : entry.file_size();
            std::string perms_str = reading_perms(entry.status().permissions());

            m_model.nodes.emplace_back(FSNode{
                .perms = std::move(perms_str),
                .name = entry.path().filename().string(),
                .size = size,
                .is_directory = is_directory,
            });
        }
        sort_files(m_model.nodes);

        return true;
    }

    void action_open(const Request &event) {
        const auto &data = std::get<Request::DataOpen>(event.data);
        const auto &path = m_model.cwd / m_model.nodes[data.which].name;

        m_resp_queue->emplace_back(Response::RestoreIO,
                                   Response::DataRestoreIO{
                                       .open = [path]() -> std::expected<void, Error> {
                                           if (!open_node(path)) {
                                               return std::unexpected(Error{
                                                   .msg = "Execution of the node failed",
                                                   .level = Error::Warning,
                                               }); // TODO: might think some better way to solve this!
                                                   // // like take the error from openfile
                                           }
                                           return {};
                                       },
                                   });
    }

    void action_open_folder(const Request &event) {
        const auto data{ std::get<Request::DataOpen>(event.data) };
        const auto &path = m_model.cwd / m_model.nodes[data.which].name;

        if (!fs::is_directory(path)) {
            m_resp_queue->emplace_back(Response::Err, Error{
                                                          .msg = "Not a directory",
                                                          .level = Error::Warning,
                                                      });

            return;
        }

        update_view(path);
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
                                                          .msg = "Not a directory",
                                                          .level = Error::Warning,
                                                      });
            return;
        }

        if (update_view(parent)) {
            m_resp_queue->emplace_back(Response::Update, Response::DataUpdate{
                                                             .to_select = get_selection(m_model.nodes, cwd.filename()),
                                                         });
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
