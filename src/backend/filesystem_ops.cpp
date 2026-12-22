// basically include all the filesystem operations!
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

#include "filesystem_ops.hpp"

namespace fs = std::filesystem;

void action_delete_file(const fs::path &path) {
    if (fs::remove_all(path) == 0) { // this one return uintmax_t that is the number of files deleted
        throw std::runtime_error("1_ File or folder doesnt exists"); // 1_ means continuable error
    }
}

void action_rename(const fs::path &path,
                   const fs::path &parent_path,
                   std::string name) { // recive parent_path (not path)

    fs::rename(path, parent_path / name);
}

void action_create_file(const fs::path &parent_path, std::string name, bool is_directory) {
    if (is_directory) {
        fs::create_directory(parent_path / name);
    } else {
        if (fs::exists(parent_path / name))
            throw std::runtime_error("1_ File already exists");
        else {
            std::ofstream myFile(parent_path / name);
            if (myFile.is_open()) {
                myFile.close();
            } else {
                throw std::runtime_error("1_ Error creating file");
            }
        }
    }
}
