#ifndef MODEL_H
#define MODEL_H

#include <cstdint>
#include <deque>
#include <filesystem>
#include <vector>

#include "event.hpp"

using EventQueue = std::deque<Event>;

struct FileNode {
    std::filesystem::path path;
    bool is_directory = false;
    std::uintmax_t size = 0;
    std::string perms;
};

struct Error {
    enum Level {
        FATAL, // system error
        WARNING, // basic warning
        CONTINUE, // continuable warning/error (overwrite and all)
    };

    Level level;
    std::string msg;
    int error_value; // best to give this too
};

struct Model {
    bool updated{ false };

    std::filesystem::path parent_path;
    std::vector<FileNode> nodes;
    int to_select{ 0 }; // only during re-modelling

    std::optional<Error> err;
};

#endif
