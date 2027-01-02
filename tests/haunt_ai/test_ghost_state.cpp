#include <gtest/gtest.h>
#include "qa_support.h"
#include "haunt/controller.h"
#include <cmath>
#include <limits>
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
    bool nearOnly = false;
    int toggles = 0;
    std::set<std::string> doors;

    bool clear(Point, Point) { return !blocked; }
    bool standable(Point p) { return spawn && (!nearOnly || p.x == 2); }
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

// Drives a chapter-one Scenario (player at 2,-7) to the first light disturbance.
// The 20 s gap lets the first Warning cue leave the dialogue cooldown.
void reachLightDisturb(Scenario& r) {
    r.step(0.0);
    r.step(3.0, true);
    r.step(20.0);
    r.step(0.0, true);
    r.step(0.8, true);
    r.step(0.8);
    r.step(0.0, true);
    r.step(1.0);
    ASSERT_EQ(r.c.state, State::Disturb);
    ASSERT_EQ(r.w.toggles, 1);
}

} // namespace

TEST(GhostState, InitialSnapshotAndStateLabels) {
    Controller c(123);
    EXPECT_EQ(c.state, State::Hidden);
    EXPECT_EQ(c.outcome, Outcome::None);
    EXPECT_EQ(c.chapter, 0);
    EXPECT_EQ(c.shots, 0);
    EXPECT_EQ(c.completed, 0);
    EXPECT_DOUBLE_EQ(c.now, 0.0);
    EXPECT_DOUBLE_EQ(c.still, 0.0);
    EXPECT_EQ(c.gap, infinity);
    EXPECT_FALSE(c.alert);
    EXPECT_STREQ(label(State::Hidden), "Dormant");
    EXPECT_STREQ(label(State::Watch), "Watching");
    EXPECT_STREQ(label(State::Approach), "Closing in");
    EXPECT_STREQ(label(State::Disturb), "Disturbance");
    EXPECT_STREQ(label(State::Chase), "RUN!");
    EXPECT_STREQ(label(State::Contact), "Contact!");
    EXPECT_STREQ(label(State::Dead), "Dead");
    Scenario a(123, 2, {2, -7});
    Scenario b(123, 2, {2, -7});
    const double dt[] = {0.0, 2.0, 0.0, 0.8, 0.8, 0.0, 1.0};
    const bool shot[] = {false, false, true, true, false, true, false};
    for (int i = 0; i < 7; ++i) {
        const Outcome oa = a.step(dt[i], shot[i]);
        const Outcome ob = b.step(dt[i], shot[i]);
        EXPECT_EQ(oa, ob) << "step " << i;
        EXPECT_EQ(a.c.state, b.c.state) << "step " << i;
        EXPECT_DOUBLE_EQ(a.c.gap, b.c.gap) << "step " << i;
        EXPECT_DOUBLE_EQ(a.c.ghost.x, b.c.ghost.x) << "step " << i;
        EXPECT_DOUBLE_EQ(a.c.ghost.z, b.c.ghost.z) << "step " << i;
        EXPECT_EQ(a.c.shots, b.c.shots) << "step " << i;
        EXPECT_EQ(a.c.completed, b.c.completed) << "step " << i;
        EXPECT_EQ(a.c.alert, b.c.alert) << "step " << i;
        EXPECT_EQ(a.w.toggles, b.w.toggles) << "step " << i;
        EXPECT_EQ(a.w.lit, b.w.lit) << "step " << i;
        EXPECT_EQ(a.c.dialogue.visible, b.c.dialogue.visible) << "step " << i;
    }
    EXPECT_EQ(a.c.state, State::Disturb);
    EXPECT_EQ(a.w.toggles, 1);
    EXPECT_TRUE(a.w.lit);
    EXPECT_TRUE(a.c.dialogue.played.count(Cue::Photo));
}

TEST(GhostState, FirstTickOccupiesAnchorAndEntersWatch) {
    for (int chapter : {1, 2, 3}) {
        Scenario r(123, chapter, chapter == 3 ? Point{10, -6.6} : Point{2, -7});
        EXPECT_EQ(r.step(0.0), Outcome::None);
        EXPECT_EQ(r.c.state, State::Watch);
        EXPECT_EQ(r.c.chapter, chapter);
        EXPECT_EQ(r.c.shots, 0);
        EXPECT_FALSE(r.c.alert);
        EXPECT_DOUBLE_EQ(r.c.now, 0.0);
        if (chapter == 3) {
            EXPECT_NEAR(r.c.ghost.x, 16.5, 1e-9);
            EXPECT_NEAR(r.c.ghost.z, -6.6, 1e-9);
            EXPECT_NEAR(r.c.gap, 6.5, 1e-6);
        } else {
            EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
            EXPECT_NEAR(r.c.ghost.z, -7.0, 1e-9);
            EXPECT_NEAR(r.c.gap, 5.5, 1e-6);
        }
    }
}

TEST(GhostState, StandableAnchorsMustBeFourUnitsAway) {
    Scenario r(123, 1, {3, -7});
    r.w.nearOnly = true;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_DOUBLE_EQ(r.c.ghost.x, 0.0);
    EXPECT_DOUBLE_EQ(r.c.ghost.z, 0.0);
    EXPECT_EQ(r.step(1.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_NEAR(r.c.now, 1.0, 1e-9);
    r.w.nearOnly = false;
    EXPECT_EQ(r.step(1.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
    EXPECT_NEAR(r.c.ghost.z, -7.0, 1e-9);
    EXPECT_NEAR(r.c.gap, 4.5, 1e-6);
    EXPECT_NEAR(r.c.now, 2.0, 1e-9);
}

TEST(GhostState, SpawnDelayAfterNoStandableAnchor) {
    Scenario r(123, 2, {2, -7});
    r.w.spawn = false;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_DOUBLE_EQ(r.c.ghost.x, 0.0);
    EXPECT_EQ(r.step(0.98), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_NEAR(r.c.now, 0.98, 1e-9);
    r.w.spawn = true;
    EXPECT_EQ(r.step(0.03), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_NEAR(r.c.now, 1.01, 1e-9);
    EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
    EXPECT_NEAR(r.c.ghost.z, -7.0, 1e-9);
    EXPECT_NEAR(r.c.gap, 5.5, 1e-6);
}

TEST(GhostState, HiddenEntersWatchAtSenseRangeBoundary) {
    Scenario r(123, 1, {12.5, -7});
    r.w.nearOnly = true;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_NEAR(r.c.ghost.x, 2.0, 1e-9);
    EXPECT_NEAR(r.c.gap, 10.5, 1e-6);
    r.f.player = {12.0, -7};
    EXPECT_EQ(r.step(0.1), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_NEAR(r.c.gap, 10.0, 1e-6);
    EXPECT_NEAR(r.c.now, 0.1, 1e-9);
    EXPECT_EQ(r.c.shots, 0);
    EXPECT_FALSE(r.c.alert);
}

TEST(GhostState, WatchHidesAfterFiveSecondsOutOfReach) {
    Scenario r(123, 2, {2, -7});
    r.step(0.0);
    ASSERT_EQ(r.c.state, State::Watch);
    r.w.blocked = true;
    EXPECT_EQ(r.step(4.98), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_EQ(r.step(0.03), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_NEAR(r.c.now, 5.01, 1e-9);
    EXPECT_EQ(r.step(0.1), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_NEAR(r.c.now, 5.11, 1e-9);
    EXPECT_EQ(r.c.gap, infinity);
}

TEST(GhostState, FirstShotShowsWarningDialogueForChapterOne) {
    Scenario r(123, 1, {2, -7});
    r.step(0.0);
    r.step(3.0);
    EXPECT_EQ(r.c.shots, 0);
    EXPECT_EQ(r.step(0.0, true), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_EQ(r.c.shots, 1);
    EXPECT_FALSE(r.c.alert);
    EXPECT_EQ(r.c.dialogue.visible, Cue::Warning);
    EXPECT_EQ(r.c.dialogue.played.size(), 1u);
    EXPECT_TRUE(r.c.dialogue.played.count(Cue::Warning));
    EXPECT_NEAR(r.c.dialogue.next, 23.0, 1e-9);
    EXPECT_NEAR(r.c.dialogue.expires, 6.0, 1e-9);
    EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
    EXPECT_NEAR(r.c.gap, 5.5, 1e-6);
    EXPECT_EQ(r.step(0.01, true), Outcome::None);
    EXPECT_EQ(r.c.shots, 1);
    EXPECT_EQ(r.c.state, State::Watch);
}

TEST(GhostState, FirstShotShowsPhotoDialogueForChapterTwo) {
    Scenario r(123, 2, {2, -7});
    r.step(0.0);
    r.step(2.0);
    EXPECT_EQ(r.step(0.0, true), Outcome::None);
    EXPECT_EQ(r.c.shots, 1);
    EXPECT_FALSE(r.c.alert);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_EQ(r.c.dialogue.visible, Cue::Photo);
    EXPECT_EQ(r.c.dialogue.played.size(), 1u);
    EXPECT_TRUE(r.c.dialogue.played.count(Cue::Photo));
    EXPECT_NEAR(r.c.dialogue.next, 22.0, 1e-9);
    EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
    Scenario three(123, 3, {11, -6.6});
    three.step(0.0);
    three.step(1.5);
    EXPECT_EQ(three.step(0.0, true), Outcome::None);
    EXPECT_EQ(three.c.shots, 1);
    EXPECT_EQ(three.c.dialogue.visible, Cue::Warning);
    EXPECT_FALSE(three.c.alert);
}

TEST(GhostState, ShotCooldownControlsSecondShotAndApproachEntry) {
    Scenario r(123, 2, {2, -7});
    r.step(0.0);
    r.step(2.0);
    ASSERT_EQ(r.step(0.0, true), Outcome::None);
    ASSERT_EQ(r.c.shots, 1);
    EXPECT_EQ(r.c.dialogue.visible, Cue::Photo);
    EXPECT_EQ(r.step(0.79, true), Outcome::None);
    EXPECT_EQ(r.c.shots, 1);
    EXPECT_FALSE(r.c.alert);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_EQ(r.step(0.01, true), Outcome::None);
    EXPECT_EQ(r.c.shots, 2);
    EXPECT_TRUE(r.c.alert);
    EXPECT_EQ(r.c.state, State::Approach);
    EXPECT_NEAR(r.c.remaining, 1.1, 1e-9);
    EXPECT_NEAR(r.c.gap, 5.5, 1e-6);
    EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
    EXPECT_EQ(r.c.dialogue.visible, Cue::None);
    EXPECT_TRUE(r.c.dialogue.played.count(Cue::Photo));
}

TEST(GhostState, ApproachAdvancesGhostAndCountsCompletion) {
    Scenario r(123, 2, {2, -7});
    r.step(0.0);
    r.step(2.0);
    r.step(0.0, true);
    r.step(0.8, true);
    ASSERT_EQ(r.c.state, State::Approach);
    ASSERT_TRUE(r.c.alert);
    EXPECT_EQ(r.step(0.8), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_NEAR(r.c.ghost.x, 6.4, 1e-6);
    EXPECT_NEAR(r.c.ghost.z, -7.0, 1e-9);
    EXPECT_NEAR(r.c.gap, 4.4, 1e-6);
    EXPECT_NEAR(r.c.now, 3.6, 1e-9);
    EXPECT_EQ(r.c.completed, 1);
    EXPECT_EQ(r.c.shots, 2);
    EXPECT_TRUE(r.c.alert);
    EXPECT_NEAR(r.c.remaining, 0.0, 1e-12);
    EXPECT_EQ(r.c.dialogue.visible, Cue::None);
    EXPECT_EQ(r.c.dialogue.played.size(), 1u);
}

TEST(GhostState, PlayerMovementCancelsApproachRound) {
    Scenario r(123, 2, {2, -7});
    r.step(0.0);
    r.step(2.0);
    r.step(0.0, true);
    r.step(0.8, true);
    ASSERT_EQ(r.c.state, State::Approach);
    ASSERT_EQ(r.c.shots, 2);
    r.f.player = {2.3, -7};
    EXPECT_EQ(r.step(0.2), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_EQ(r.c.shots, 0);
    EXPECT_EQ(r.c.completed, 0);
    EXPECT_TRUE(r.c.alert);
    EXPECT_NEAR(r.c.gap, 5.2, 1e-6);
    EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
    EXPECT_NEAR(r.c.ghost.z, -7.0, 1e-9);
    EXPECT_NEAR(r.c.now, 3.0, 1e-9);
    EXPECT_NEAR(r.c.remaining, 0.0, 1e-12);
}

TEST(GhostState, SecondApproachTriggersLightDisturbAndReturnsToWatch) {
    Scenario r(123, 1, {2, -7});
    reachLightDisturb(r);
    EXPECT_EQ(r.c.completed, 0);
    EXPECT_EQ(r.c.shots, 3);
    EXPECT_TRUE(r.c.alert);
    EXPECT_NEAR(r.c.ghost.x, 5.7, 1e-6);
    EXPECT_NEAR(r.c.gap, 3.7, 1e-6);
    EXPECT_NEAR(r.c.now, 25.6, 1e-9);
    EXPECT_TRUE(r.w.lit);
    EXPECT_EQ(r.c.effects.temporary, "CEIL_Fixture_Corridor_B_75");
    EXPECT_NEAR(r.c.effects.expiry, 28.6, 1e-9);
    EXPECT_NEAR(r.c.effects.next, 40.6, 1e-9);
    EXPECT_EQ(r.c.dialogue.visible, Cue::Light);
    EXPECT_EQ(r.c.dialogue.played.size(), 2u);
    EXPECT_TRUE(r.c.dialogue.played.count(Cue::Warning));
    EXPECT_TRUE(r.c.dialogue.played.count(Cue::Light));
    EXPECT_NEAR(r.c.dialogue.next, 45.6, 1e-9);
    EXPECT_EQ(r.step(0.99), Outcome::None);
    EXPECT_EQ(r.c.state, State::Disturb);
    EXPECT_EQ(r.c.dialogue.visible, Cue::Light);
    EXPECT_EQ(r.step(0.01), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_EQ(r.c.dialogue.visible, Cue::Light);
    EXPECT_EQ(r.step(2.0), Outcome::None);
    EXPECT_EQ(r.w.toggles, 2);
    EXPECT_FALSE(r.w.lit);
    EXPECT_TRUE(r.c.effects.temporary.empty());
    EXPECT_EQ(r.c.dialogue.visible, Cue::None);
    EXPECT_EQ(r.c.state, State::Watch);
}

TEST(GhostState, CinematicRestoresDisturbEffectAndDismissesDialogue) {
    Scenario r(123, 1, {2, -7});
    reachLightDisturb(r);
    ASSERT_EQ(r.c.dialogue.visible, Cue::Light);
    r.f.cinematic = true;
    EXPECT_EQ(r.step(10.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_FALSE(r.w.lit);
    EXPECT_EQ(r.w.toggles, 2);
    EXPECT_EQ(r.c.dialogue.visible, Cue::None);
    EXPECT_EQ(r.c.dialogue.played.size(), 2u);
    EXPECT_TRUE(r.c.effects.temporary.empty());
    EXPECT_NEAR(r.c.now, 25.6, 1e-9);
    r.f.cinematic = false;
    EXPECT_EQ(r.step(0.1), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_NEAR(r.c.now, 25.6, 1e-9);
    EXPECT_EQ(r.step(0.1), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_NEAR(r.c.now, 25.7, 1e-9);
}

TEST(GhostState, SafeZoneHidesRestoresEffectAndReentersWatch) {
    Scenario r(123, 1, {2, -7});
    reachLightDisturb(r);
    ASSERT_TRUE(r.w.lit);
    r.f.safe = true;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_FALSE(r.c.alert);
    EXPECT_EQ(r.c.shots, 0);
    EXPECT_EQ(r.c.completed, 0);
    EXPECT_FALSE(r.w.lit);
    EXPECT_EQ(r.w.toggles, 2);
    EXPECT_TRUE(r.c.effects.temporary.empty());
    EXPECT_EQ(r.c.dialogue.visible, Cue::None);
    r.f.safe = false;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
    EXPECT_NEAR(r.c.gap, 5.5, 1e-6);
    EXPECT_FALSE(r.c.alert);
    EXPECT_NEAR(r.c.now, 25.6, 1e-9);
}

TEST(GhostState, ChapterSwitchClearsRoundCueAndDelaysSpawnOneFrame) {
    Scenario r(123, 2, {2, -7});
    r.step(0.0);
    r.step(2.0);
    r.step(0.0, true);
    ASSERT_EQ(r.c.dialogue.visible, Cue::Photo);
    r.step(0.8, true);
    r.step(0.8);
    ASSERT_EQ(r.c.state, State::Watch);
    ASSERT_EQ(r.c.completed, 1);
    r.f.chapter = 1;
    EXPECT_EQ(r.step(0.0, true), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.chapter, 1);
    EXPECT_EQ(r.c.shots, 0);
    EXPECT_EQ(r.c.completed, 0);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_FALSE(r.c.alert);
    EXPECT_TRUE(r.c.dialogue.played.empty());
    EXPECT_EQ(r.c.dialogue.visible, Cue::None);
    EXPECT_DOUBLE_EQ(r.c.dialogue.next, 0.0);
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
    EXPECT_EQ(r.step(3.0, true), Outcome::None);
    EXPECT_EQ(r.c.shots, 1);
    EXPECT_EQ(r.c.dialogue.visible, Cue::Warning);
    r.f.chapter = 2;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_EQ(r.step(2.0), Outcome::None);
    EXPECT_EQ(r.step(0.0, true), Outcome::None);
    EXPECT_EQ(r.c.shots, 1);
    EXPECT_EQ(r.c.dialogue.visible, Cue::Photo);
    EXPECT_EQ(r.c.dialogue.played.size(), 1u);
}

TEST(GhostState, InvalidChapterHidesAndFreezesAtNewTime) {
    Scenario r(123, 1, {2, -7});
    r.step(0.0);
    ASSERT_EQ(r.c.state, State::Watch);
    r.f.chapter = 4;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.chapter, 4);
    EXPECT_NEAR(r.c.now, 0.0, 1e-12);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_EQ(r.step(5.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.chapter, 4);
    EXPECT_NEAR(r.c.now, 5.0, 1e-9);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_EQ(r.c.shots, 0);
    r.f.chapter = 1;
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.chapter, 1);
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
    EXPECT_NEAR(r.c.now, 5.0, 1e-9);
}

TEST(GhostState, InvalidFramesResetSamplingAndEscapeContact) {
    Scenario r(123, 2, {2, -7});
    r.step(0.0);
    ASSERT_EQ(r.c.state, State::Watch);
    r.f.player.x = std::numeric_limits<double>::quiet_NaN();
    EXPECT_EQ(r.step(5.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_DOUBLE_EQ(r.c.now, 0.0);
    r.f.player = {6.0, -7.0};
    EXPECT_EQ(r.step(0.1), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_NEAR(r.c.gap, 1.5, 1e-6);
    EXPECT_NEAR(r.c.now, 0.1, 1e-9);
    r.f.player = {2.0, -7.0};
    EXPECT_EQ(r.step(-1.0), Outcome::None);
    EXPECT_NEAR(r.c.now, 0.1, 1e-9);
    EXPECT_EQ(r.c.state, State::Watch);
    r.step(0.1);
    EXPECT_NEAR(r.c.now, 0.2, 1e-9);
    EXPECT_NEAR(r.c.gap, 5.5, 1e-6);
    Scenario c(123, 2, {2, -7});
    c.step(0.0);
    c.step(2.0);
    c.step(0.0, true);
    c.step(0.8, true);
    c.c.ghost = {2.5, -7.0};
    c.step(0.0);
    c.step(1.0);
    ASSERT_EQ(c.c.state, State::Contact);
    c.f.player.x = std::numeric_limits<double>::infinity();
    EXPECT_EQ(c.step(5.0), Outcome::None);
    EXPECT_EQ(c.c.state, State::Chase);
    EXPECT_NEAR(c.c.now, 3.8, 1e-9);
    EXPECT_EQ(c.c.outcome, Outcome::None);
    EXPECT_TRUE(c.c.alert);
    c.f.player = {2.0, -7.0};
    EXPECT_EQ(c.step(0.1), Outcome::None);
    EXPECT_EQ(c.c.state, State::Contact);
    EXPECT_NEAR(c.c.now, 3.9, 1e-9);
}

TEST(GhostState, LargeTeleportHidesThenRespawnsAtNewAnchor) {
    Scenario r(123, 2, {2, -7});
    r.step(0.0);
    ASSERT_EQ(r.c.state, State::Watch);
    EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
    r.f.player = {5.5, -7};
    EXPECT_EQ(r.step(0.1), Outcome::None);
    EXPECT_EQ(r.c.state, State::Hidden);
    EXPECT_EQ(r.c.gap, infinity);
    EXPECT_FALSE(r.c.alert);
    EXPECT_NEAR(r.c.now, 0.1, 1e-9);
    EXPECT_NEAR(r.c.ghost.x, 7.5, 1e-9);
    EXPECT_EQ(r.step(0.0), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_NEAR(r.c.ghost.x, 12.0, 1e-9);
    EXPECT_NEAR(r.c.ghost.z, -7.0, 1e-9);
    EXPECT_NEAR(r.c.gap, 6.5, 1e-6);
    EXPECT_NEAR(r.c.now, 0.1, 1e-9);
    EXPECT_EQ(r.c.shots, 0);
}

TEST(GhostState, PauseHoldsTimeAndDropsBufferedShot) {
    Scenario r(123, 2, {2, -7});
    r.step(0.0);
    r.step(2.99);
    ASSERT_EQ(r.c.shots, 0);
    r.f.paused = true;
    EXPECT_EQ(r.step(10.0, true), Outcome::None);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_NEAR(r.c.now, 2.99, 1e-9);
    EXPECT_EQ(r.c.shots, 0);
    r.f.paused = false;
    EXPECT_EQ(r.step(0.01, true), Outcome::None);
    EXPECT_NEAR(r.c.now, 2.99, 1e-9);
    EXPECT_EQ(r.c.shots, 0);
    EXPECT_EQ(r.c.state, State::Watch);
    EXPECT_EQ(r.step(0.01, true), Outcome::None);
    EXPECT_NEAR(r.c.now, 3.0, 1e-9);
    EXPECT_EQ(r.c.shots, 1);
    EXPECT_FALSE(r.c.alert);
    EXPECT_EQ(r.c.dialogue.visible, Cue::Photo);
    EXPECT_EQ(r.c.state, State::Watch);
}

TEST(GhostState, PowerClueOverridesOnlyFirstEffectInChapterThree) {
    Scenario r(123, 3, {11, -6.6});
    r.step(0.0);
    r.step(1.5, true);
    ASSERT_EQ(r.c.shots, 1);
    ASSERT_EQ(r.c.dialogue.visible, Cue::Warning);
    r.step(20.0);
    ASSERT_EQ(r.c.shots, 0);
    r.step(0.0, true);
    r.step(0.8, true);
    ASSERT_EQ(r.c.state, State::Approach);
    r.f.powerClue = true;
    r.step(0.5);
    r.step(0.4);
    EXPECT_EQ(r.c.state, State::Disturb);
    EXPECT_EQ(r.w.toggles, 1);
    EXPECT_TRUE(r.w.lit);
    EXPECT_EQ(r.c.effects.temporary, "BSMT_Fixture_Hub_379");
    EXPECT_EQ(r.c.dialogue.visible, Cue::Basement);
    EXPECT_EQ(r.c.dialogue.played.size(), 2u);
    EXPECT_TRUE(r.c.dialogue.played.count(Cue::Warning));
    EXPECT_TRUE(r.c.dialogue.played.count(Cue::Basement));
    EXPECT_NEAR(r.c.now, 23.2, 1e-9);
    EXPECT_NEAR(r.c.effects.expiry, 26.2, 1e-9);
    EXPECT_NEAR(r.c.effects.next, 29.2, 1e-9);
    r.step(1.0);
    EXPECT_EQ(r.c.state, State::Watch);
    r.step(20.0);
    EXPECT_EQ(r.w.toggles, 2);
    EXPECT_FALSE(r.w.lit);
    EXPECT_EQ(r.c.dialogue.visible, Cue::None);
    r.c.ghost = {17.0, -6.6};
    r.f.powerClue = false;
    r.step(0.0, true);
    EXPECT_EQ(r.c.shots, 1);
    r.step(0.8, true);
    EXPECT_EQ(r.c.state, State::Approach);
    r.step(1.0);
    EXPECT_EQ(r.c.state, State::Disturb);
    EXPECT_EQ(r.w.toggles, 3);
    EXPECT_TRUE(r.w.lit);
    EXPECT_EQ(r.c.dialogue.visible, Cue::Light);
    EXPECT_EQ(r.c.dialogue.played.size(), 3u);
    EXPECT_EQ(r.c.dialogue.played.count(Cue::Basement), 1u);
    EXPECT_EQ(r.c.dialogue.played.count(Cue::Light), 1u);
    EXPECT_NEAR(r.c.ghost.x, 15.6, 1e-6);
    EXPECT_NEAR(r.c.gap, 4.6, 1e-6);
}
