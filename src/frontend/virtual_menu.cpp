#include "virtual_menu.hpp"

#include <cstdint>
#include <ftxui/ftxui.hpp>

namespace ftxui {

class VirtualMenuWidget : public ComponentBase {
  private:
    size_t *m_selected;
    const size_t m_visible;

  public:
    explicit VirtualMenuWidget(size_t *selected, size_t visible) : m_selected(selected), m_visible(visible) {
    }

    Element OnRender() override {
        const auto n{ std::clamp(ChildCount(), 0ul, SIZE_MAX) };

        *m_selected = std::clamp(*m_selected, 0ul, n - 1);

        std::vector<Element> curr{};
        if (n > m_visible) {
            const auto padding{ m_visible / 2 };

            // start (s) and end (e) are inclusive = [s, e]
            // e - s + 1 = v (must hold true for 'v' sized viewport
            const auto start{ std::clamp(*m_selected - padding, size_t{ 0 }, n - m_visible) };
            const auto end{ start + m_visible - 1 };

            curr.reserve(m_visible + 1);

            for (size_t i = start; i <= end; i++) {
                const auto &entry = ChildAt(i);
                curr.push_back(entry->Render());
            }
        } else {
            curr.reserve(n);

            for (size_t i = 0; i < n; i++) {
                const auto &entry{ ChildAt(i) };
                curr.push_back(entry->Render());
            }
        }

        return vbox(curr);
    }

    bool OnEvent(Event ev) override {
        const auto n{ ChildCount() };

        if (n == 0) return false;
        if (ev == Event::j || ev == Event::ArrowDown || ev.mouse().button == Mouse::WheelDown) {
            *m_selected = std::clamp(*m_selected + 1, size_t{ 0 }, n - 1);
            return true;
        } else if (ev == Event::k || ev == Event::ArrowUp || ev.mouse().button == Mouse::WheelUp) {
            *m_selected = std::clamp(*m_selected, size_t{ 1 }, n) - 1;
            return true;
        }

        return false;
    }

    // NOTE from official docs :
    //
    // Focus management ----------------------------------------------------------
    //
    // If this component contains children, this indicates which one is active,
    // nullptr if none is active.
    //
    // We say an element has the focus if the chain of ActiveChild() from the
    // root component contains this object.
    Component ActiveChild() override {
        if (ChildCount() == 0)
            return nullptr;
        else
            return ChildAt(*m_selected);
    }

    bool Focusable() const override {
        return true;
    }
};

} // namespace ftxui

auto ftxui::VirtualMenu(size_t *selected, size_t visible) -> Component {
    return Make<VirtualMenuWidget>(selected, visible);
}
