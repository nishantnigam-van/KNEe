#include <algorithm>
#include <exception>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "event.hpp"
#include "file_handler.hpp"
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

bool update_model(Model &model, const fs::path &path) {
    std::error_code ec;
    fs::directory_iterator opened_dir(path, ec); // iterator is a class ~
    if (ec) {
        model.err = {
            Error::Level::WARNING,
            "Cannot open directory: " + ec.message(),
            ec.value(),
        };
        return false;
    }

    model.files.clear();

    for (const auto &entry : opened_dir) {
        bool is_directory = entry.is_directory();
        std::uintmax_t size = is_directory ? 0 : entry.file_size();
        std::string perms_str = reading_perms(entry.status().permissions());

        model.files.emplace_back(FileNode{ entry.path(), is_directory, size, std::move(perms_str) });
    }

    model.updated = true;
    return true;
}

void sort_files(Model &model) {
    auto &files = model.files;
    std::sort(files.begin(), files.end(), [](FileNode x, FileNode y) -> int {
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
int get_selection(const Model &model, fs::path path) {
    const auto &files = model.files;
    for (size_t i = 0; i < files.size(); i++) {
        if (files[i].path == path) {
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
        return { Error::Level::CONTINUE, message.substr(3), 1 };
    }
    if (message.rfind("2_" == 0)) {
        return { Error::Level::WARNING, message.substr(3), 2 };
    }
    return { Error::Level::WARNING, std::move(message), -1 };
}

Error parse_filesystem_error(const fs::filesystem_error &e) {
    const auto ec = e.code();
    const auto type = ec.default_error_condition();

    if (type == std::errc::not_enough_memory) {
        return { Error::Level::FATAL, ec.message(), ec.value() };
    }

    if (type == std::errc::no_such_file_or_directory || type == std::errc::file_exists ||
        type == std::errc::permission_denied || type == std::errc::operation_not_permitted ||
        type == std::errc::directory_not_empty || type == std::errc::is_a_directory ||
        type == std::errc::not_a_directory || type == std::errc::filename_too_long ||
        type == std::errc::device_or_resource_busy || type == std::errc::cross_device_link) {
        return { Error::Level::CONTINUE, ec.message(), ec.value() };
    }

    return { Error::Level::WARNING, ec.message(), ec.value() };
}

} // namespace

void create_default(Model &model) {
    std::error_code ec;
    const fs::path current_path = fs::current_path(ec);
    if (ec) {
        model.err = {
            Error::Level::FATAL,
            "Failed to get current directory: " + ec.message(),
            ec.value(),
        };
        return;
    }

    model.parent_path = current_path;
    if (update_model(model, model.parent_path)) {
        sort_files(model);
    }
}

void action_open_folder(Model &model, const Event &event) {
    const auto &data = std::get<EVENT::Data_OpenFolder>(event.data);
    const auto &path = data.path; // in the struct its in variable named path

    std::error_code ec;
    bool is_dir = fs::is_directory(path, ec);
    if (ec) {
        model.err = {
            Error::Level::WARNING,
            "Cannot access path: " + ec.message(),
            ec.value(),
        };
        return;
    }

    if (is_dir) {
        if (update_model(model, path)) {
            model.parent_path = path;
            sort_files(model);
        }
    } else {
        // handle opening a file
        if (!openfile(path)) {
            model.err = {
                Error::Level::WARNING,
                "Couldn't open the file!",
                -1,
            }; // TODO: might think some better way to solve this! // like take the error from openfile
        }
    }
}

void action_open_parent_folder(Model &model, const Event &event) {
    const fs::path parent = model.parent_path;
    const fs::path grandparent = parent.parent_path();

    if (grandparent == parent) { // saves some complexity when at root folder
        return;
    }

    if (update_model(model, grandparent)) {
        model.parent_path = grandparent;
        sort_files(model);
        model.to_select = get_selection(model, parent);
    }
}

void handle_execution(const auto &event, auto &model) {
    switch (event.task) {
        case EVENT::Data_Execute::APPLY:
            while (!model.event_queue.empty()) {
                try {
                    const auto &data_type = model.event_queue.front().ev;
                    switch (data_type) {
                        case EVENT::Delete: {
                            const auto &data = get<EVENT::Data_Delete>(model.event_queue.front().data);
                            action_delete_file(data.path);
                            break;
                        }
                        case EVENT::Rename: {
                            const auto &data = get<EVENT::Data_Rename>(model.event_queue.front().data);
                            action_rename(data.path, data.path.parent_path(), data.name);
                            break;
                        }
                        case EVENT::Create_File: {
                            const auto &data = get<EVENT::Data_Create_File>(model.event_queue.front().data);
                            action_create_file(data.parent_path, data.name, data.is_directory);
                            break;
                        }
                        default:
                            break;
                    }

                    model.event_queue.pop_front();

                } catch (const fs::filesystem_error &e) { // handle fs error
                    model.err = parse_filesystem_error(e);
                    break;
                } catch (const std::runtime_error &e) { // handle manual error i gave
                    model.err = parse_runtime_error(e);
                    break;
                } catch (const std::exception &e) { // handle the runtime exception
                    model.err = { Error::Level::WARNING, e.what(), -1 };
                    break;
                }
            }
            update_model(model, model.parent_path);
            sort_files(model);
            break;
        case EVENT::Data_Execute::UNDO:
            if (!model.event_queue.empty()) model.event_queue.pop_back();
            break;
        case EVENT::Data_Execute::SKIP:
            if (!model.event_queue.empty()) model.event_queue.pop_front();
            handle_execution(EVENT::Data_Execute{ EVENT::Data_Execute::APPLY }, model);
            break;
        case EVENT::Data_Execute::SKIP_ALL:
            if (!model.event_queue.empty()) model.event_queue.clear();
            break;
        default:
            break;
    }
}

void handle_action(Model &model, const Event &event) {
    model.err = {};
    try {
        switch (event.ev) {
            case EVENT::Open:
                action_open_folder(model, event);
                break;
            case EVENT::Open_Parent_Folder:
                action_open_parent_folder(model, event);
                break;
            case EVENT::Execute: {
                handle_execution(get<EVENT::Data_Execute>(event.data), model);
                break;
            }
            default:
                model.event_queue.push_back(event);
                break;
        }
    } catch (const std::exception &e) {
        model.err = {
            Error::Level::FATAL,
            e.what(),
            -1,
        };
    }
}
