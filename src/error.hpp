#ifndef ERROR_H
#define ERROR_H

#include <string>

struct Error {
    std::string msg;

    enum Level {
        Warning, // basic warning
        Err, // continuable error (overwrite and all)
    };
    Level level;
};

// Fatal errors are not meant to be handled by the Renderer

#endif
