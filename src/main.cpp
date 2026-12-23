#include <memory>

#include "input_manager.hpp"
#include "renderer.hpp"

auto main() -> int {
    Model model{};
    std::shared_ptr<EventQueue> event_queue{ std::make_shared<EventQueue>() };

    InputManager inp{ model, event_queue };
    Renderer rd{ model, event_queue };

    while (inp.handle()) {
        rd.render();
    }

    return 0;
}
