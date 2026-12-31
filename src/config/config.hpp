#ifndef CONFIG_H
#define CONFIG_H

#include <string_view>

inline constexpr std::string_view DEFAULT_CONFIG = R"(
[display]
theme = "tokyonight-dark"
nerd-font = true
)";

#endif
