#include "direction/direction_system.h"
#include <algorithm>
#include <utility>

namespace direction {
namespace {
std::string interaction(const Context& c)
{
    switch (c.focus) {
    case Focus::Door: return c.doorOpen ? "[F] 关门" : "[F] 开门";
    case Focus::Locked:
        if (!c.remaining) return "地下室已封锁，还缺少关键资料";
        return "地下室已封锁，还需收集 " + std::to_string(c.remaining) + " 份成长资料";
    case Focus::Switch: return "[Q] 开关灯光";
    case Focus::Item: return c.canPickup ? "[Q] " + c.itemHint : c.itemHint;
    default: return c.action;
    }
}
}

void DirectionSystem::notify(std::string text)
{
    message = std::move(text);
    remaining = message.empty() ? 0.f : 3.f;
}

Hints DirectionSystem::update(const Context& c, float seconds)
{
    Hints hints;
    if (c.encounter == Encounter::Suspended) return hints;
    looked |= c.looked;
    entered |= c.inside;
    lit |= c.flashlight;
    viewed |= c.viewed;
    if (c.toggleTutorial) {
        enabled = !enabled;
        notify(enabled ? "操作教学已开启" : "操作教学已关闭，按 F1 恢复");
    }
    if (c.encounter == Encounter::Chase) {
        hints.urgent = true;
        hints.interaction = "[Shift] 加速跑，摆脱亡灵";
        remaining -= std::max(0.f, seconds);
        return hints;
    }
    if (enabled) {
        if (c.encounter == Encounter::Watch) hints.tutorial = "保持静止，等待拍照时机";
        else if (c.encounter == Encounter::Photograph) hints.tutorial = "[K] 拍摄亡灵";
        else if (c.encounter == Encounter::Again) hints.tutorial = "[K] 再拍一次";
        else if (!entered && c.entranceOpen) hints.tutorial = "等门打开后，使用 WASD 进入老宅";
        else if (!entered && !looked) hints.tutorial = "向右移动鼠标，寻找老宅入口";
        else if (!entered) {
            if (c.focus != Focus::Door) hints.tutorial = "找到老宅入口门，将准星对准门板";
        }
        else if (c.collected && !viewed) hints.tutorial = "按 B 查看背包中的物品";
        else if (!lit) hints.tutorial = "按 E 打开手电筒";
        else if (!c.collected && c.focus != Focus::Item) hints.tutorial = "对准线索，先按 I 查看，再按 Q 拾取";
    }
    hints.interaction = interaction(c);
    if (remaining > 0) {
        hints.notice = message;
        const auto fadeIn = (3.f - remaining + std::max(0.f, seconds)) / .15f;
        hints.opacity = std::min({1.f, fadeIn, remaining / .4f});
        remaining -= std::max(0.f, seconds);
    }
    return hints;
}
} // namespace direction
