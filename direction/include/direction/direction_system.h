#pragma once

#include <cstddef>
#include <string>

namespace direction {

enum class Encounter { None, Suspended, Watch, Photograph, Again, Chase };
enum class Focus { None, Door, Locked, Switch, Item };

struct Context {
    Encounter encounter = Encounter::None;
    bool looked = false, entranceOpen = false, inside = false;
    bool flashlight = false, collected = false, viewed = false;
    bool toggleTutorial = false;

    Focus focus = Focus::None;
    bool doorOpen = false, canPickup = false;
    std::size_t remaining = 0;
    std::string itemHint;
    std::string action;
};

struct Hints {
    std::string progress;
    std::string tutorial;
    std::string interaction;
    std::string notice;
    float opacity = 1.f;
    bool urgent = false;
};

class DirectionSystem {
public:
    void notify(std::string text);
    Hints update(const Context& context, float seconds);

private:
    bool enabled = true, looked = false, entered = false, lit = false, viewed = false;
    std::string message;
    float remaining = 0;
};

} // namespace direction
