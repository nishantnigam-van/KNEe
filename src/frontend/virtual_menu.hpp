#ifndef VIRTUAL_MENU_HPP
#define VIRTUAL_MENU_HPP

#include <ftxui/component/app.hpp>

namespace ftxui {

auto VirtualMenu(size_t *selected, size_t visible) -> Component;

} // namespace ftxui

#endif
