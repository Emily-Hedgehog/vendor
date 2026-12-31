#pragma once

#include "direction/direction_system.h"
#include "haunt/controller.h"
#include <cmath>
#include <cstdio>

namespace haunt {

// The controller owns all gameplay decisions. These fields describe only the
// current frame, including what must be hidden behind a blocking screen.
struct Overlay {
    direction::Encounter encounter = direction::Encounter::None;
    std::string status, subtitle, title, action;
    bool death = false;
    unsigned photoNumber = 0;

    bool suspended() const { return encounter == direction::Encounter::Suspended; }
    bool danger() const { return encounter == direction::Encounter::Chase; }
    bool exclusive() const { return suspended() || danger(); }
};

inline const char* subtitle(Cue cue, bool alternate)
{
    switch (cue) {
    case Cue::Warning: return alternate ? "再拍一张，我就会靠得更近。" : "别再拍了。我会越来越近。";
    case Cue::Photo: return "那张老照片，我一直留着。";
    case Cue::Light: return alternate ? "灯又变了吗？" : "你看到灯光变了吗？";
    case Cue::Door: return "你也听到那扇门的声音了？";
    case Cue::Basement: return "那天晚上，也是这么黑。";
    default: return "";
    }
}

class EncounterDisplay {
    int shots = 0;
    double lastShot = 0;
public:
    static direction::Encounter classify(const Controller& ai, bool paused)
    {
        using direction::Encounter;
        if (paused || ai.state == State::Dead) return Encounter::Suspended;
        if (ai.state == State::Chase || ai.state == State::Contact) return Encounter::Chase;
        if (ai.state != State::Watch || !std::isfinite(ai.gap) || !ai.chapter) return Encounter::None;
        if (ai.still + 1e-7 < chapters[ai.chapter-1].wait) return Encounter::Watch;
        return ai.shots ? Encounter::Again : Encounter::Photograph;
    }

    Overlay update(const Controller& ai, bool paused, bool showStatus,
                   bool canChoose, bool sacrifice)
    {
        using direction::Encounter;
        Overlay out;
        out.encounter = classify(ai, paused);
        // Only accepted shots change the counter. The controller's clock
        // also stops during pause, unlike elapsed wall time.
        if (ai.shots > shots) lastShot = ai.now;
        shots = ai.shots;
        if (ai.state == State::Dead) {
            out.death = true;
            if (ai.outcome == Outcome::Ending) {
                out.title = "灯光熄灭，你留了下来";
                out.action = "[Esc] 退出游戏";
            } else {
                out.title = ai.outcome == Outcome::Memory ? "旧照片里的那个人，原来是你" : "你被亡灵抓住了";
                out.action = "[R] 从检查点重试";
            }
            return out;
        }
        if (paused) {
            out.title = "游戏已暂停";
            out.action = "[P] 继续游戏       [Esc] 退出";
            return out;
        }
        if (out.danger()) {
            out.title = ai.state == State::Contact ? "立即拉开距离" : "亡灵正在追赶你";
            return out;
        }
        out.subtitle = canChoose ? (sacrifice ? "[Y] 取消牺牲" : "[Y] 选择在下次死亡时牺牲")
                                 : subtitle(ai.dialogue.visible, ai.dialogue.alternate);
        if (!ai.chapter || ai.state == State::Hidden) return out;
        const bool reachable = std::isfinite(ai.gap);
        if (out.encounter == Encounter::Again && ai.now - lastShot < .8 - 1e-7)
            out.encounter = Encounter::Watch;
        if (showStatus) {
            out.status = ai.state == State::Approach ? "亡灵正在靠近" :
                         ai.state == State::Disturb ? "亡灵正在干扰环境" : "亡灵正在注视你";
            if (reachable) {
                char distance[32];
                std::snprintf(distance, sizeof(distance), "    %.1f m", ai.gap);
                out.status += distance;
            }
        }
        return out;
    }
};
}
