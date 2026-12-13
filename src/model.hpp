#ifndef MODEL_H
#define MODEL_H

#include <cstdint>
#include <filesystem>
#include <vector>

struct FileNode {
    std::filesystem::path path;
    bool is_directory = false;
    std::uintmax_t size = 0;
};

struct Error {
    enum Level {
        FATAL,
        WARNING,
        CONTINUE,
    };

    Level level; // each msg will be reported to user but just differently
    std::string msg;
};

struct Model {
    bool updated{ false };

    std::filesystem::path parent_path; // needed cause in some cases
    std::vector<FileNode> files;
    int to_select{ 0 }; // not actual position of selection, only during re-modelling for going up a directory

    std::string current_error;
    Error err;
};

#endif
