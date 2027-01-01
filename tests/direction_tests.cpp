#include "direction/direction_system.h"
#include "direction/mission.h"
#include <cmath>
#include <iostream>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "Failed at line " << __LINE__ << ": " #expr; return 1; } } while (false)

int main()
{
    using namespace direction;
    DirectionSystem guide;
    Context c;
    auto tick = [&] { return guide.update(c, .1f); };
    CHECK(tick().tutorial.find("移动鼠标") != std::string::npos);
    c.looked = true;
    c.focus = Focus::Door;
    CHECK(tick().interaction == "[F] 开门");
    CHECK(tick().tutorial.empty());
    c.focus = Focus::None;
    c.looked = false;
    CHECK(tick().tutorial.find("入口门") != std::string::npos);
    c.focus = Focus::Door;
    c.doorOpen = c.entranceOpen = true;
    CHECK(tick().interaction == "[F] 关门");
    CHECK(tick().tutorial.find("WASD") != std::string::npos);
    c.inside = true;
    c.focus = Focus::None;
    CHECK(tick().interaction.empty());
    CHECK(tick().tutorial.find("手电筒") != std::string::npos);
    c.flashlight = true;
    CHECK(tick().tutorial.find("先按 I 查看，再按 Q 拾取") != std::string::npos);
    c.flashlight = false;
    c.focus = Focus::Item;
    c.itemHint = "[I] 查看「童年的合影」";
    CHECK(tick().interaction == c.itemHint);
    CHECK(tick().tutorial.empty());
    c.itemHint = "拾取「童年的合影」";
    c.canPickup = true;
    CHECK(tick().interaction == "[Q] 拾取「童年的合影」");
    CHECK(tick().tutorial.empty());
    c.collected = true;
    c.canPickup = false;
    c.itemHint = "已收集";
    CHECK(tick().interaction == "已收集");
    CHECK(tick().tutorial.find("背包") != std::string::npos);
    c.viewed = true;
    CHECK(tick().tutorial.empty());
    c.focus = Focus::Locked;
    c.remaining = 4;
    CHECK(tick().interaction.find("4") != std::string::npos);
    c.remaining = 0;
    CHECK(tick().interaction.find("关键资料") != std::string::npos);
    c.focus = Focus::Switch;
    CHECK(tick().interaction == "[Q] 开关灯光");
    c.focus = Focus::None;
    c.action = "[T] 处理当前异常";
    CHECK(tick().interaction == c.action);
    c.encounter = Encounter::Watch;
    CHECK(tick().tutorial.find("静止") != std::string::npos);
    c.encounter = Encounter::Photograph;
    CHECK(tick().tutorial.find("[K]") != std::string::npos);
    c.encounter = Encounter::Chase;
    CHECK(tick().urgent && tick().tutorial.empty());
    guide.notify("已拾取");
    c.encounter = Encounter::Suspended;
    CHECK(guide.update(c, 5.f).notice.empty() && tick().interaction.empty());
    c.encounter = Encounter::None;
    CHECK(guide.update(c, 3.f).notice == "已拾取");
    CHECK(tick().notice.empty());

    DirectionSystem early;
    c = {};
    c.flashlight = c.viewed = c.collected = true;
    c.toggleTutorial = true;
    CHECK(early.update(c, .1f).tutorial.empty());
    c.inside = true;
    c.flashlight = c.viewed = false;
    CHECK(early.update(c, .1f).tutorial.empty());
    c.toggleTutorial = false;
    c.encounter = Encounter::Watch;
    CHECK(!early.update(c, .1f).tutorial.empty());

    MissionState s;
    MissionGuide mission;
    Point eye{-1,1.1f,-7}, forward{0,0,-1};
    auto frame = [&](float dt = 0, bool request = false) {
        return mission.update(s, eye, forward, request, dt);
    };
    CHECK(frame().chapter == "引子");
    CHECK(frame(29).help.find("门外") == std::string::npos);
    CHECK(frame(1).help.find("门外") != std::string::npos);
    auto right = frame(0,true);
    CHECK(std::abs(right.angle - 1.5708f) < .001f && std::abs(right.distance-1) < .001f);
    forward = {0,0,1};
    CHECK(frame(4).angle < -1.57f);
    CHECK(frame(1).destination.empty());
    s.open = true;
    CHECK(frame().title.find("穿过") != std::string::npos);
    s.inside = true;
    s.minimum = 10;
    s.missing = "父亲的日记";
    s.item = Target{"日记","卧室",{-1,4.1f,-11}};
    auto growth = frame(0,true);
    CHECK(growth.title.find("0 / 10") != std::string::npos);
    CHECK(std::abs(growth.distance-5) < .001f && std::abs(growth.angle) > 3.14f);
    s.item = Target{"家书","客厅",{0,0,0}};
    CHECK(frame(1).destination == growth.destination);
    s.collected = 10;
    CHECK(frame().destination.empty());
    CHECK(frame().title.find("关键资料") != std::string::npos);
    s.unlocked = true;
    CHECK(frame(0,true).destination.find("楼梯厅入口") != std::string::npos);
    eye = {15,1,-7};
    CHECK(frame().destination.find("下行楼梯") != std::string::npos);
    eye = {16,0,-4};
    CHECK(frame().destination.find("地下室门") != std::string::npos);
    s.entered = s.inBasement = true;
    s.required = 11;
    s.anomaly = "电闸损坏";
    s.step = "breaker/fuse";
    s.detail = "找到保险丝";
    CHECK(frame().title.find("0 / 11") != std::string::npos);
    CHECK(frame(0,true).help == s.detail);
    s.step = "breaker/install";
    CHECK(frame().help != s.detail);
    s.complete = true;
    CHECK(frame(0,true).destination.find("出口") != std::string::npos);
    s.escaped = true;
    CHECK(frame(0,true).destination.empty() && frame().chapter.find("重生") != std::string::npos);
}
