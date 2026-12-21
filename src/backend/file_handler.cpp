// note :1. add create and perform fxn if multiple paths are given
// 2. create_directory can be use to copy (i guess)
// 3. add what more fxns you want........(i cant remember)
#include "file_handler.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#include "event.hpp"
#include "file_opener.hpp"

namespace fs = std::filesystem;

namespace {

void update_model(Model &model, const auto &path) {
    model.files.clear();
    for (auto const &entry : fs::directory_iterator(path)) {
        auto is_directory = fs::is_directory(entry.path());
        model.files.emplace_back(entry.path(), is_directory, is_directory ? 0 : fs::file_size(entry.path()));
    }
    model.updated = true;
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

// TODO: currently `-1` isn't being handled in the backend
// frontend will blindly trust model.to_select
int get_selection(const Model &model, fs::path path) {
    const auto &files = model.files;
    for (size_t i = 0; i < files.size(); i++) {
        if (files[i].path == path) {
            return i;
        }
    }

    return 0;
}

void action_open_folder(Model &model, const Event &event) {
    const auto &data = get<EVENT::Data_OpenFolder>(event.data);
    auto &path = data.path; // in the struct its in variable named path

    if (fs::is_directory(path)) {
        model.parent_path = path;
        update_model(model, path);
        sort_files(model);
    } else {
        // handle_opening a file
        bool opened = openfile(path);
        if (!opened) model.current_error = "Couldn't open the file!"; // might think some better way to solve this!
    }
}

void action_open_parent_folder(Model &model, const Event &event) {
    const auto old_path = model.parent_path;
    model.parent_path = model.parent_path.parent_path();

    update_model(model, model.parent_path);
    sort_files(model);

    model.to_select = get_selection(model, old_path);
}

void action_delete_file(Model &model, const Event &event) {
    const auto &data = std::get<EVENT::Data_Delete>(event.data);
    auto &path = data.path;
    std::error_code error;
    if (fs::remove_all(path, error)) { // this one return uintmax_t that is the number of files deleted
        update_model(model, model.parent_path);
        sort_files(model);
    }
    if (error) model.current_error = "Error Deleting files " + error.message();
}

void action_rename(Model &model, const Event &event) {
    const auto &data = std::get<EVENT::Data_Rename>(event.data);
    auto &path = data.path;
    auto prev_selection = get_selection(model, path);

    std::error_code error;
    fs::rename(path, model.parent_path / data.name, error);
    if (error) {
        model.current_error = "Error renaming files " + error.message();
    } else {
        update_model(model, model.parent_path);
        sort_files(model);

        model.to_select = prev_selection;
    }
}

void action_create_file(Model &model, const Event &event) {
    const auto &data = std::get<EVENT::Data_Create_File>(event.data); // kinda convert pointer to that struct
    std::error_code error;
    if (data.is_directory) {
        const auto final = model.parent_path / data.name;
        fs::create_directory(final, error);
        if (error) {
            model.current_error = error.message();
        }
        update_model(model, model.parent_path);
        sort_files(model);
        model.to_select = get_selection(model, final);
    } else {
        if (fs::exists(model.parent_path / data.name, error))
            model.current_error = "File already exists";
        else {
            const auto final = model.parent_path / data.name;
            std::ofstream myFile(model.parent_path / data.name);
            if (myFile.is_open()) {
                myFile.close();
                update_model(model, model.parent_path);
                sort_files(model);
                model.to_select = get_selection(model, final);
            } else {
                model.current_error = "Error creating file";
            }
        }
    }
}

} // namespace

void create_default(Model &model) {
    model.parent_path = fs::current_path();

    update_model(model, model.parent_path);

    model.updated = true;

    sort_files(model);
}

void handle_action(Model &model, const Event &event) {
    model.current_error.clear();
    switch (event.ev) {
        case EVENT::Open:
            action_open_folder(model, event);
            break;
        case EVENT::Open_Parent_Folder:
            action_open_parent_folder(model, event);
            break;
        case EVENT::Delete:
            action_delete_file(model, event);
            break;
        case EVENT::Rename:
            action_rename(model, event);
            break;
        case EVENT::Create_File:
            action_create_file(model, event);
            break;
        default:
            break;
    }
}
