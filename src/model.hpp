#ifndef MODEL_H
#define MODEL_H

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

struct FSNode {
    std::string perms;
    std::filesystem::path name;
    std::uintmax_t size{ 0 };
    bool is_directory{ false };
};

struct Model {
    std::filesystem::path cwd;
    std::vector<FSNode> nodes;
};

#endif
