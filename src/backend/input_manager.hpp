#ifndef INPUT_MANAGER_H
#define INPUT_MANAGER_H

#include <memory>

#include "core/model.hpp"
#include "core/request.hpp"
#include "core/response.hpp"

class InputManager {
  public:
    InputManager(Model &model, std::shared_ptr<RequestQueue> req_queue, std::shared_ptr<ResponseQueue> resp_queue);
    ~InputManager();

    InputManager(const InputManager &) = delete;
    InputManager operator=(const InputManager &) = delete;

    InputManager(InputManager &&) = delete;
    InputManager operator=(InputManager &&) = delete;

    auto handle() -> bool;

  private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;
};

#endif
