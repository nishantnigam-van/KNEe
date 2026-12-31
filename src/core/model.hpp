#ifndef MODEL_H
#define MODEL_H

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "toml++/toml.hpp"

struct FSNode {
    std::string perms;
    std::filesystem::path name;
    std::uintmax_t size{ 0 };
    bool is_directory{ false };
};

struct Model {
    toml::table cfg;
    std::filesystem::path cwd;
    std::vector<FSNode> nodes;
};

#endif
