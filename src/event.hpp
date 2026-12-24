#ifndef EVENT_H
#define EVENT_H

#include <filesystem>
#include <variant>

namespace EVENT {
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

struct Data_Open {
    std::filesystem::path path;
};

struct Data_Rename {
    std::filesystem::path path;
    std::string name;
};

struct Data_Create {
    std::string name;
    bool is_directory;
};

struct Data_Delete {
    std::filesystem::path path;
};

struct Data_Execute {
    enum HOW {
        APPLY,
        UNDO,
        SKIP, // skips the current task to perform in the list // in case a error happend and you want to skip that and
              // continue
        SKIP_ALL, // clear the queue with no remaining task to perform
    };
    HOW task;
};

} // namespace EVENT

struct Event {
    EVENT::ENUM ev;
    std::variant<std::nullptr_t,
                 EVENT::Data_Open,
                 EVENT::Data_Rename,
                 EVENT::Data_Delete,
                 EVENT::Data_Create,
                 EVENT::Data_Execute>
        data;
};

#endif
