#ifndef MODEL_H
#define MODEL_H

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

struct FSNode {
    std::filesystem::path path;
    bool is_directory{ false };
    std::uintmax_t size{ 0 };
    std::string perms;
};

struct Model {
    std::filesystem::path cwd;
    std::vector<FSNode> nodes;
};

#endif
