#ifndef INPUT_MANAGER_H
#define INPUT_MANAGER_H

#include <memory>

#include "event_queue.hpp"
#include "model.hpp"

class InputManager {
  public:
    InputManager(Model &m);
    ~InputManager();

    InputManager(const InputManager &) = delete;
    InputManager operator=(const InputManager &) = delete;

    InputManager(InputManager &&) = delete;
    InputManager operator=(InputManager &&) = delete;

    auto event_queue() noexcept -> EventQueue;

    auto handle() -> bool;

  private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;
};

#endif
