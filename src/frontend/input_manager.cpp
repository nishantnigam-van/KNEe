#include "input_manager.hpp"

#include "file_handler.hpp"

struct InputManager::Impl {
    Model &m_model;
    EventQueue m_event_queue{ std::make_shared<EventQueue::element_type>() };

    Impl(Model &model) : m_model(model) {
        create_default(model); // to create a root and update info with the current directory
        // call this fxt to perform change needed
        // handle_action(Model &model, const Event &event);
    }

    auto reset_defaults() noexcept -> void {
        if (m_model.updated) {
            m_model.updated = false;
        }

        m_model.to_select = 0;
    }
};

InputManager::InputManager(Model &model) : pImpl(std::make_unique<Impl>(model)) {
}

InputManager::~InputManager() {
}

auto InputManager::event_queue() noexcept -> EventQueue {
    return pImpl->m_event_queue;
}

auto InputManager::handle() -> bool {
    auto &impl = pImpl;

    impl->reset_defaults();
    while (!impl->m_event_queue->empty()) {
        auto ev = impl->m_event_queue->back();
        impl->m_event_queue->pop();

        handle_action(impl->m_model, ev);

        if (ev.ev == EVENT::QUIT) {
            return false;
        }
    }

    return true;
}
