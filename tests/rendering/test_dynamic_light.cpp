#include <gtest/gtest.h>

#include "qa_support.h"

#include "haunt/controller.h"

#include "../../gameplay/ai/monologue.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

// Dynamic-light logic: haunt::Effects fixture selection and restoration, the
// controller's use of those effects, and the monologue's flashlight-driven cue
// choice. Everything here is headless logic; no lamp pixels are inspected.
namespace {

constexpr const char* kLamp = "CEIL_Fixture_Corridor_B_75";
constexpr const char* kBedroomDoor = "ARCH_Door_Bedroom_35";

using haunt::Controller;
using haunt::Cue;
using haunt::Frame;
using haunt::Outcome;
using haunt::Point;
using haunt::Portal;
using haunt::State;

// Host fake with explicit per-fixture lamps. A light that is absent from the
// map does not exist for haunt::Effects; an existing one can be forced hidden
// or unbacked to exercise the selection rules.
struct World {
    bool blocked = false;
    bool safe = true;
    bool backup = true;
    bool visibleDefault = true;
    bool lightToggleSucceeds = true;
    std::map<std::string, bool> lights;
    std::map<std::string, bool> visibility;
    std::set<std::string> doors;
    int lightToggles = 0;
    int doorToggles = 0;
    std::vector<std::string> toggledLights;

    bool clear(Point, Point) { return !blocked; }
    bool standable(Point) { return true; }
    bool open(const std::string& id) { return doors.count(id) != 0; }
    bool doorSafe(const Portal&) { return safe; }
    bool toggleDoor(const std::string& id)
    {
        if (!doors.erase(id))
            doors.insert(id);
        ++doorToggles;
        return true;
    }
    bool visible(const std::string& id)
    {
        const auto found = visibility.find(id);
        return found == visibility.end() ? visibleDefault : found->second;
    }
    bool backupLight(const std::string&) { return backup; }
    std::optional<bool> light(const std::string& id)
    {
        const auto found = lights.find(id);
        if (found == lights.end())
            return {};
        return found->second;
    }
    bool toggleLight(const std::string& id)
    {
        if (!lightToggleSucceeds)
            return false;
        const auto found = lights.find(id);
        if (found == lights.end())
            return false;
        found->second = !found->second;
        ++lightToggles;
        toggledLights.push_back(id);
        return true;
    }
};

struct Harness {
    Controller controller{123};
    Frame frame{{2, -7}, 2};
    World world;

    Outcome step(double dt, bool shot = false)
    {
        frame.shot = shot;
        return controller.tick(world, frame, dt);
    }
};

// Drives the chapter-2 round to its second Disturb state. The only existing
// fixture is the corridor lamp (initially off), so selection is deterministic:
// at now=4.6 the ghost turns it on for three seconds.
void toDisturbance(Harness& harness)
{
    harness.step(0.0);
    harness.controller.ghost = {9, -7};
    harness.step(2.0, true);
    harness.step(0.8, true);
    harness.step(0.8);
    harness.step(0.0, true);
    harness.step(1.0);
}

spirit::Scene flashlightScene(bool on)
{
    spirit::Scene scene;
    scene.flashlight = on;
    return scene;
}

// Plays the two chapter-opening beats and the first scene-reactive line, which
// leaves the monologue at line index 3 with no pending motif.
void advanceToReactiveState(spirit::Monologue& monologue, bool flashlight)
{
    const spirit::Scene scene = flashlightScene(flashlight);
    EXPECT_TRUE(monologue.update(5.0, scene).has_value());
    EXPECT_TRUE(monologue.update(9.0, scene).has_value());
    EXPECT_TRUE(monologue.update(24.0, scene).has_value());
}

const std::vector<std::string> kLightBank = {
    "别照我。",
    "那束光，还是那么刺眼。",
    "我又看见自己的影子了。",
    "光一亮，我就藏不住了。",
    "那一瞬间，我以为天亮了。",
    "光里全是灰。",
};

const std::vector<std::string> kDarkBank = {
    "黑下来，就没人看得见我了。",
    "灯灭了。我还在。",
    "原来黑夜也有声音。",
    "我还是怕黑。",
    "黑暗里，我又开始数数了。",
    "上一次，也是这样突然暗下来的。",
};

bool inBank(const std::string& text, const std::vector<std::string>& bank)
{
    return std::find(bank.begin(), bank.end(), text) != bank.end();
}

} // namespace

TEST(DynamicLight, EffectsDefaultsAreIdle)
{
    const haunt::Effects effects(7);
    EXPECT_TRUE(effects.ready.empty());
    EXPECT_TRUE(effects.temporary.empty());
    EXPECT_FALSE(effects.expected);
    EXPECT_DOUBLE_EQ(effects.expiry, 0.0);
    EXPECT_DOUBLE_EQ(effects.next, 0.0);
    haunt::Effects first(7);
    haunt::Effects second(7);
    haunt::Effects other(8);
    EXPECT_EQ(first.rng(), second.rng());
    EXPECT_NE(first.rng(), other.rng());
}

TEST(DynamicLight, TouchedExtendsTwoSecondCooldownAndClearsOnlyMatchingTemporary)
{
    haunt::Effects effects(1);
    effects.temporary = "A";
    effects.touched("A", 10.0);
    EXPECT_TRUE(effects.temporary.empty());
    EXPECT_DOUBLE_EQ(effects.ready["A"], 12.0);

    effects.touched("B", 5.0);
    EXPECT_DOUBLE_EQ(effects.ready["B"], 7.0);
    effects.touched("B", 20.0);
    EXPECT_DOUBLE_EQ(effects.ready["B"], 22.0);
    effects.touched("B", 21.0);
    EXPECT_DOUBLE_EQ(effects.ready["B"], 23.0);

    effects.temporary = "C";
    effects.touched("B", 30.0);
    EXPECT_DOUBLE_EQ(effects.ready["B"], 32.0);
    EXPECT_DOUBLE_EQ(effects.ready["A"], 12.0);
    EXPECT_EQ(effects.temporary, "C");
}

TEST(DynamicLight, TriggerFlipsOnlyEligibleVisibleLight)
{
    {
        World world;
        world.lights[kLamp] = false;
        haunt::Effects effects(1);
        EXPECT_EQ(effects.trigger(world, 1, {6, -7}, {3, -7}, 10.0, 15.0), Cue::Light);
        EXPECT_TRUE(world.lights.at(kLamp));
        EXPECT_EQ(effects.temporary, kLamp);
        EXPECT_TRUE(effects.expected);
        EXPECT_DOUBLE_EQ(effects.expiry, 13.0);
        EXPECT_DOUBLE_EQ(effects.ready[kLamp], 30.0);
        EXPECT_DOUBLE_EQ(effects.next, 25.0);
        EXPECT_EQ(world.lightToggles, 1);
        EXPECT_EQ(world.doorToggles, 0);
    }
    {
        World world;
        world.lights[kLamp] = true;
        world.backup = true;
        haunt::Effects effects(1);
        EXPECT_EQ(effects.trigger(world, 1, {6, -7}, {3, -7}, 10.0, 15.0), Cue::Light);
        EXPECT_FALSE(world.lights.at(kLamp));
        EXPECT_EQ(effects.temporary, kLamp);
        EXPECT_FALSE(effects.expected);
        EXPECT_DOUBLE_EQ(effects.expiry, 12.0);
        EXPECT_DOUBLE_EQ(effects.ready[kLamp], 30.0);
        EXPECT_DOUBLE_EQ(effects.next, 25.0);
        EXPECT_EQ(world.lightToggles, 1);
    }
}

TEST(DynamicLight, TriggerSkipsMissingHiddenOrUnbackedLights)
{
    {
        World world;
        haunt::Effects effects(1);
        EXPECT_EQ(effects.trigger(world, 1, {6, -7}, {3, -7}, 0.0, 5.0), Cue::None);
        EXPECT_DOUBLE_EQ(effects.next, 5.0);
        EXPECT_EQ(world.lightToggles, 0);
        EXPECT_TRUE(effects.temporary.empty());
    }
    {
        World world;
        world.lights[kLamp] = true;
        world.visibility[kLamp] = false;
        haunt::Effects effects(1);
        EXPECT_EQ(effects.trigger(world, 1, {6, -7}, {3, -7}, 0.0, 5.0), Cue::None);
        EXPECT_TRUE(world.lights.at(kLamp));
        EXPECT_EQ(world.lightToggles, 0);
        EXPECT_DOUBLE_EQ(effects.next, 5.0);
    }
    {
        World world;
        world.lights[kLamp] = true;
        world.backup = false;
        haunt::Effects effects(1);
        EXPECT_EQ(effects.trigger(world, 1, {6, -7}, {3, -7}, 0.0, 5.0), Cue::None);
        EXPECT_TRUE(world.lights.at(kLamp));
        EXPECT_EQ(world.lightToggles, 0);
        EXPECT_DOUBLE_EQ(effects.next, 5.0);
    }
    {
        World world;
        world.lights[kLamp] = false;
        world.visibility[kLamp] = false;
        haunt::Effects effects(1);
        EXPECT_EQ(effects.trigger(world, 1, {6, -7}, {3, -7}, 0.0, 5.0), Cue::None);
        EXPECT_FALSE(world.lights.at(kLamp));
        EXPECT_EQ(world.lightToggles, 0);
        EXPECT_DOUBLE_EQ(effects.next, 5.0);
    }
}

TEST(DynamicLight, TriggerRequiresSameRoomWithinSixMetersOrOpenPortal)
{
    {
        World world;
        world.lights[kLamp] = false;
        haunt::Effects effects(1);
        EXPECT_EQ(effects.trigger(world, 1, {1.6, -7}, {3, -7}, 0.0, 15.0), Cue::Light);
        EXPECT_TRUE(world.lights.at(kLamp));
        EXPECT_EQ(effects.temporary, kLamp);
    }
    {
        World world;
        world.lights[kLamp] = false;
        haunt::Effects effects(1);
        EXPECT_EQ(effects.trigger(world, 1, {13.9, -7}, {3, -7}, 0.0, 15.0), Cue::None);
        EXPECT_FALSE(world.lights.at(kLamp));
        EXPECT_TRUE(effects.temporary.empty());
        EXPECT_EQ(world.lightToggles, 0);
    }
    {
        World world;
        world.lights[kLamp] = false;
        haunt::Effects effects(1);
        EXPECT_EQ(effects.trigger(world, 1, {4, -5}, {3, -7}, 0.0, 15.0), Cue::None);
        EXPECT_TRUE(effects.temporary.empty());
        world.doors.insert("ARCH_Door_Living_33");
        EXPECT_EQ(effects.trigger(world, 1, {4, -5}, {3, -7}, 0.0, 15.0), Cue::Light);
        EXPECT_TRUE(world.lights.at(kLamp));
        EXPECT_EQ(effects.temporary, kLamp);
    }
}

TEST(DynamicLight, FixtureCooldownBlocksRetriggerUntilTwentySeconds)
{
    World world;
    world.lights[kLamp] = false;
    haunt::Effects effects(1);

    EXPECT_EQ(effects.trigger(world, 1, {6, -7}, {3, -7}, 0.0, 15.0), Cue::Light);
    EXPECT_TRUE(world.lights.at(kLamp));
    EXPECT_DOUBLE_EQ(effects.ready[kLamp], 20.0);
    EXPECT_DOUBLE_EQ(effects.expiry, 3.0);
    effects.restore(world);
    EXPECT_FALSE(world.lights.at(kLamp));
    EXPECT_TRUE(effects.temporary.empty());
    EXPECT_EQ(world.lightToggles, 2);

    EXPECT_EQ(effects.trigger(world, 1, {6, -7}, {3, -7}, 12.0, 15.0), Cue::None);
    EXPECT_FALSE(world.lights.at(kLamp));
    EXPECT_EQ(world.lightToggles, 2);
    EXPECT_TRUE(effects.temporary.empty());
    EXPECT_DOUBLE_EQ(effects.next, 27.0);
    EXPECT_DOUBLE_EQ(effects.ready[kLamp], 20.0);

    EXPECT_EQ(effects.trigger(world, 1, {6, -7}, {3, -7}, 20.0, 15.0), Cue::Light);
    EXPECT_TRUE(world.lights.at(kLamp));
    EXPECT_DOUBLE_EQ(effects.ready[kLamp], 40.0);
    EXPECT_DOUBLE_EQ(effects.next, 35.0);
    EXPECT_DOUBLE_EQ(effects.expiry, 23.0);
    EXPECT_EQ(world.lightToggles, 3);
}

TEST(DynamicLight, TriggerTogglesDoorFromCorridorSideWithThirtySecondCooldown)
{
    World world;
    haunt::Effects effects(1);
    const Point player{4.5, -7};
    const Point ghost{12, -3};

    EXPECT_EQ(effects.trigger(world, 2, player, ghost, 10.0, 10.0), Cue::Door);
    EXPECT_EQ(world.doors.count(kBedroomDoor), 1u);
    EXPECT_EQ(world.doorToggles, 1);
    EXPECT_EQ(world.lightToggles, 0);
    EXPECT_TRUE(effects.temporary.empty());
    EXPECT_DOUBLE_EQ(effects.ready[kBedroomDoor], 40.0);
    EXPECT_DOUBLE_EQ(effects.next, 20.0);
    EXPECT_DOUBLE_EQ(effects.expiry, 0.0);

    EXPECT_EQ(effects.trigger(world, 2, player, ghost, 41.0, 10.0), Cue::Door);
    EXPECT_TRUE(world.doors.empty());
    EXPECT_EQ(world.doorToggles, 2);
    EXPECT_DOUBLE_EQ(effects.ready[kBedroomDoor], 71.0);
    EXPECT_DOUBLE_EQ(effects.next, 51.0);
    EXPECT_EQ(world.doorToggles, 2);
}

TEST(DynamicLight, TriggerSkipsDoorsWhenUnsafeOccupiedOrBlocked)
{
    {
        World world;
        world.safe = false;
        haunt::Effects effects(1);
        EXPECT_EQ(effects.trigger(world, 2, {4.5, -7}, {12, -3}, 0.0, 10.0), Cue::None);
        EXPECT_TRUE(world.doors.empty());
        EXPECT_EQ(world.doorToggles, 0);
        EXPECT_DOUBLE_EQ(effects.ready[kBedroomDoor], 0.0);
        EXPECT_DOUBLE_EQ(effects.next, 10.0);
    }
    {
        World world;
        haunt::Effects effects(1);
        EXPECT_EQ(effects.trigger(world, 2, {8.6, -7.2}, {12, -3}, 0.0, 10.0), Cue::None);
        EXPECT_TRUE(world.doors.empty());
        EXPECT_EQ(world.doorToggles, 0);
        EXPECT_DOUBLE_EQ(effects.ready[kBedroomDoor], 0.0);
    }
    {
        World world;
        haunt::Effects effects(1);
        EXPECT_EQ(effects.trigger(world, 2, {6, -7.2}, {12, -3}, 0.0, 10.0), Cue::None);
        EXPECT_TRUE(world.doors.empty());
        EXPECT_EQ(world.doorToggles, 0);
        EXPECT_DOUBLE_EQ(effects.ready[kBedroomDoor], 0.0);
    }
    {
        World world;
        world.blocked = true;
        haunt::Effects effects(1);
        EXPECT_EQ(effects.trigger(world, 2, {4.5, -7}, {12, -3}, 0.0, 10.0), Cue::None);
        EXPECT_TRUE(world.doors.empty());
        EXPECT_EQ(world.doorToggles, 0);
        EXPECT_DOUBLE_EQ(effects.ready[kBedroomDoor], 0.0);
    }
}

TEST(DynamicLight, RestoreRevertsTemporaryLightAndLeavesPlayerOverrideAlone)
{
    World world;
    world.lights[kLamp] = false;
    haunt::Effects effects(1);

    ASSERT_EQ(effects.trigger(world, 1, {6, -7}, {3, -7}, 0.0, 15.0), Cue::Light);
    ASSERT_TRUE(world.lights.at(kLamp));
    effects.restore(world);
    EXPECT_FALSE(world.lights.at(kLamp));
    EXPECT_TRUE(effects.temporary.empty());
    EXPECT_EQ(world.lightToggles, 2);
    EXPECT_DOUBLE_EQ(effects.ready[kLamp], 20.0);

    ASSERT_EQ(effects.trigger(world, 1, {6, -7}, {3, -7}, 21.0, 15.0), Cue::Light);
    ASSERT_TRUE(world.lights.at(kLamp));
    EXPECT_DOUBLE_EQ(effects.ready[kLamp], 41.0);
    ASSERT_TRUE(world.toggleLight(kLamp));
    EXPECT_FALSE(world.lights.at(kLamp));
    EXPECT_EQ(world.lightToggles, 4);

    effects.restore(world);
    EXPECT_FALSE(world.lights.at(kLamp));
    EXPECT_EQ(world.lightToggles, 4);
    EXPECT_TRUE(effects.temporary.empty());
    EXPECT_DOUBLE_EQ(effects.ready[kLamp], 41.0);

    effects.restore(world);
    EXPECT_EQ(world.lightToggles, 4);
    EXPECT_FALSE(world.lights.at(kLamp));
}

TEST(DynamicLight, TouchedOnTemporaryLightCancelsGhostRestore)
{
    World world;
    world.lights[kLamp] = false;
    haunt::Effects effects(1);

    ASSERT_EQ(effects.trigger(world, 1, {6, -7}, {3, -7}, 0.0, 10.0), Cue::Light);
    ASSERT_EQ(effects.temporary, kLamp);
    ASSERT_TRUE(world.lights.at(kLamp));
    effects.touched(kLamp, 5.0);
    EXPECT_TRUE(effects.temporary.empty());
    EXPECT_DOUBLE_EQ(effects.ready[kLamp], 20.0);

    effects.restore(world);
    EXPECT_TRUE(world.lights.at(kLamp));
    EXPECT_EQ(world.lightToggles, 1);

    EXPECT_EQ(effects.trigger(world, 1, {6, -7}, {3, -7}, 19.0, 10.0), Cue::None);
    EXPECT_TRUE(world.lights.at(kLamp));
    EXPECT_EQ(world.lightToggles, 1);
    EXPECT_DOUBLE_EQ(effects.next, 29.0);

    EXPECT_EQ(effects.trigger(world, 1, {6, -7}, {3, -7}, 20.0, 10.0), Cue::Light);
    EXPECT_FALSE(world.lights.at(kLamp));
    EXPECT_EQ(world.lightToggles, 2);
    EXPECT_EQ(effects.temporary, kLamp);
    EXPECT_FALSE(effects.expected);
    EXPECT_DOUBLE_EQ(effects.expiry, 22.0);
    EXPECT_DOUBLE_EQ(effects.ready[kLamp], 40.0);
    EXPECT_DOUBLE_EQ(effects.next, 30.0);
}

TEST(DynamicLight, ControllerDisturbanceTriggersLightThroughEffects)
{
    Harness harness;
    harness.world.lights[kLamp] = false;
    toDisturbance(harness);

    EXPECT_EQ(harness.controller.state, State::Disturb);
    EXPECT_EQ(harness.controller.chapter, 2);
    EXPECT_DOUBLE_EQ(harness.controller.now, 4.6);
    EXPECT_EQ(harness.world.lightToggles, 1);
    ASSERT_EQ(harness.world.toggledLights.size(), 1u);
    EXPECT_EQ(harness.world.toggledLights[0], kLamp);
    EXPECT_TRUE(harness.world.lights.at(kLamp));
    EXPECT_EQ(harness.controller.effects.temporary, kLamp);
    EXPECT_TRUE(harness.controller.effects.expected);
    EXPECT_DOUBLE_EQ(harness.controller.effects.expiry, 7.6);
    EXPECT_DOUBLE_EQ(harness.controller.effects.ready[kLamp], 24.6);
    EXPECT_DOUBLE_EQ(harness.controller.effects.next, 14.6);
    EXPECT_EQ(harness.world.doorToggles, 0);
}

TEST(DynamicLight, ControllerRestoresLampAfterEffectExpiry)
{
    Harness harness;
    harness.world.lights[kLamp] = false;
    toDisturbance(harness);
    ASSERT_EQ(harness.controller.effects.temporary, kLamp);
    ASSERT_TRUE(harness.world.lights.at(kLamp));

    harness.step(1.01, true);
    EXPECT_EQ(harness.controller.state, State::Watch);
    EXPECT_DOUBLE_EQ(harness.controller.now, 5.61);
    EXPECT_TRUE(harness.world.lights.at(kLamp));
    EXPECT_EQ(harness.world.lightToggles, 1);

    harness.step(1.0);
    EXPECT_DOUBLE_EQ(harness.controller.now, 6.61);
    EXPECT_EQ(harness.controller.effects.temporary, kLamp);
    EXPECT_TRUE(harness.world.lights.at(kLamp));
    EXPECT_EQ(harness.world.lightToggles, 1);

    harness.step(1.0);
    EXPECT_DOUBLE_EQ(harness.controller.now, 7.61);
    EXPECT_TRUE(harness.controller.effects.temporary.empty());
    EXPECT_FALSE(harness.world.lights.at(kLamp));
    EXPECT_EQ(harness.world.lightToggles, 2);
    EXPECT_EQ(harness.controller.state, State::Watch);
    EXPECT_DOUBLE_EQ(harness.controller.effects.ready[kLamp], 24.6);
    EXPECT_EQ(harness.controller.dialogue.visible, Cue::None);
}

TEST(DynamicLight, ControllerRestoresLampWhenSafeFlagHidesGhost)
{
    Harness harness;
    harness.world.lights[kLamp] = false;
    toDisturbance(harness);
    ASSERT_EQ(harness.controller.effects.temporary, kLamp);
    ASSERT_TRUE(harness.world.lights.at(kLamp));

    harness.frame.safe = true;
    harness.step(0.1, true);
    EXPECT_EQ(harness.controller.state, State::Hidden);
    EXPECT_DOUBLE_EQ(harness.controller.gap, haunt::infinity);
    EXPECT_EQ(harness.controller.shots, 0);
    EXPECT_FALSE(harness.controller.alert);
    EXPECT_TRUE(harness.controller.effects.temporary.empty());
    EXPECT_FALSE(harness.world.lights.at(kLamp));
    EXPECT_EQ(harness.world.lightToggles, 2);
    EXPECT_DOUBLE_EQ(harness.controller.effects.expiry, 7.6);
    EXPECT_DOUBLE_EQ(harness.controller.effects.ready[kLamp], 24.6);
}

TEST(DynamicLight, MonologueUsesLightMotifForSustainedFlashlightOn)
{
    spirit::Monologue monologue;
    advanceToReactiveState(monologue, false);
    const spirit::Scene on = flashlightScene(true);

    EXPECT_FALSE(monologue.update(0.1, on).has_value());
    EXPECT_FALSE(monologue.update(0.8, on).has_value());
    const auto line = monologue.update(9.0, on);
    ASSERT_TRUE(line.has_value());
    EXPECT_EQ(line->chapter, spirit::Chapter::Memories);
    EXPECT_FALSE(line->generated);
    EXPECT_TRUE(inBank(line->text, kLightBank));
    EXPECT_FALSE(inBank(line->text, kDarkBank));
}

TEST(DynamicLight, MonologueUsesDarkMotifForSustainedFlashlightOff)
{
    spirit::Monologue monologue;
    advanceToReactiveState(monologue, true);
    const spirit::Scene off = flashlightScene(false);

    EXPECT_FALSE(monologue.update(0.1, off).has_value());
    EXPECT_FALSE(monologue.update(0.8, off).has_value());
    const auto line = monologue.update(9.0, off);
    ASSERT_TRUE(line.has_value());
    EXPECT_EQ(line->chapter, spirit::Chapter::Memories);
    EXPECT_FALSE(line->generated);
    EXPECT_TRUE(inBank(line->text, kDarkBank));
    EXPECT_FALSE(inBank(line->text, kLightBank));
}

TEST(DynamicLight, MonologueIgnoresFlickerAndKeepsQueuedCue)
{
    {
        spirit::Monologue monologue;
        advanceToReactiveState(monologue, false);
        EXPECT_FALSE(monologue.update(0.5, flashlightScene(true)).has_value());
        EXPECT_FALSE(monologue.update(0.5, flashlightScene(false)).has_value());
        EXPECT_FALSE(monologue.update(0.7, flashlightScene(false)).has_value());
        EXPECT_FALSE(monologue.update(0.8, flashlightScene(false)).has_value());
        const auto line = monologue.update(9.0, flashlightScene(false));
        ASSERT_TRUE(line.has_value());
        EXPECT_TRUE(inBank(line->text, kDarkBank));
        EXPECT_FALSE(inBank(line->text, kLightBank));
    }
    {
        spirit::Monologue monologue;
        advanceToReactiveState(monologue, false);
        EXPECT_FALSE(monologue.update(0.1, flashlightScene(true)).has_value());
        EXPECT_FALSE(monologue.update(0.8, flashlightScene(true)).has_value());
        EXPECT_FALSE(monologue.update(0.1, flashlightScene(false)).has_value());
        EXPECT_FALSE(monologue.update(0.9, flashlightScene(false)).has_value());
        const auto line = monologue.update(8.0, flashlightScene(false));
        ASSERT_TRUE(line.has_value());
        EXPECT_TRUE(inBank(line->text, kLightBank));
        EXPECT_FALSE(inBank(line->text, kDarkBank));
    }
}

TEST(DynamicLight, MonologueResetClearsFlashlightStateAndRestartsChapter)
{
    spirit::Monologue monologue;
    advanceToReactiveState(monologue, false);
    ASSERT_FALSE(monologue.update(0.1, flashlightScene(true)).has_value());
    ASSERT_FALSE(monologue.update(0.8, flashlightScene(true)).has_value());

    monologue.reset(spirit::Chapter::Sealed);
    const auto first = monologue.update(5.0, flashlightScene(true));
    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(first->chapter, spirit::Chapter::Sealed);
    EXPECT_EQ(first->text, "别开那扇门。");
    EXPECT_FALSE(first->generated);
    EXPECT_FALSE(inBank(first->text, kLightBank));

    const auto second = monologue.update(9.0, flashlightScene(true));
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(second->chapter, spirit::Chapter::Sealed);
    EXPECT_EQ(second->text, "我恨你。那一晚，我一直醒着。");
    EXPECT_FALSE(inBank(second->text, kDarkBank));
}

TEST(DynamicLight, BLOCKED_ThirtySecondLightCountdownIsNotExposed)
{
    GTEST_SKIP() << "BLOCKED: haunt::Effects exposes only per-fixture ready times and a "
                    "short temporary expiry. There is no 30-second light countdown API in "
                    "the code under test, so none is simulated here.";
}

TEST(DynamicLight, BLOCKED_FinalBlackoutTransitionIsNotExposed)
{
    GTEST_SKIP() << "BLOCKED: no final-blackout state or transition exists in haunt::Effects "
                    "or haunt::Controller. Verifying it requires the engine lighting flow, "
                    "which this headless suite cannot run.";
}

TEST(DynamicLight, BLOCKED_RealLampVisualStateAndShadowCadence)
{
    GTEST_SKIP() << "BLOCKED: lamp brightness, flicker visuals and shadow cadence require a "
                    "real GL context. These tests assert logical on/off flags only.";
}
