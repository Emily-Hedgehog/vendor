#pragma once

#include <optional>
#include <string>

namespace direction {
struct Point { float x, y, z; };
struct Target {
    std::string name, room;
    Point point;
};
struct MissionState {
    bool inside = false, open = false, unlocked = false;
    bool entered = false, inBasement = false, complete = false, escaped = false;
    int collected = 0, minimum = 0, resolved = 0, required = 0, clues = 0;
    std::string missing, anomaly, step, detail;
    std::optional<Target> item;
};
struct MissionPanel {
    std::string chapter, title, detail, help, destination;
    float angle = 0, distance = 0;
};

class MissionGuide {
public:
    MissionPanel update(const MissionState& state, Point eye, Point forward,
                        bool request, float dt);
private:
    std::string previous;
    std::optional<Target> pinned;
    float idle = 0, visible = 0;
};
}
