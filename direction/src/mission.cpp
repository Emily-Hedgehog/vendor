#include "direction/mission.h"
#include <algorithm>
#include <cmath>

namespace direction {
namespace {
std::string count(int n, int total)
{
    return std::to_string(n) + " / " + std::to_string(total);
}

// Doorway centres stay fixed when their door panels rotate.
Target basementApproach(Point eye)
{
    if (eye.x < 14.f) return {"楼梯厅入口", "走廊尽头", {14,1,-7}};
    if (eye.z < -5.3f && eye.y > 0) return {"下行楼梯", "楼梯厅", {16,0,-5.2f}};
    return {"地下室门", "楼梯下方", {16,-1.7f,-1.1f}};
}
}

MissionPanel MissionGuide::update(const MissionState& s, Point eye, Point forward,
                                  bool request, float dt)
{
    MissionPanel out;
    std::optional<Target> target;
    if (s.escaped) {
        out.chapter = "第三章  ·  重生";
        out.title = "已逃离地下室";
        out.detail = "当前探索已完成";
    } else if (s.entered) {
        out.chapter = "第二章  ·  封存";
        out.title = s.complete ? "逃离地下室" : "调查异常  " + count(s.resolved, s.required);
        out.detail = s.complete ? (s.inBasement ? "所有异常已处理" : "返回地下室内")
                                : s.anomaly + "  ·  已回收 " + std::to_string(s.clues) + " 条线索";
        if (!s.inBasement) target = basementApproach(eye);
        else if (s.complete) target = Target{"出口标志", "地下室大厅", {14.45f,-1.6f,-.1f}};
    } else if (!s.inside && !s.collected && !s.unlocked) {
        out.chapter = "引子";
        out.title = s.open ? "穿过入口，进入老宅" : "打开老宅入口门";
        target = Target{"入口门", "老宅门外", {0,1.1f,-7}};
    } else {
        out.chapter = "第一章  ·  回忆";
        if (s.unlocked) {
            out.title = "前往地下室";
            out.detail = "成长资料已齐，地下室已解锁";
            target = basementApproach(eye);
        } else {
            out.title = s.collected >= s.minimum ? "寻找缺失的关键资料"
                : "收集成长资料  " + count(s.collected, s.minimum);
            out.detail = s.missing.empty() ? "继续寻找照片、书籍和纸张" : "尚缺  " + s.missing;
            target = s.item;
        }
    }

    const auto key = out.chapter + out.title + out.detail + s.step + std::to_string(s.collected);
    if (key != previous) {
        previous = key;
        idle = visible = 0;
        pinned.reset();
    }
    dt = std::max(dt, 0.f);
    idle += dt;
    visible = request ? 5.f : std::max(0.f, visible - dt);
    // Walking past another collectible must not redirect an active arrow.
    // Stair waypoints, in contrast, should advance as the player moves.
    if (s.inside && !s.unlocked && !s.entered && target) {
        if (request) pinned = target;
        if (visible > 0 && pinned) target = pinned;
    }
    if (s.escaped) return out;
    if (!target) {
        if (!s.detail.empty()) {
            out.help = visible > 0 ? s.detail : (idle >= 30 ? "按 V 查看当前步骤的线索" : "[V] 查看操作提示");
        } else out.help = "暂无可定位的目标";
        return out;
    }
    out.help = idle >= 30 ? "搜索范围  ·  " + target->room + "    [V] 定位" : "[V] 显示方向";
    if (visible <= 0) return out;
    const float x = target->point.x - eye.x, z = target->point.z - eye.z;
    const float y = target->point.y - eye.y;
    const float horizontal = std::hypot(x,z);
    out.distance = std::hypot(horizontal,y);
    out.destination = target->room + "  ·  " + target->name;
    // Clockwise from screen up. Looking down does not reverse the compass.
    out.angle = std::atan2(forward.x*z - forward.z*x, forward.x*x + forward.z*z);
    out.help = horizontal < .3f ? "已到目标附近" : "";
    if (horizontal < 3 && std::abs(y) > .6f) {
        if (!out.help.empty()) out.help += "  ·  ";
        out.help += y > 0 ? "抬头看" : "低头看";
    }
    return out;
}
}
