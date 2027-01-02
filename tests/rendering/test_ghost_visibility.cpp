#include <gtest/gtest.h>

#include "qa_support.h"

#include "haunt/controller.h"

#include <cmath>
#include <optional>
#include <set>
#include <string>

// Logical ghost visibility and state machine tests. The world below supplies only
// host queries (standable, clear, doors, lights). There is no renderer here, so
// nothing in this file claims to observe sprite alpha, occlusion or the ghost art.
namespace {

using haunt::Controller;
using haunt::Cue;
using haunt::Frame;
using haunt::Outcome;
using haunt::Point;
using haunt::Portal;
using haunt::State;

// Minimal deterministic host: every room is clear unless blocked, only the
// single global lamp state exists, and doors are a plain set. All values are
// either true-false or exact geometry, so every tick is deterministic.
struct World {
    bool blocked = false;
    bool spawn = true;
    bool safe = true;
    bool lit = false;
    bool lamps = true;
    bool backup = true;
    bool nearOnly = false;
    std::set<std::string> doors;
    int lightToggles = 0;
    int doorToggles = 0;

    bool clear(Point, Point) { return !blocked; }
    bool standable(Point p) { return spawn && (!nearOnly || p.x == 2); }
    bool open(const std::string& id) { return doors.count(id) != 0; }
    bool doorSafe(const Portal&) { return safe; }
    bool toggleDoor(const std::string& id)
    {
        if (!doors.erase(id))
            doors.insert(id);
        ++doorToggles;
        return true;
    }
    bool visible(const std::string&) { return lamps; }
    bool backupLight(const std::string&) { return backup; }
    std::optional<bool> light(const std::string&) { return lit; }
    bool toggleLight(const std::string&)
    {
        ++lightToggles;
        lit = !lit;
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

// Two accepted photos in chapter 2 with the ghost deliberately placed at 7 m.
// Verified values: first photo at now=2.0, second at now=2.8 -> Approach.
void twoShots(Harness& harness)
{
    harness.controller.ghost = {9, -7};
    harness.step(2.0, true);
    harness.step(0.8, true);
}

// Places the ghost 0.5 m away while approaching; after the chase grace second
// the controller moves to Contact. Entered timestamps: Contact at now=3.8.
void toContact(Harness& harness)
{
    twoShots(harness);
    harness.controller.ghost = {2.5, -7};
    harness.step(0.0);
    harness.step(0.99);
    harness.step(0.01);
}

} // namespace

TEST(GhostVisibility, InitialControllerStateIsHiddenAndDormant)
{
    Controller controller{7};
    EXPECT_EQ(controller.state, State::Hidden);
    EXPECT_EQ(controller.outcome, Outcome::None);
    EXPECT_EQ(controller.chapter, 0);
    EXPECT_EQ(controller.shots, 0);
    EXPECT_EQ(controller.completed, 0);
    EXPECT_DOUBLE_EQ(controller.remaining, 0.0);
    EXPECT_DOUBLE_EQ(controller.gap, haunt::infinity);
    EXPECT_DOUBLE_EQ(controller.still, 0.0);
    EXPECT_DOUBLE_EQ(controller.now, 0.0);
    EXPECT_FALSE(controller.alert);
    EXPECT_TRUE(controller.effects.ready.empty());
    EXPECT_TRUE(controller.effects.temporary.empty());
    EXPECT_STREQ(haunt::label(State::Hidden), "Dormant");
    EXPECT_STREQ(haunt::label(State::Watch), "Watching");
    EXPECT_STREQ(haunt::label(State::Approach), "Closing in");
    EXPECT_STREQ(haunt::label(State::Disturb), "Disturbance");
    EXPECT_STREQ(haunt::label(State::Chase), "RUN!");
    EXPECT_STREQ(haunt::label(State::Contact), "Contact!");
    EXPECT_STREQ(haunt::label(State::Dead), "Dead");
}

TEST(GhostVisibility, ChapterSwitchHidesGhostAndClearsRound)
{
    Harness harness;
    harness.step(0.0);
    ASSERT_EQ(harness.controller.state, State::Watch);
    ASSERT_DOUBLE_EQ(harness.controller.gap, 5.5);
    harness.step(2.0, true);
    ASSERT_EQ(harness.controller.shots, 1);

    harness.frame.chapter = 1;
    EXPECT_EQ(harness.step(0.0), Outcome::None);
    EXPECT_EQ(harness.controller.state, State::Hidden);
    EXPECT_EQ(harness.controller.chapter, 1);
    EXPECT_EQ(harness.controller.shots, 0);
    EXPECT_EQ(harness.controller.completed, 0);
    EXPECT_DOUBLE_EQ(harness.controller.remaining, 0.0);
    EXPECT_DOUBLE_EQ(harness.controller.gap, haunt::infinity);
    EXPECT_FALSE(harness.controller.alert);
    EXPECT_TRUE(harness.controller.effects.temporary.empty());

    harness.step(0.0);
    EXPECT_EQ(harness.controller.state, State::Watch);
    EXPECT_DOUBLE_EQ(harness.controller.gap, 5.5);
    EXPECT_DOUBLE_EQ(harness.controller.ghost.x, 7.5);
    EXPECT_DOUBLE_EQ(harness.controller.ghost.z, -7.0);
}

TEST(GhostVisibility, OutOfRangeChapterStaysHidden)
{
    Harness harness;
    harness.frame.chapter = 0;
    harness.step(0.0);
    EXPECT_EQ(harness.controller.state, State::Hidden);
    EXPECT_EQ(harness.controller.chapter, 0);
    EXPECT_DOUBLE_EQ(harness.controller.gap, haunt::infinity);

    harness.frame.chapter = 4;
    harness.step(0.5);
    EXPECT_EQ(harness.controller.state, State::Hidden);
    EXPECT_EQ(harness.controller.chapter, 4);
    EXPECT_DOUBLE_EQ(harness.controller.gap, haunt::infinity);
    EXPECT_DOUBLE_EQ(harness.controller.now, 0.5);

    harness.frame.chapter = -1;
    harness.step(0.5);
    EXPECT_EQ(harness.controller.state, State::Hidden);
    EXPECT_EQ(harness.controller.chapter, -1);
    EXPECT_EQ(harness.controller.shots, 0);
    EXPECT_EQ(harness.controller.outcome, Outcome::None);
}

TEST(GhostVisibility, PlayerOutsideAllowedRoomStaysHidden)
{
    Harness harness;
    harness.frame.player = {20, -7};
    harness.step(0.0);
    EXPECT_EQ(harness.controller.state, State::Hidden);
    EXPECT_DOUBLE_EQ(harness.controller.gap, haunt::infinity);

    harness.step(5.0);
    EXPECT_EQ(harness.controller.state, State::Hidden);
    EXPECT_DOUBLE_EQ(harness.controller.gap, haunt::infinity);

    harness.frame.player = {5, -7};
    harness.step(0.1);
    ASSERT_EQ(harness.controller.state, State::Watch);
    EXPECT_DOUBLE_EQ(harness.controller.gap, 7.0);
    EXPECT_DOUBLE_EQ(harness.controller.ghost.x, 12.0);
    EXPECT_DOUBLE_EQ(harness.controller.ghost.z, -7.0);
    EXPECT_EQ(harness.controller.shots, 0);
}

TEST(GhostVisibility, SafeFlagHidesGhostAndReentryRecovers)
{
    Harness harness;
    harness.step(0.0);
    ASSERT_EQ(harness.controller.state, State::Watch);
    harness.frame.safe = true;
    harness.step(0.1);
    EXPECT_EQ(harness.controller.state, State::Hidden);
    EXPECT_DOUBLE_EQ(harness.controller.gap, haunt::infinity);
    EXPECT_EQ(harness.controller.shots, 0);
    EXPECT_EQ(harness.controller.completed, 0);
    EXPECT_FALSE(harness.controller.alert);
    EXPECT_DOUBLE_EQ(harness.controller.still, 0.0);
    EXPECT_DOUBLE_EQ(harness.controller.now, 0.1);

    harness.frame.safe = false;
    harness.step(0.1);
    ASSERT_EQ(harness.controller.state, State::Watch);
    EXPECT_DOUBLE_EQ(harness.controller.gap, 5.5);
    EXPECT_DOUBLE_EQ(harness.controller.ghost.x, 7.5);
}

TEST(GhostVisibility, SpawnRequiresStandableAnchorAtLeastFourMetersAway)
{
    Harness harness;
    harness.frame.player = {3, -7};
    harness.world.nearOnly = true;
    harness.step(0.0);
    EXPECT_EQ(harness.controller.state, State::Hidden);
    EXPECT_DOUBLE_EQ(harness.controller.gap, haunt::infinity);

    harness.world.nearOnly = false;
    harness.step(0.99);
    EXPECT_EQ(harness.controller.state, State::Hidden);
    EXPECT_DOUBLE_EQ(harness.controller.gap, haunt::infinity);

    harness.step(0.01);
    ASSERT_EQ(harness.controller.state, State::Watch);
    EXPECT_DOUBLE_EQ(harness.controller.ghost.x, 7.5);
    EXPECT_DOUBLE_EQ(harness.controller.ghost.z, -7.0);
    EXPECT_DOUBLE_EQ(harness.controller.gap, 4.5);
    EXPECT_GE(harness.controller.gap, 4.0);
}

TEST(GhostVisibility, HiddenEntersWatchWithinSenseRange)
{
    Harness harness;
    harness.step(0.0);
    ASSERT_EQ(harness.controller.state, State::Watch);
    EXPECT_DOUBLE_EQ(harness.controller.gap, 5.5);
    EXPECT_DOUBLE_EQ(harness.controller.ghost.x, 7.5);
    EXPECT_FALSE(harness.controller.alert);
    EXPECT_EQ(harness.controller.shots, 0);
    EXPECT_EQ(harness.controller.completed, 0);

    harness.step(4.0);
    EXPECT_EQ(harness.controller.state, State::Watch);
    EXPECT_DOUBLE_EQ(harness.controller.gap, 5.5);
    EXPECT_DOUBLE_EQ(harness.controller.still, 4.0);
    EXPECT_EQ(harness.controller.shots, 0);
}

TEST(GhostVisibility, HiddenStaysHiddenBeyondSenseWithoutShot)
{
    Harness harness;
    harness.frame.player = {16.5, -7};
    harness.world.nearOnly = true;
    harness.world.doors.insert("ARCH_Door_HallDoor_38");
    harness.step(0.0);
    ASSERT_EQ(harness.controller.state, State::Hidden);
    EXPECT_DOUBLE_EQ(harness.controller.gap, 14.5);
    EXPECT_DOUBLE_EQ(harness.controller.ghost.x, 2.0);
    EXPECT_EQ(harness.controller.shots, 0);

    harness.step(2.0);
    EXPECT_EQ(harness.controller.state, State::Hidden);
    EXPECT_DOUBLE_EQ(harness.controller.gap, 14.5);
    EXPECT_EQ(harness.controller.shots, 0);
    EXPECT_FALSE(harness.controller.alert);
}

TEST(GhostVisibility, ShotWakesHiddenGhostBeyondSenseRange)
{
    Harness harness;
    harness.frame.player = {16.5, -7};
    harness.world.nearOnly = true;
    harness.world.doors.insert("ARCH_Door_HallDoor_38");
    harness.step(0.0);
    harness.step(2.0);
    ASSERT_EQ(harness.controller.state, State::Hidden);
    ASSERT_DOUBLE_EQ(harness.controller.gap, 14.5);

    harness.step(2.0, true);
    EXPECT_EQ(harness.controller.state, State::Watch);
    EXPECT_EQ(harness.controller.shots, 1);
    EXPECT_FALSE(harness.controller.alert);
    EXPECT_DOUBLE_EQ(harness.controller.gap, 14.5);
    EXPECT_DOUBLE_EQ(harness.controller.still, 4.0);
    EXPECT_EQ(harness.controller.dialogue.visible, Cue::Photo);
}

TEST(GhostVisibility, FirstShotRequiresStandstillWaitAndDebounce)
{
    Harness harness;
    harness.step(0.0);
    ASSERT_EQ(harness.controller.state, State::Watch);

    harness.step(1.99, true);
    EXPECT_EQ(harness.controller.shots, 0);
    EXPECT_EQ(harness.controller.state, State::Watch);
    EXPECT_EQ(harness.controller.dialogue.visible, Cue::None);

    harness.step(0.01, true);
    EXPECT_EQ(harness.controller.shots, 1);
    EXPECT_FALSE(harness.controller.alert);
    EXPECT_EQ(harness.controller.state, State::Watch);
    EXPECT_EQ(harness.controller.dialogue.visible, Cue::Photo);

    harness.step(0.79, true);
    EXPECT_EQ(harness.controller.shots, 1);
    EXPECT_FALSE(harness.controller.alert);
    EXPECT_EQ(harness.controller.state, State::Watch);

    harness.step(0.01, true);
    EXPECT_EQ(harness.controller.shots, 2);
    EXPECT_TRUE(harness.controller.alert);
    EXPECT_EQ(harness.controller.state, State::Approach);
    EXPECT_NEAR(harness.controller.remaining, 1.1, 1e-6);
    EXPECT_NEAR(harness.controller.gap, 5.5, 1e-6);
}

TEST(GhostVisibility, SecondShotAlertsAndStartsApproachWithRuleStride)
{
    Harness harness;
    harness.step(0.0);
    harness.controller.ghost = {9, -7};
    harness.step(2.0, true);
    EXPECT_EQ(harness.controller.shots, 1);
    EXPECT_FALSE(harness.controller.alert);
    EXPECT_EQ(harness.controller.state, State::Watch);
    EXPECT_EQ(harness.controller.dialogue.visible, Cue::Photo);
    EXPECT_NEAR(harness.controller.gap, 7.0, 1e-6);

    harness.step(0.8, true);
    EXPECT_EQ(harness.controller.shots, 2);
    EXPECT_TRUE(harness.controller.alert);
    EXPECT_EQ(harness.controller.state, State::Approach);
    EXPECT_NEAR(harness.controller.remaining, 1.1, 1e-6);
    EXPECT_NEAR(harness.controller.gap, 7.0, 1e-6);
    // Entering Approach dismisses the previously displayed cue.
    EXPECT_EQ(harness.controller.dialogue.visible, Cue::None);
}

TEST(GhostVisibility, MovementClearsShotRoundAndStopsApproach)
{
    Harness harness;
    harness.step(0.0);
    harness.step(1.99, true);
    harness.step(0.01, true);
    harness.step(0.79, true);
    harness.step(0.01, true);
    ASSERT_EQ(harness.controller.state, State::Approach);
    ASSERT_EQ(harness.controller.shots, 2);

    harness.step(0.25, true);
    EXPECT_EQ(harness.controller.state, State::Approach);
    EXPECT_EQ(harness.controller.shots, 2);
    EXPECT_NEAR(harness.controller.gap, 5.1, 1e-6);
    EXPECT_NEAR(harness.controller.ghost.x, 7.1, 1e-6);
    EXPECT_NEAR(harness.controller.remaining, 0.7, 1e-6);

    harness.frame.player.x += 0.26;
    harness.step(0.01, true);
    EXPECT_EQ(harness.controller.state, State::Watch);
    EXPECT_EQ(harness.controller.shots, 0);
    EXPECT_EQ(harness.controller.completed, 0);
    EXPECT_DOUBLE_EQ(harness.controller.remaining, 0.0);
    EXPECT_DOUBLE_EQ(harness.controller.still, 0.0);
    EXPECT_TRUE(harness.controller.alert);
    EXPECT_NEAR(harness.controller.gap, 4.84, 1e-6);
    EXPECT_NEAR(harness.controller.ghost.x, 7.1, 1e-6);
}

TEST(GhostVisibility, SecondApproachRoundEntersDisturbanceAndTriggersEffect)
{
    Harness harness;
    harness.step(0.0);
    harness.controller.ghost = {9, -7};
    harness.step(2.0, true);
    harness.step(0.8, true);
    ASSERT_EQ(harness.controller.state, State::Approach);

    harness.step(0.8);
    EXPECT_EQ(harness.controller.state, State::Watch);
    EXPECT_EQ(harness.controller.completed, 1);
    EXPECT_EQ(harness.controller.shots, 2);
    EXPECT_NEAR(harness.controller.gap, 5.9, 1e-6);

    harness.step(0.0, true);
    EXPECT_EQ(harness.controller.state, State::Approach);
    EXPECT_EQ(harness.controller.shots, 3);
    EXPECT_NEAR(harness.controller.remaining, 1.375, 1e-6);

    harness.step(1.0);
    EXPECT_EQ(harness.controller.state, State::Disturb);
    EXPECT_EQ(harness.controller.chapter, 2);
    EXPECT_EQ(harness.controller.completed, 0);
    EXPECT_NEAR(harness.controller.gap, 4.525, 1e-6);
    EXPECT_TRUE(harness.world.lit);
    EXPECT_EQ(harness.world.lightToggles, 1);
    EXPECT_EQ(harness.controller.effects.temporary, "CEIL_Fixture_Corridor_B_75");
    EXPECT_TRUE(harness.controller.effects.expected);
    EXPECT_DOUBLE_EQ(harness.controller.effects.expiry, harness.controller.now + 3.0);
    EXPECT_DOUBLE_EQ(harness.controller.effects.next, harness.controller.now + 10.0);
    EXPECT_EQ(harness.controller.dialogue.played.count(Cue::Light), 0u);

    harness.step(1.01, true);
    EXPECT_EQ(harness.controller.state, State::Watch);
    EXPECT_EQ(harness.controller.shots, 3);
    EXPECT_TRUE(harness.world.lit);
    EXPECT_EQ(harness.controller.effects.temporary, "CEIL_Fixture_Corridor_B_75");
}

TEST(GhostVisibility, AlertAndRadiusGateChaseAtFourMeters)
{
    {
        Harness harness;
        harness.frame.chapter = 3;
        harness.frame.player = {11, -6.6};
        harness.step(0.0);
        EXPECT_EQ(harness.controller.state, State::Watch);
        harness.step(0.0);
        ASSERT_EQ(harness.controller.state, State::Watch);
        ASSERT_DOUBLE_EQ(harness.controller.gap, 5.5);
        EXPECT_DOUBLE_EQ(harness.controller.ghost.x, 16.5);
        harness.step(1.5, true);
        EXPECT_EQ(harness.controller.shots, 1);
        EXPECT_FALSE(harness.controller.alert);
        harness.step(0.8, true);
        ASSERT_EQ(harness.controller.state, State::Approach);
        ASSERT_TRUE(harness.controller.alert);

        harness.frame.player.x = 12.5;
        harness.step(1.0);
        EXPECT_EQ(harness.controller.state, State::Chase);
        EXPECT_TRUE(harness.controller.alert);
        EXPECT_DOUBLE_EQ(harness.controller.gap, 4.0);
        EXPECT_EQ(harness.world.lightToggles, 0);
    }
    {
        Harness harness;
        harness.frame.chapter = 3;
        harness.frame.player = {11, -6.6};
        harness.step(0.0);
        harness.step(0.0);
        harness.step(1.5, true);
        harness.step(0.8, true);
        ASSERT_EQ(harness.controller.state, State::Approach);
        ASSERT_TRUE(harness.controller.alert);

        harness.frame.player.x = 12.4;
        harness.step(1.0);
        EXPECT_EQ(harness.controller.state, State::Watch);
        EXPECT_TRUE(harness.controller.alert);
        EXPECT_EQ(harness.controller.shots, 0);
        EXPECT_DOUBLE_EQ(harness.controller.gap, 4.1);

        harness.frame.player.x = 12.5;
        harness.step(0.1);
        EXPECT_EQ(harness.controller.state, State::Chase);
        EXPECT_DOUBLE_EQ(harness.controller.gap, 4.0);
    }
}

TEST(GhostVisibility, ChaseWaitsOneSecondThenClosesAtRuleSpeed)
{
    Harness harness;
    harness.frame.chapter = 3;
    harness.frame.player = {11, -6.6};
    harness.step(0.0);
    harness.step(0.0);
    harness.step(1.5, true);
    harness.step(0.8, true);
    harness.frame.player.x = 12.5;
    harness.step(1.0);
    ASSERT_EQ(harness.controller.state, State::Chase);
    ASSERT_DOUBLE_EQ(harness.controller.gap, 4.0);

    harness.step(1.0);
    EXPECT_EQ(harness.controller.state, State::Chase);
    EXPECT_DOUBLE_EQ(harness.controller.gap, 4.0);
    EXPECT_DOUBLE_EQ(harness.controller.ghost.x, 16.5);

    harness.step(0.5);
    EXPECT_EQ(harness.controller.state, State::Chase);
    EXPECT_NEAR(harness.controller.gap, 2.6, 1e-6);
    EXPECT_NEAR(harness.controller.ghost.x, 15.1, 1e-6);
    EXPECT_TRUE(harness.controller.alert);
}

TEST(GhostVisibility, ContactHoldsThroughPauseAndReturnsMemoryOnce)
{
    Harness harness;
    harness.step(0.0);
    toContact(harness);
    ASSERT_EQ(harness.controller.state, State::Contact);
    ASSERT_DOUBLE_EQ(harness.controller.now, 3.8);

    harness.step(0.34);
    EXPECT_EQ(harness.controller.state, State::Contact);
    EXPECT_DOUBLE_EQ(harness.controller.now, 4.14);

    harness.frame.paused = true;
    EXPECT_EQ(harness.step(10.0, true), Outcome::None);
    EXPECT_EQ(harness.controller.state, State::Contact);
    EXPECT_DOUBLE_EQ(harness.controller.now, 4.14);

    harness.frame.paused = false;
    EXPECT_EQ(harness.step(1.0), Outcome::None);
    EXPECT_EQ(harness.controller.state, State::Contact);
    EXPECT_DOUBLE_EQ(harness.controller.now, 4.14);

    EXPECT_EQ(harness.step(0.01), Outcome::Memory);
    EXPECT_EQ(harness.controller.state, State::Dead);
    EXPECT_EQ(harness.controller.outcome, Outcome::Memory);
    EXPECT_DOUBLE_EQ(harness.controller.now, 4.15);
    EXPECT_EQ(harness.step(1.0), Outcome::None);
    EXPECT_EQ(harness.controller.state, State::Dead);
    EXPECT_EQ(harness.controller.outcome, Outcome::Memory);
}

TEST(GhostVisibility, RetryProtectsThreeSecondsAndSecondDeathReturnsRetry)
{
    Harness harness;
    harness.step(0.0);
    toContact(harness);
    harness.step(0.35);
    ASSERT_EQ(harness.controller.outcome, Outcome::Memory);
    ASSERT_EQ(harness.controller.state, State::Dead);
    const double deathTime = harness.controller.now;

    harness.frame.retry = true;
    EXPECT_EQ(harness.step(0.0), Outcome::None);
    EXPECT_EQ(harness.controller.state, State::Hidden);
    EXPECT_FALSE(harness.controller.alert);
    EXPECT_EQ(harness.controller.shots, 0);
    EXPECT_DOUBLE_EQ(harness.controller.gap, haunt::infinity);
    EXPECT_DOUBLE_EQ(harness.controller.now, deathTime);
    harness.frame.retry = false;

    harness.step(2.99);
    EXPECT_EQ(harness.controller.state, State::Hidden);
    harness.step(0.02);
    EXPECT_EQ(harness.controller.state, State::Watch);
    EXPECT_DOUBLE_EQ(harness.controller.gap, 5.5);

    harness.controller.ghost = {9, -7};
    harness.step(2.0, true);
    harness.step(0.8, true);
    ASSERT_EQ(harness.controller.state, State::Approach);
    harness.controller.ghost = {2.5, -7};
    harness.step(0.0);
    ASSERT_EQ(harness.controller.state, State::Chase);
    harness.step(0.99);
    EXPECT_EQ(harness.controller.state, State::Chase);
    harness.step(0.01);
    ASSERT_EQ(harness.controller.state, State::Contact);

    EXPECT_EQ(harness.step(0.35), Outcome::Retry);
    EXPECT_EQ(harness.controller.state, State::Dead);
    EXPECT_EQ(harness.controller.outcome, Outcome::Retry);
}

TEST(GhostVisibility, BLOCKED_GpuSpriteAlphaBlendingVisibility)
{
    GTEST_SKIP() << "BLOCKED: haunt::Controller state is logical visibility only. GPU sprite "
                    "alpha blending, transparent texels and draw order need a real GL "
                    "context and are not verified here.";
}

TEST(GhostVisibility, BLOCKED_SceneOcclusionOfGhostSprite)
{
    GTEST_SKIP() << "BLOCKED: the controller receives a fixed clear() query from the host "
                    "and never renders depth-occluded sprites. Real scene occlusion of the "
                    "ghost image is not verified in this headless suite.";
}

TEST(GhostVisibility, BLOCKED_ActualNormalVersusPhotoGhostAppearance)
{
    GTEST_SKIP() << "BLOCKED: normal-versus-photo ghost appearance (texture, shader and "
                    "tint) is a renderer concern; these tests only cover logical state and "
                    "do not claim visual verification.";
}
