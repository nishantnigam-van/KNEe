#include "input_manager.hpp"
#include "renderer.hpp"

auto main() -> int {
    Model model{};

    InputManager inp{ model };
    Renderer rd{ model, inp.event_queue() };

    while (inp.handle()) {
        rd.render();
    }

    return 0;
}
