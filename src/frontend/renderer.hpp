#ifndef RENDERER_H
#define RENDERER_H

#include <memory>

#include "event_queue.hpp"
#include "model.hpp"

class Renderer {
  public:
    Renderer(const Model &m, EventQueue event_queue);
    ~Renderer();

    Renderer(const Renderer &) = delete;
    Renderer operator=(const Renderer &) = delete;

    Renderer(Renderer &&) = delete;
    Renderer operator=(Renderer &&) = delete;

    auto render() -> void;

  private:
    struct Impl;
    const std::unique_ptr<Impl> pImpl;
};

#endif
