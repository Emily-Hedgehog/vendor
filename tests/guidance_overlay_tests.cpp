#include "haunt_guidance.h"
#include <iostream>

#define CHECK(condition) do { if (!(condition)) { \
    std::cerr << "Line " << __LINE__ << ": " #condition << '\n'; return 1; \
} } while (false)

int main()
{
    using namespace haunt;
    using direction::Encounter;
    EncounterDisplay display;
    Controller ai(1);
    auto frame = [&](bool paused=false, bool status=true, bool choice=false, bool sacrifice=false) {
        return display.update(ai, paused, status, choice, sacrifice);
    };
    CHECK(frame().status.empty());
    ai.chapter = 2;
    ai.state = State::Watch;
    ai.gap = 5.2;
    ai.still = 1.99;
    CHECK(frame().encounter == Encounter::Watch);
    CHECK(frame().status.find("5.2 m") != std::string::npos);
    ai.still = 2;
    CHECK(frame().encounter == Encounter::Photograph);
    CHECK(frame(false,false).status.empty());
    ai.shots = 1;
    ai.now = 10;
    CHECK(frame().encounter == Encounter::Watch);
    ai.now = 10.79;
    CHECK(frame(true).suspended());
    CHECK(frame().encounter == Encounter::Watch);
    ai.now = 10.8;
    CHECK(frame().encounter == Encounter::Again);
    ai.gap = infinity;
    CHECK(frame().encounter == Encounter::None);
    CHECK(frame().status.find("inf") == std::string::npos);
    ai.state = State::Approach;
    CHECK(frame().status.find("靠近") != std::string::npos);
    ai.state = State::Disturb;
    ai.dialogue.display(Cue::Light, ai.now);
    const auto first = frame().subtitle;
    ai.dialogue.alternate = true;
    CHECK(!first.empty() && first != frame().subtitle);
    CHECK(frame(false,true,true).subtitle.find("[Y]") != std::string::npos);
    CHECK(frame(false,true,true,true).subtitle.find("取消") != std::string::npos);

    direction::DirectionSystem guide;
    direction::Context c;
    c.focus = direction::Focus::Door;
    c.toggleTutorial = true;
    guide.update(c,0);
    c.toggleTutorial = false;
    ai.state = State::Chase;
    const auto danger = frame(false,false,true);
    CHECK(danger.danger() && danger.subtitle.empty() && danger.status.empty());
    c.encounter = danger.encounter;
    const auto run = guide.update(c,1);
    CHECK(run.urgent && run.interaction.find("Shift") != std::string::npos);
    CHECK(run.notice.empty() && run.tutorial.empty());
    ai.state = State::Contact;
    const auto paused = frame(true);
    CHECK(paused.suspended() && !paused.death && paused.action.find("[P]") != std::string::npos);
    CHECK(frame().danger() && frame().title != danger.title);

    ai.state = State::Dead;
    ai.outcome = Outcome::Memory;
    const auto memory = frame();
    CHECK(memory.death && memory.suspended() && memory.action.find("[R]") != std::string::npos);
    ai.outcome = Outcome::Retry;
    CHECK(frame().title != memory.title && frame().action == memory.action);
    ai.state = State::Hidden;
    ai.dialogue.dismiss();
    ai.outcome = Outcome::None;
    CHECK(!frame().exclusive() && frame().title.empty());
    ai.state = State::Dead;
    ai.outcome = Outcome::Ending;
    CHECK(frame().action.find("[R]") == std::string::npos);
    CHECK(frame().action.find("[Esc]") != std::string::npos);

    c.encounter = Encounter::None;
    guide.notify("已拾取");
    const auto fadeIn = guide.update(c,.05f);
    CHECK(fadeIn.opacity > 0 && fadeIn.opacity < 1);
    CHECK(guide.update(c,.15f).opacity == 1.f);
    c.encounter = Encounter::Suspended;
    CHECK(guide.update(c,10.f).notice.empty());
    c.encounter = Encounter::None;
    CHECK(guide.update(c,2.6f).notice == "已拾取");
    const auto fadeOut = guide.update(c,.1f);
    CHECK(fadeOut.opacity > 0 && fadeOut.opacity < 1);
    guide.notify("任务更新");
    c.encounter = Encounter::Chase;
    CHECK(guide.update(c,4.f).notice.empty());
    c.encounter = Encounter::None;
    CHECK(guide.update(c,.1f).notice.empty());
    guide.notify("旧检查点");
    guide.notify({});
    CHECK(guide.update(c,.1f).notice.empty());
}
