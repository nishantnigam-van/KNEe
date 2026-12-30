#ifndef RENDERER_H
#define RENDERER_H

#include <memory>

#include "model.hpp"
#include "request.hpp"
#include "response.hpp"

class DisplayManager {
  public:
    DisplayManager(const Model &m, std::shared_ptr<RequestQueue> req_queue, std::shared_ptr<ResponseQueue> resp_queue);
    ~DisplayManager();

    DisplayManager(const DisplayManager &) = delete;
    DisplayManager operator=(const DisplayManager &) = delete;

    DisplayManager(DisplayManager &&) = delete;
    DisplayManager operator=(DisplayManager &&) = delete;

    auto render() -> void;

  private:
    struct Impl;
    const std::unique_ptr<Impl> pImpl;
};

#endif
