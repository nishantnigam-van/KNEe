#ifndef ACTION_H
#define ACTION_H

/*
 * TODO: docs
 *
 * Actions handled by the backend
 */

#include <deque>
#include <string>
#include <variant>

struct Request {
    enum ENUM {
        Quit,
        Open,
        OpenFolder,
        OpenParent,
        Create,
        Rename,
        Delete,
        ReloadConfig,
    };

    struct DataOpen {
        size_t which;
    };

    struct DataRename {
        size_t which;
        std::string name;
    };

    struct DataCreate {
        std::string name;
    };

    struct DataDelete {
        size_t which;
    };

    ENUM ac;
    std::variant<std::nullptr_t, DataOpen, DataRename, DataCreate, DataDelete> data;
};

using RequestQueue = std::deque<Request>;

#endif
