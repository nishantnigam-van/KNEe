#include "virtual_menu.hpp"
#include <climits>
#include <ftxui/ftxui.hpp>

namespace ftxui {

class VirtualMenuWidget : public ComponentBase {
  private:
    int *m_selected;
    const int m_visible;

  public:
    explicit VirtualMenuWidget(int *selected, int visible) : m_selected(selected), m_visible(visible) {
    }

    Element OnRender() override {
        const auto n{ std::clamp(static_cast<int>(ChildCount()), 0, INT_MAX) };

        *m_selected = std::clamp(*m_selected, 0, n - 1);

        std::vector<Element> curr{};
        if (n > m_visible) {
            const auto padding{ m_visible / 2 };

            // start (s) and end (e) are inclusive = [s, e]
            // e - s + 1 = v (must hold true for 'v' sized viewport
            const auto start{ std::clamp(*m_selected - padding, 0, n - m_visible) };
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
        const auto n{ static_cast<int>(ChildCount()) };

        if (n == 0) return false;
        if (ev == Event::j || ev == Event::ArrowDown || ev.mouse().button == Mouse::WheelDown) {
            *m_selected = std::clamp(*m_selected + 1, 0, n - 1);
            return true;
        } else if (ev == Event::k || ev == Event::ArrowUp || ev.mouse().button == Mouse::WheelUp) {
            *m_selected = std::clamp(*m_selected - 1, 0, n - 1);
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

auto ftxui::VirtualMenu(int *selected, int visible) -> Component {
    return Make<VirtualMenuWidget>(selected, visible);
}
