#ifndef EVENT_H
#define EVENT_H

/*
 * TODO: docs
 *
 * Events handled by the backend
 */

#include <deque>
#include <expected>
#include <functional>
#include <variant>

#include "error.hpp"

struct Response {
    enum ENUM {
        Err,
        Update,
        RestoreIO,
        Reload,
    };

    struct DataUpdate {
        size_t to_select{ 0 };
    };

    struct DataRestoreIO {
        std::function<std::expected<void, Error>()> open;
    };

    ENUM ev;
    std::variant<std::nullptr_t, Error, DataUpdate, DataRestoreIO> data;
};

using ResponseQueue = std::deque<Response>;

#endif
