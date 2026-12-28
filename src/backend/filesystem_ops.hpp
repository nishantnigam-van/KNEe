#ifndef FILESYSTEM_OPS_HPP
#define FILESYSTEM_OPS_HPP

#include <filesystem>

void action_delete(const std::filesystem::path &path);
void action_rename(const std::filesystem::path &old_path, const std::filesystem::path &new_path);
void action_create_file(const std::filesystem::path &parent_path, const std::filesystem::path &name, bool is_directory);

#endif // FILESYSTEM_OPS_HPP
