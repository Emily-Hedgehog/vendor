#include <gtest/gtest.h>
#include "qa_support.h"
#include "haunt/controller.h"
#include <cmath>
#include <set>
#include <string>

using namespace haunt;

namespace {

struct World {
    bool blocked = false;
    bool spawn = true;
    bool safe = true;
    bool lit = false;
    bool lamps = true;
    int toggles = 0;
    std::set<std::string> doors;

    bool clear(Point, Point) { return !blocked; }
    bool standable(Point) { return spawn; }
    bool open(const std::string& id) { return doors.count(id) != 0; }
    bool doorSafe(const Portal&) { return safe; }
    bool toggleDoor(const std::string& id) {
        if (!doors.erase(id)) doors.insert(id);
        return true;
    }
    bool visible(const std::string&) { return lamps; }
    bool backupLight(const std::string&) { return true; }
    std::optional<bool> light(const std::string&) { return lit; }
    bool toggleLight(const std::string&) {
        ++toggles;
        lit = !lit;
        return true;
    }
};

struct Scenario {
    Controller c;
    Frame f;
    World w;

    Scenario(unsigned seed = 123, int chapter = 2, Point at = {2, -7}) : c(seed) {
        f.chapter = chapter;
        f.player = at;
    }
    Outcome step(double dt, bool shot = false) {
        f.shot = shot;
        return c.tick(w, f, dt);
    }
};

// Chapter-two player at (2,-7): two photos put the ghost into Approach, then
// teleporting the ghost next to the player forces the danger branch to Chase.
void toChase(Scenario& r) {
    r.step(0.0);
    r.step(2.0);
    r.step(0.0, true);
    r.step(0.8, true);
    r.c.ghost = {2.5, -7.0};
    r.step(0.0);
    ASSERT_EQ(r.c.state, State::Chase);
}

void toContact(Scenario& r) {
    toChase(r);
    r.step(1.0);
    ASSERT_EQ(r.c.state, State::Contact);
}

// Chapter-three player at (10,-6.6): one second of pursuit closes a 0.3 gap.
void chapterThreeToContact(Scenario& r) {
    r.step(0.0);
    r.step(1.5, true);
    r.step(0.8, true);
    r.c.ghost = {10.3, -6.6};
    r.step(0.0);
    r.step(1.01);
    ASSERT_EQ(r.c.state, State::Contact);
}

} // namespace

TEST(DeathFlow, ContactTimingNeedsOneSecondPursuitThen035Hold) {
    Scenario r(123, 2, {2, -7});
    toChase(r);
    EXPECT_EQ(r.c.state, State::Chase);
    EXPECT_NEAR(r.c.now, 2.8, 1e-9);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_EQ(r.step(0.99), Outcome::None);
    EXPECT_EQ(r.c.state, State::Chase);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_EQ(r.step(0.01), Outcome::None);
    EXPECT_EQ(r.c.state, State::Contact);
    EXPECT_NEAR(r.c.now, 3.8, 1e-9);
    EXPECT_EQ(r.step(0.34), Outcome::None);
    EXPECT_EQ(r.c.state, State::Contact);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_NEAR(r.c.now, 4.14, 1e-9);
    EXPECT_EQ(r.step(0.01), Outcome::Memory);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_EQ(r.c.outcome, Outcome::Memory);
    EXPECT_NEAR(r.c.now, 4.15, 1e-9);
}

TEST(DeathFlow, ChapterTwoFirstDeathIsMemoryReturnedOnce) {
    Scenario r(123, 2, {2, -7});
    toContact(r);
    ASSERT_EQ(r.c.state, State::Contact);
    EXPECT_EQ(r.step(0.34), Outcome::None);
    ASSERT_EQ(r.c.state, State::Contact);
    EXPECT_EQ(r.step(0.01), Outcome::Memory);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_EQ(r.c.outcome, Outcome::Memory);
    EXPECT_NEAR(r.c.now, 4.15, 1e-9);
    EXPECT_EQ(r.step(1.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_EQ(r.c.outcome, Outcome::Memory);
    EXPECT_NEAR(r.c.now, 4.15, 1e-9);
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.step(5.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_NEAR(r.c.now, 4.15, 1e-9);
    EXPECT_EQ(r.c.outcome, Outcome::Memory);
}

TEST(DeathFlow, RetryRevivesHiddenWithThreeSecondProtection) {
    Scenario r(123, 2, {2, -7});
    toContact(r);
    r.step(0.34);
    ASSERT_EQ(r.step(0.01), Outcome::Memory);
    ASSERT_EQ(r.c.state, State::Dead);
    r.f.retry = true;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    r.f.retry = false;
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_FALSE(r.c.alert);
    EXPECT_EQ(r.c.shots, 0);
    EXPECT_EQ(r.c.completed, 0);
    EXPECT_NEAR(r.c.now, 4.15, 1e-9);
    EXPECT_EQ(r.step(2.9), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_NEAR(r.c.now, 7.05, 1e-9);
    EXPECT_EQ(r.step(0.09), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_NEAR(r.c.now, 7.14, 1e-9);
    EXPECT_EQ(r.step(0.02), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_NEAR(r.c.now, 7.16, 1e-9);
    EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
    EXPECT_NEAR(r.c.gap, 5.5, 1e-6);
    EXPECT_FALSE(r.c.alert);
}

TEST(DeathFlow, SecondChapterTwoDeathReturnsRetryNotMemory) {
    Scenario r(123, 2, {2, -7});
    toContact(r);
    r.step(0.34);
    ASSERT_EQ(r.step(0.01), Outcome::Memory);
    r.f.retry = true;
    r.step(0.0);
    r.f.retry = false;
    ASSERT_EQ(r.c.state, State::Hidden);
    ASSERT_EQ(r.step(2.9), Outcome::None);
    ASSERT_EQ(r.step(0.09), Outcome::None);
    ASSERT_EQ(r.step(0.02), Outcome::None);
    ASSERT_EQ(r.c.state, State::Watch);
    EXPECT_EQ(r.step(2.0), Outcome::None);
    EXPECT_EQ(r.step(0.0, true), Outcome::None);
    EXPECT_EQ(r.c.shots, 1);
    EXPECT_EQ(r.step(0.8, true), Outcome::None);
    EXPECT_EQ(r.c.shots, 2);
    EXPECT_EQ(r.c.state, State::Approach);
    r.c.ghost = {2.5, -7.0};
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Chase);
    EXPECT_EQ(r.step(1.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Contact);
    EXPECT_EQ(r.step(0.34), Outcome::None);
    EXPECT_EQ(r.c.state, State::Contact);
    EXPECT_EQ(r.step(0.01), Outcome::Retry);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_EQ(r.c.outcome, Outcome::Retry);
    EXPECT_NEAR(r.c.now, 11.31, 1e-9);
}

TEST(DeathFlow, ChapterThreeSacrificeReturnsEndingAndLocksRetry) {
    Scenario r(123, 3, {10, -6.6});
    chapterThreeToContact(r);
    EXPECT_NEAR(r.c.now, 3.31, 1e-9);
    r.f.sacrifice = true;
    EXPECT_EQ(r.step(0.34), Outcome::None);
    EXPECT_EQ(r.c.state, State::Contact);
    EXPECT_EQ(r.step(0.01), Outcome::Ending);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_EQ(r.c.outcome, Outcome::Ending);
    EXPECT_NEAR(r.c.now, 3.66, 1e-9);
    EXPECT_EQ(r.step(0.1), Outcome::None);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_NEAR(r.c.now, 3.66, 1e-9);
    r.f.sacrifice = false;
    r.f.retry = true;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_EQ(r.c.outcome, Outcome::Ending);
    r.f.retry = false;
    EXPECT_EQ(r.step(2.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_NEAR(r.c.now, 3.66, 1e-9);
    EXPECT_EQ(r.c.outcome, Outcome::Ending);
}

TEST(DeathFlow, ChapterThreeWithoutSacrificeReturnsRetry) {
    Scenario r(123, 3, {10, -6.6});
    chapterThreeToContact(r);
    EXPECT_EQ(r.step(0.35), Outcome::Retry);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_EQ(r.c.outcome, Outcome::Retry);
    EXPECT_NEAR(r.c.now, 3.66, 1e-9);
    r.f.sacrifice = true;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_EQ(r.c.outcome, Outcome::Retry);
    r.f.retry = true;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    r.f.retry = false;
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_EQ(r.step(2.9), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.step(0.09), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.step(0.02), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_NEAR(r.c.now, 6.67, 1e-9);
    EXPECT_NEAR(r.c.ghost.x, 16.5, 1e-9);
    EXPECT_NEAR(r.c.ghost.z, -6.6, 1e-9);
    EXPECT_NEAR(r.c.gap, 6.5, 1e-6);
}

TEST(DeathFlow, ChapterTwoSacrificeFlagIsIgnored) {
    Scenario r(123, 2, {2, -7});
    toContact(r);
    ASSERT_EQ(r.step(0.34), Outcome::None);
    r.f.sacrifice = true;
    EXPECT_EQ(r.step(0.01), Outcome::Memory);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_EQ(r.c.outcome, Outcome::Memory);
    EXPECT_NE(r.c.outcome, Outcome::Ending);
    EXPECT_NEAR(r.c.now, 4.15, 1e-9);
    r.f.sacrifice = false;
    r.f.retry = true;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    r.f.retry = false;
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.outcome, Outcome::None);
}

TEST(DeathFlow, MemoryOutcomeSurvivesChapterSwitches) {
    Scenario r(123, 2, {2, -7});
    toContact(r);
    r.step(0.34);
    ASSERT_EQ(r.step(0.01), Outcome::Memory);
    r.f.retry = true;
    r.step(0.0);
    r.f.retry = false;
    ASSERT_EQ(r.c.state, State::Hidden);
    r.f.chapter = 3;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.chapter, 3);
    r.f.chapter = 2;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.chapter, 2);
    EXPECT_EQ(r.step(0.0), Outcome::None);
    ASSERT_EQ(r.c.state, State::Watch);
    EXPECT_EQ(r.step(2.0), Outcome::None);
    EXPECT_EQ(r.step(0.0, true), Outcome::None);
    EXPECT_EQ(r.c.shots, 1);
    EXPECT_EQ(r.c.dialogue.visible, Cue::Photo);
    EXPECT_EQ(r.step(0.8, true), Outcome::None);
    ASSERT_EQ(r.c.state, State::Approach);
    r.c.ghost = {2.5, -7.0};
    EXPECT_EQ(r.step(0.0), Outcome::None);
    ASSERT_EQ(r.c.state, State::Chase);
    EXPECT_EQ(r.step(1.0), Outcome::None);
    ASSERT_EQ(r.c.state, State::Contact);
    EXPECT_EQ(r.step(0.35), Outcome::Retry);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_EQ(r.c.outcome, Outcome::Retry);
}

TEST(DeathFlow, ChaseEscapesAfterTwoSecondsBlocked) {
    Scenario r(123, 2, {2, -7});
    toChase(r);
    r.w.blocked = true;
    EXPECT_EQ(r.step(1.99), Outcome::None);
    EXPECT_EQ(r.c.state, State::Chase);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_TRUE(r.c.alert);
    EXPECT_EQ(r.step(0.01), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_FALSE(r.c.alert);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_NEAR(r.c.now, 4.8, 1e-9);
    EXPECT_EQ(r.step(0.1), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_EQ(r.step(4.95), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_NEAR(r.c.now, 9.85, 1e-9);
}

TEST(DeathFlow, BlockedTimerResetsWhenPathReopens) {
    Scenario r(123, 2, {2, -7});
    toChase(r);
    r.c.ghost = {3.4, -7.0};
    r.w.blocked = true;
    EXPECT_EQ(r.step(1.5), Outcome::None);
    EXPECT_EQ(r.c.state, State::Chase);
    EXPECT_EQ(r.c.gap, infinity);
    r.w.blocked = false;
    EXPECT_EQ(r.step(0.1), Outcome::None);
    EXPECT_EQ(r.c.state, State::Chase);
    EXPECT_NEAR(r.c.gap, 1.18, 1e-6);
    EXPECT_NEAR(r.c.ghost.x, 3.18, 1e-6);
    EXPECT_TRUE(r.c.alert);
    r.w.blocked = true;
    EXPECT_EQ(r.step(1.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Chase);
    EXPECT_TRUE(r.c.alert);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_EQ(r.step(1.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_FALSE(r.c.alert);
    EXPECT_NEAR(r.c.now, 6.4, 1e-9);
}

TEST(DeathFlow, ChaseEscapesWhenGhostStaysFarThreeSeconds) {
    Scenario r(123, 2, {2, -7});
    toChase(r);
    r.c.ghost = {13.9, -7.0};
    EXPECT_EQ(r.step(2.99), Outcome::None);
    EXPECT_EQ(r.c.state, State::Chase);
    EXPECT_TRUE(r.c.alert);
    EXPECT_NEAR(r.c.ghost.x, 9.522, 1e-6);
    EXPECT_NEAR(r.c.gap, 7.522, 1e-6);
    EXPECT_EQ(r.step(0.01), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_FALSE(r.c.alert);
    EXPECT_NEAR(r.c.gap, 7.522, 1e-6);
    EXPECT_NEAR(r.c.now, 5.8, 1e-9);
}

TEST(DeathFlow, FarTimerResetsWhenGhostReentersRange) {
    Scenario r(123, 2, {2, -7});
    toChase(r);
    r.c.ghost = {13.9, -7.0};
    EXPECT_EQ(r.step(1.5), Outcome::None);
    EXPECT_EQ(r.c.state, State::Chase);
    EXPECT_TRUE(r.c.alert);
    EXPECT_NEAR(r.c.ghost.x, 12.8, 1e-6);
    EXPECT_NEAR(r.c.gap, 10.8, 1e-6);
    r.c.ghost = {5.0, -7.0};
    EXPECT_EQ(r.step(2.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Contact);
    EXPECT_TRUE(r.c.alert);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_NEAR(r.c.ghost.x, 2.58, 1e-6);
    EXPECT_NEAR(r.c.gap, 0.58, 1e-6);
    EXPECT_NEAR(r.c.now, 6.3, 1e-9);
}

TEST(DeathFlow, ContactBreaksToChaseWhenPlayerStepsOutOfReach) {
    Scenario r(123, 2, {2, -7});
    toChase(r);
    ASSERT_EQ(r.step(1.0), Outcome::None);
    ASSERT_EQ(r.c.state, State::Contact);
    r.f.player = {3.4, -7.0};
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Chase);
    EXPECT_TRUE(r.c.alert);
    EXPECT_NEAR(r.c.gap, 0.9, 1e-6);
    EXPECT_NEAR(r.c.now, 3.8, 1e-9);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    r.f.player = {2.0, -7.0};
    EXPECT_EQ(r.step(1.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Contact);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_NEAR(r.c.now, 4.8, 1e-9);
    EXPECT_EQ(r.step(0.1), Outcome::None);
    EXPECT_EQ(r.c.state, State::Contact);
    EXPECT_NEAR(r.c.now, 4.9, 1e-9);
    EXPECT_EQ(r.step(0.25), Outcome::Memory);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_EQ(r.c.outcome, Outcome::Memory);
    EXPECT_NEAR(r.c.now, 5.15, 1e-9);
}

TEST(DeathFlow, ContactEscapesToWatchWhenPathBecomesBlocked) {
    Scenario r(123, 2, {2, -7});
    toChase(r);
    ASSERT_EQ(r.step(1.0), Outcome::None);
    ASSERT_EQ(r.c.state, State::Contact);
    r.w.blocked = true;
    EXPECT_EQ(r.step(0.1), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_FALSE(r.c.alert);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_NEAR(r.c.now, 3.9, 1e-9);
    EXPECT_EQ(r.c.shots, 0);
    EXPECT_EQ(r.c.completed, 0);
}

TEST(DeathFlow, SafeZoneCancelsContactBeforeDeathLock) {
    Scenario r(123, 2, {2, -7});
    toChase(r);
    ASSERT_EQ(r.step(1.0), Outcome::None);
    r.step(0.34);
    ASSERT_EQ(r.c.state, State::Contact);
    r.f.safe = true;
    EXPECT_EQ(r.step(0.1), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_FALSE(r.c.alert);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_NEAR(r.c.now, 4.24, 1e-9);
    r.f.safe = false;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_NEAR(r.c.now, 4.24, 1e-9);
    EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
    EXPECT_NEAR(r.c.gap, 5.5, 1e-6);
}

TEST(DeathFlow, CinematicInterruptsContactAndRestartsChase) {
    Scenario r(123, 2, {2, -7});
    toChase(r);
    ASSERT_EQ(r.step(1.0), Outcome::None);
    r.step(0.34);
    ASSERT_EQ(r.c.state, State::Contact);
    r.f.cinematic = true;
    EXPECT_EQ(r.step(10.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Chase);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_TRUE(r.c.alert);
    EXPECT_NEAR(r.c.now, 4.14, 1e-9);
    r.f.cinematic = false;
    EXPECT_EQ(r.step(0.1), Outcome::None);
    EXPECT_EQ(r.c.state, State::Chase);
    EXPECT_NEAR(r.c.now, 4.14, 1e-9);
    EXPECT_EQ(r.step(1.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Contact);
    EXPECT_NEAR(r.c.now, 5.14, 1e-9);
    EXPECT_EQ(r.step(0.35), Outcome::Memory);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_EQ(r.c.outcome, Outcome::Memory);
    EXPECT_NEAR(r.c.now, 5.49, 1e-9);
}

TEST(DeathFlow, PauseFreezesContactDeathTimer) {
    Scenario r(123, 2, {2, -7});
    toChase(r);
    ASSERT_EQ(r.step(1.0), Outcome::None);
    r.step(0.34);
    ASSERT_EQ(r.c.state, State::Contact);
    r.f.paused = true;
    EXPECT_EQ(r.step(10.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Contact);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_NEAR(r.c.now, 4.14, 1e-9);
    r.f.paused = false;
    EXPECT_EQ(r.step(0.01), Outcome::None);
    EXPECT_EQ(r.c.state, State::Contact);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_NEAR(r.c.now, 4.14, 1e-9);
    EXPECT_EQ(r.step(0.01), Outcome::Memory);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_EQ(r.c.outcome, Outcome::Memory);
    EXPECT_NEAR(r.c.now, 4.15, 1e-9);
}

TEST(DeathFlow, ChapterSwitchCancelsContactBeforeDeathLock) {
    Scenario r(123, 2, {2, -7});
    toChase(r);
    ASSERT_EQ(r.step(1.0), Outcome::None);
    r.step(0.34);
    ASSERT_EQ(r.c.state, State::Contact);
    r.f.chapter = 1;
    EXPECT_EQ(r.step(0.1), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.chapter, 1);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_EQ(r.c.shots, 0);
    EXPECT_EQ(r.c.completed, 0);
    EXPECT_TRUE(r.c.dialogue.played.empty());
    EXPECT_NEAR(r.c.now, 4.14, 1e-9);
    EXPECT_EQ(r.step(0.5), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_EQ(r.c.chapter, 1);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_NEAR(r.c.now, 4.64, 1e-9);
    EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
    EXPECT_NEAR(r.c.gap, 5.5, 1e-6);
}

TEST(DeathFlow, HeldRetryFlagOnlyRevivesOnTheNextDeadFrame) {
    Scenario r(123, 2, {2, -7});
    toChase(r);
    r.f.retry = true;
    EXPECT_EQ(r.step(1.0), Outcome::None);
    ASSERT_EQ(r.c.state, State::Contact);
    EXPECT_EQ(r.step(0.34), Outcome::None);
    EXPECT_EQ(r.c.state, State::Contact);
    EXPECT_EQ(r.step(0.01), Outcome::Memory);
    EXPECT_EQ(r.c.state, State::Dead);
    EXPECT_EQ(r.c.outcome, Outcome::Memory);
    EXPECT_NEAR(r.c.now, 4.15, 1e-9);
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_NEAR(r.c.now, 4.15, 1e-9);
    r.f.retry = false;
    EXPECT_EQ(r.step(2.9), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.step(0.09), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.step(0.02), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_NEAR(r.c.now, 7.16, 1e-9);
    EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
}

TEST(DeathFlow, SafeFlagOnExactDeathFrameCancelsDeath) {
    Scenario r(123, 2, {2, -7});
    toChase(r);
    ASSERT_EQ(r.step(1.0), Outcome::None);
    r.step(0.34);
    ASSERT_EQ(r.c.state, State::Contact);
    ASSERT_EQ(r.c.outcome, Outcome::None);
    r.f.safe = true;
    EXPECT_EQ(r.step(0.01), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_FALSE(r.c.alert);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_NEAR(r.c.now, 4.15, 1e-9);
    r.f.safe = false;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_EQ(r.c.outcome, Outcome::None);
    EXPECT_NEAR(r.c.now, 4.15, 1e-9);
    EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
    EXPECT_NEAR(r.c.gap, 5.5, 1e-6);
}
