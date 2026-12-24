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
    };

    struct DataUpdate {
        int to_select{ 0 };
    };

    struct DataRestoreIO {
        using Closure = std::function<std::expected<void, Error>()>;
        Closure before{ []() -> std::expected<void, Error> { return {}; } };
        Closure after{ []() -> std::expected<void, Error> { return {}; } };
    };

    ENUM ev;
    std::variant<std::nullptr_t, Error, DataUpdate, DataRestoreIO> data;
};

using ResponseQueue = std::deque<Response>;

#endif
