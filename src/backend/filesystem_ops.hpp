#ifndef FILESYSTEM_OPS_HPP
#define FILESYSTEM_OPS_HPP

#include <filesystem>

#include <string>

void action_delete_file(const std::filesystem::path &path);
void action_rename(const std::filesystem::path &path,
                   const std::filesystem::path &parent_path,
                   std::string name); // recive parent_path (not path)
void action_create_file(const std::filesystem::path &parent_path, std::string name, bool is_directory);

#endif // FILESYSTEM_OPS_HPP
