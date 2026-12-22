#ifndef MODEL_H
#define MODEL_H

#include <cstdint>
#include <deque>
#include <filesystem>
#include <vector>

#include "event.hpp"

using variant_type = struct Event;

struct FileNode {
    std::filesystem::path path;
    bool is_directory = false;
    std::uintmax_t size = 0;
    std::string perms; // added this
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

    std::filesystem::path parent_path; // needed cause in some cases
    std::vector<FileNode> files;
    int to_select{ 0 }; // not actual position of selection, only during re-modelling for going up a directory

    std::deque<variant_type> event_queue; // this type allows to pop from both side

    Error err;
};

#endif
