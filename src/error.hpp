#ifndef ERROR_H
#define ERROR_H

#include <string>

struct Error {
    enum Level {
        FATAL, // system error
        WARNING, // basic warning
        CONTINUE, // continuable warning/error (overwrite and all)
    };

    Level level;
    std::string msg;
};

#endif
