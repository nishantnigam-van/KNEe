#include <memory>

#include "input_manager.hpp"
#include "renderer.hpp"

auto main() -> int {
    Model model{};
    auto resp_queue{ std::make_shared<ResponseQueue>() };
    auto req_queue{ std::make_shared<RequestQueue>() };

    InputManager inp{ model, req_queue, resp_queue };
    Renderer rd{ model, req_queue, resp_queue };

    while (inp.handle()) {
        rd.render();
    }

    return 0;
}
