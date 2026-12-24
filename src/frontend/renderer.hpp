#ifndef RENDERER_H
#define RENDERER_H

#include <memory>

#include "model.hpp"
#include "request.hpp"
#include "response.hpp"

class Renderer {
  public:
    Renderer(const Model &m, std::shared_ptr<RequestQueue> req_queue, std::shared_ptr<ResponseQueue> resp_queue);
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
