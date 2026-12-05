#ifndef EVENT_H
#define EVENT_H

#include <filesystem>
#include <variant>

namespace EVENT {
enum ENUM {
    QUIT,

    // Input-ish
    Open,
    Open_Parent_Folder, // means goes back a directory
    Create_File, // just pass is directory to this
    Rename,
    Delete,
};

struct Data_OpenFolder {
    std::filesystem::path path;
};

struct Data_Rename {
    std::filesystem::path path;
    std::string name;
};

struct Data_Create_File { // so basically you just give me a string with is_directory and i will create a file in that
                          // parent folder which is in model
    std::string name;
    bool is_directory;
};

struct Data_Delete {
    std::filesystem::path path;
};

} // namespace EVENT

struct Event {
    EVENT::ENUM ev;
    std::
        variant<std::nullptr_t, EVENT::Data_OpenFolder, EVENT::Data_Rename, EVENT::Data_Delete, EVENT::Data_Create_File>
            data;
};

#endif
