#ifndef ACTION_H
#define ACTION_H

/*
 * TODO: docs
 *
 * Actions handled by the backend
 */

#include <deque>
#include <filesystem>
#include <variant>

struct Request {
    enum ENUM {
        Quit,
        Open,
        OpenFolder, // means goes back a directory
        OpenParent, // means goes back a directory
        Create, // just pass is directory to this
        Rename,
        Delete,
        Execute, // also need to provide the enum for this
    };

    struct DataOpen {
        std::filesystem::path path;
    };

    struct DataRename {
        std::filesystem::path path;
        std::string name;
    };

    struct DataCreate {
        std::string name;
        bool is_directory;
    };

    struct DataDelete {
        std::filesystem::path path;
    };

    ENUM ac;
    std::variant<std::nullptr_t, DataOpen, DataRename, DataCreate, DataDelete> data;
};

using RequestQueue = std::deque<Request>;

#endif
