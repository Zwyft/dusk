#pragma once

#include "button.hpp"
#include "component.hpp"
#include "group_button.hpp"
#include "select_button.hpp"

namespace dusk::ui {

class Pane : public FluentComponent<Pane> {
public:
    enum class Type {
        Controlled,
        Uncontrolled,
    };

    explicit Pane(Rml::Element* parent, Type type);

    bool focus() override;
    bool focus_last();

    void set_selected_item(int index);
    Component& register_control(
        Component& component, Pane& nextPane, std::function<void(Pane&)> callback);

    Rml::Element* add_section(const Rml::String& text, bool collapsible = false);
    ControlledButton& add_button(ControlledButton::Props props) {
        return add_child<ControlledButton>(std::move(props));
    }
    GroupButton& add_group_button(GroupButton::Props props) {
        return add_child<GroupButton>(std::move(props));
    }
    Button& add_button(Rml::String text) { return add_child<Button>(std::move(text)); }
    ControlledSelectButton& add_select_button(ControlledSelectButton::Props props) {
        return add_child<ControlledSelectButton>(std::move(props));
    }
    void clear();

    template <typename T, typename... Args>
    requires std::is_base_of_v<Component, T> T& add_child(Args&&... args) {
        auto child = std::make_unique<T>(
            mCurrentSection ? mCurrentSection : mRoot, std::forward<Args>(args)...);
        T& ref = *child;
        mChildren.emplace_back(std::move(child));
        return ref;
    }

private:
    Type mType;
    Rml::Element* mCurrentSection = nullptr;
};

}  // namespace dusk::ui
