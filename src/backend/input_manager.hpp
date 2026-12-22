#ifndef INPUT_MANAGER_H
#define INPUT_MANAGER_H

#include <memory>

#include "model.hpp"

class InputManager {
  public:
    InputManager(Model &model, std::shared_ptr<EventQueue> event_queue);
    ~InputManager();

    InputManager(const InputManager &) = delete;
    InputManager operator=(const InputManager &) = delete;

    InputManager(InputManager &&) = delete;
    InputManager operator=(InputManager &&) = delete;

    auto event_queue() noexcept -> std::shared_ptr<EventQueue>;

    auto handle() -> bool;

  private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;
};

#endif
