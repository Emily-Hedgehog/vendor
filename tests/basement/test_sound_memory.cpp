#include <gtest/gtest.h>

#include "qa_support.h"
#include "basement/anomaly_system.h"
#include "adapter.h"

#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {
using basement::ActionStatus; using basement::AnomalyStatus;
using basement::PuzzleActionType;

struct SoundFake : repairs::SoundPort {
    std::vector<std::pair<std::string, std::string>> plays; int stops = 0;

    void play(const std::string& rewardId, const std::string& cue) override {
        plays.emplace_back(rewardId, cue); }

    void stop() override { ++stops; } };

struct AnomalyFixture {
    exploration::MemoryExplorationRepository repository; exploration::ExplorationService exploration;
    basement::BasementAnomalySystem system;

    AnomalyFixture()
        : exploration(exploration::load_config_file(
                          qa::source_string("exploration/config/collectibles.json")),
                      &repository),
          system(basement::load_basement_config_file(
                     qa::source_string("basement/config/anomalies.json")),
                 exploration) { } };

basement::PuzzleAction actionFor(const basement::AnomalyDefinition& def,
                                 const basement::PuzzleStepDefinition& step) {
    const bool numeric = step.action == PuzzleActionType::TuneFrequency ||
                         step.action == PuzzleActionType::SetClock; basement::PuzzleAction action;
    action.anomalyId = def.id; action.type = step.action;
    action.key = step.key; action.value = numeric ? step.value : 0.0;
    return action; }

void resolveAll(basement::BasementAnomalySystem& system) {
    for (const auto& def : system.config().anomalies)
        for (std::size_t i = 0; i < def.steps.size(); ++i) {
            const auto result = system.perform(actionFor(def, def.steps[i]));
            if (i + 1 == def.steps.size())
                ASSERT_EQ(result.status, ActionStatus::AnomalyResolved) << def.id;
            else
                ASSERT_EQ(result.status, ActionStatus::StepCompleted) << def.id; } }

void tickFor(repairs::Playback& playback, float delta, int times) {
    for (int i = 0; i < times; ++i)
        playback.tick(delta); }

const exploration::ItemDefinition& item(const exploration::ItemCatalog& catalog,
                                        const std::string& id) {
    const auto* found = catalog.find(id); EXPECT_NE(found, nullptr) << id;
    return *found; } } // namespace

TEST(SoundMemory, PlaybackIgnoresNonMemoryClueDefinitions) {
    AnomalyFixture fixture; const auto& catalog = fixture.exploration.catalog();
    const auto& photo = item(catalog, "photo_childhood"); const auto& clue = item(catalog, "clue_music_box");
    SoundFake sound; repairs::Playback playback;
    playback.bind(&sound); playback.play(photo);
    EXPECT_TRUE(sound.plays.empty()); EXPECT_TRUE(playback.subtitle.empty());
    playback.play(clue); ASSERT_EQ(sound.plays.size(), 1u);
    EXPECT_EQ(sound.plays[0].first, "clue_music_box"); EXPECT_EQ(sound.plays[0].second, clue.audioCue);
    const std::string subtitle = playback.subtitle; EXPECT_FALSE(subtitle.empty());
    playback.play(photo); EXPECT_EQ(sound.plays.size(), 1u);
    EXPECT_EQ(playback.subtitle, subtitle); playback.stop();
    EXPECT_EQ(sound.stops, 1); }

TEST(SoundMemory, PlaybackForwardsCatalogCueForEveryMemoryClue) {
    AnomalyFixture fixture; int clues = 0;
    for (const auto& definition : fixture.exploration.catalog().items()) {
        if (definition.category != exploration::ItemCategory::MemoryClue)
            continue;
        ++clues; SoundFake sound;
        repairs::Playback playback; playback.bind(&sound);
        playback.play(definition); ASSERT_EQ(sound.plays.size(), 1u) << definition.id;
        EXPECT_EQ(sound.plays[0].first, definition.id); EXPECT_EQ(sound.plays[0].second, definition.audioCue);
        EXPECT_FALSE(definition.audioCue.empty()) << definition.id;
        EXPECT_EQ(playback.subtitle,
                  "「" + definition.name + "」  " + definition.viewText) << definition.id; }
    EXPECT_EQ(clues, 11); }

TEST(SoundMemory, PlaybackSubtitleClearsAfterTwelveSeconds) {
    AnomalyFixture fixture; SoundFake sound;
    repairs::Playback playback; playback.bind(&sound);
    playback.play(item(fixture.exploration.catalog(), "sound_unanswered_phone")); tickFor(playback, 0.1f, 119);
    EXPECT_FALSE(playback.subtitle.empty()); playback.tick(0.5f);
    EXPECT_TRUE(playback.subtitle.empty()); playback.tick(0.5f);
    EXPECT_TRUE(playback.subtitle.empty()); }

TEST(SoundMemory, PlaybackTickClampsLargeAndNegativeDelta) {
    AnomalyFixture fixture; SoundFake sound;
    repairs::Playback playback; playback.bind(&sound);
    playback.play(item(fixture.exploration.catalog(), "sound_dragging")); playback.tick(-1000.0f);
    EXPECT_FALSE(playback.subtitle.empty()); tickFor(playback, 10.0f, 70);
    EXPECT_FALSE(playback.subtitle.empty()); tickFor(playback, 10.0f, 20);
    EXPECT_TRUE(playback.subtitle.empty()); EXPECT_EQ(sound.stops, 0);
    playback.stop();
    EXPECT_EQ(sound.stops, 1); }

TEST(SoundMemory, PlaybackTickZeroDoesNotAdvance) {
    AnomalyFixture fixture; SoundFake sound;
    repairs::Playback playback; playback.bind(&sound);
    playback.play(item(fixture.exploration.catalog(), "sound_scream_cut")); tickFor(playback, 0.0f, 200);
    EXPECT_FALSE(playback.subtitle.empty()); tickFor(playback, 0.1f, 119);
    EXPECT_FALSE(playback.subtitle.empty()); tickFor(playback, 0.1f, 1);
    EXPECT_TRUE(playback.subtitle.empty()); }

TEST(SoundMemory, PlaybackStopBeforeAnyPlayIsNoOp) {
    SoundFake sound; repairs::Playback playback;
    playback.bind(&sound); playback.stop();
    playback.stop(); EXPECT_EQ(sound.stops, 0);
    EXPECT_TRUE(sound.plays.empty());
    EXPECT_TRUE(playback.subtitle.empty()); }

TEST(SoundMemory, PlaybackStopIsIdempotentAndCallsNativeOnce) {
    AnomalyFixture fixture; SoundFake sound;
    repairs::Playback playback; playback.bind(&sound);
    playback.play(item(fixture.exploration.catalog(), "sound_rainy_argument")); ASSERT_EQ(sound.plays.size(), 1u);
    playback.stop(); EXPECT_EQ(sound.stops, 1);
    EXPECT_TRUE(playback.subtitle.empty()); playback.stop();
    playback.stop(); EXPECT_EQ(sound.stops, 1);
    playback.play(item(fixture.exploration.catalog(), "sound_glass_break")); EXPECT_EQ(sound.plays.size(), 2u);
    playback.stop();
    EXPECT_EQ(sound.stops, 2); }

TEST(SoundMemory, PlaybackStopAfterSubtitleExpiredStillStopsNative) {
    AnomalyFixture fixture; SoundFake sound;
    repairs::Playback playback; playback.bind(&sound);
    playback.play(item(fixture.exploration.catalog(), "sound_locked_outside")); tickFor(playback, 0.1f, 120);
    EXPECT_TRUE(playback.subtitle.empty()); EXPECT_EQ(sound.stops, 0);
    playback.stop(); EXPECT_EQ(sound.stops, 1);
    playback.stop();
    EXPECT_EQ(sound.stops, 1); }

TEST(SoundMemory, PlaybackPlayRestartsTwelveSecondSubtitle) {
    AnomalyFixture fixture; const auto& clue = item(fixture.exploration.catalog(), "sound_reversed_lullaby");
    SoundFake sound; repairs::Playback playback;
    playback.bind(&sound); playback.play(clue);
    tickFor(playback, 0.1f, 60); EXPECT_FALSE(playback.subtitle.empty());
    playback.play(clue); EXPECT_EQ(sound.plays.size(), 2u);
    EXPECT_EQ(playback.subtitle, "「" + clue.name + "」  " + clue.viewText); tickFor(playback, 0.1f, 60);
    EXPECT_FALSE(playback.subtitle.empty()); tickFor(playback, 0.1f, 60);
    EXPECT_TRUE(playback.subtitle.empty()); }

TEST(SoundMemory, PlaybackUnboundSoundPortIsSafe) {
    AnomalyFixture fixture; repairs::Playback playback;
    playback.play(item(fixture.exploration.catalog(), "sound_emergency_dial")); EXPECT_FALSE(playback.subtitle.empty());
    tickFor(playback, 0.1f, 120); EXPECT_TRUE(playback.subtitle.empty());
    playback.stop(); playback.stop();
    EXPECT_TRUE(playback.subtitle.empty()); }

TEST(SoundMemory, PlaybackPlayAfterStopRestartsSubtitleAndNative) {
    AnomalyFixture fixture; const auto& clue = item(fixture.exploration.catalog(), "clue_stopped_clock");
    SoundFake sound; repairs::Playback playback;
    playback.bind(&sound); playback.play(clue);
    tickFor(playback, 0.1f, 60); playback.stop();
    EXPECT_TRUE(playback.subtitle.empty()); EXPECT_EQ(sound.stops, 1);
    playback.play(clue); EXPECT_EQ(sound.plays.size(), 2u);
    EXPECT_EQ(sound.plays[1].second, clue.audioCue); EXPECT_EQ(playback.subtitle, "「" + clue.name + "」  " + clue.viewText);
    tickFor(playback, 0.1f, 60); EXPECT_FALSE(playback.subtitle.empty());
    playback.stop();
    EXPECT_EQ(sound.stops, 2); }

TEST(SoundMemory, BasementResolvesAllRewardsIntoInventory) {
    AnomalyFixture fixture; fixture.system.enterBasement();
    resolveAll(fixture.system); EXPECT_EQ(fixture.system.resolvedCount(), 11u);
    EXPECT_TRUE(fixture.system.taskComplete()); EXPECT_TRUE(fixture.system.escapeUnlocked());
    EXPECT_EQ(fixture.exploration.inventory().size(), 11u); EXPECT_EQ(fixture.exploration.progress().clueCollected, 11u);
    EXPECT_EQ(fixture.exploration.progress().totalItems, 23u);
    for (const auto& def : fixture.system.config().anomalies) {
        EXPECT_EQ(fixture.system.state(def.id)->status, AnomalyStatus::Resolved) << def.id; EXPECT_TRUE(fixture.exploration.inventory().contains(def.rewardItemId)) << def.id;
        const auto* entry = fixture.exploration.inventory().find(def.rewardItemId); ASSERT_NE(entry, nullptr) << def.id;
        EXPECT_EQ(entry->category, exploration::ItemCategory::MemoryClue) << def.id;
        EXPECT_EQ(entry->group, exploration::ItemGroup::MemoryClue) << def.id; }
    bool taskEvent = false;
    for (const auto& event : fixture.system.drainEvents())
        if (event.type == basement::BasementEventType::TaskCompleted)
            taskEvent = true;
    EXPECT_TRUE(taskEvent); }

TEST(SoundMemory, BasementRewardCatalogEntriesAreSealedMemoryClues) {
    AnomalyFixture fixture; const auto& catalog = fixture.exploration.catalog();
    std::set<std::string> rewards;
    for (const auto& def : fixture.system.config().anomalies) {
        const auto* definition = catalog.find(def.rewardItemId); ASSERT_NE(definition, nullptr) << def.id;
        EXPECT_EQ(definition->category, exploration::ItemCategory::MemoryClue) << def.id; EXPECT_EQ(definition->chapter, exploration::Chapter::Sealed) << def.id;
        EXPECT_FALSE(definition->audioCue.empty()) << def.id; EXPECT_FALSE(definition->name.empty()) << def.id;
        EXPECT_FALSE(definition->viewText.empty()) << def.id;
        EXPECT_TRUE(rewards.insert(def.rewardItemId).second) << def.id; }
    EXPECT_EQ(rewards.size(), 11u); }

TEST(SoundMemory, CollectedRewardsPlayThroughCatalogCuesAndSubtitles) {
    AnomalyFixture fixture; fixture.system.enterBasement();
    resolveAll(fixture.system); SoundFake sound;
    repairs::Playback playback; playback.bind(&sound);
    int played = 0;
    for (const auto& def : fixture.system.config().anomalies) {
        const auto& clue = item(fixture.exploration.catalog(), def.rewardItemId); playback.play(clue);
        ++played; ASSERT_EQ(sound.plays.size(), static_cast<std::size_t>(played)) << def.id;
        EXPECT_EQ(sound.plays.back().first, clue.id); EXPECT_EQ(sound.plays.back().second, clue.audioCue);
        EXPECT_EQ(playback.subtitle, "「" + clue.name + "」  " + clue.viewText); }
    EXPECT_EQ(played, 11); tickFor(playback, 0.1f, 120);
    EXPECT_TRUE(playback.subtitle.empty()); }

TEST(SoundMemory, MemoryClueCatalogInvariants) {
    AnomalyFixture fixture; const auto& catalog = fixture.exploration.catalog();
    int clues = 0; int growth = 0;
    std::set<std::string> cues; std::set<std::string> clueIds;
    for (const auto& definition : catalog.items()) {
        if (definition.category == exploration::ItemCategory::MemoryClue) {
            ++clues; EXPECT_EQ(definition.chapter, exploration::Chapter::Sealed) << definition.id;
            EXPECT_FALSE(definition.audioCue.empty()) << definition.id; EXPECT_TRUE(cues.insert(definition.audioCue).second) << definition.id;
            clueIds.insert(definition.id); }
        else {
            ++growth;
            EXPECT_EQ(definition.chapter, exploration::Chapter::Memories) << definition.id; } }
    EXPECT_EQ(cues.size(), 11u); EXPECT_EQ(clues, 11);
    EXPECT_EQ(growth, 12); EXPECT_EQ(catalog.size(), 23u);
    std::set<std::string> rewards;
    for (const auto& def : fixture.system.config().anomalies)
        rewards.insert(def.rewardItemId);
    EXPECT_EQ(rewards, clueIds); }

TEST(SoundMemory, RepeatedRewardPickupDoesNotDuplicateInventory) {
    AnomalyFixture fixture; fixture.system.enterBasement();
    resolveAll(fixture.system); fixture.system.drainEvents();
    fixture.exploration.drainEvents();
    for (const auto& def : fixture.system.config().anomalies) {
        const auto repeated =
            fixture.exploration.pickUp(qa::candidate("duplicate_" + def.id, def.rewardItemId)); EXPECT_EQ(repeated.status, exploration::PickupStatus::AlreadyCollected) << def.id;
        EXPECT_EQ(fixture.exploration.inventory().size(), 11u) << def.id;
        EXPECT_EQ(fixture.exploration.progress().clueCollected, 11u) << def.id; }
    EXPECT_TRUE(fixture.system.drainEvents().empty());
    EXPECT_TRUE(fixture.exploration.drainEvents().empty()); }

TEST(SoundMemory, RetryRewardAfterResolutionIsRejected) {
    AnomalyFixture fixture; fixture.system.enterBasement();
    resolveAll(fixture.system); fixture.system.drainEvents();
    for (const auto& def : fixture.system.config().anomalies) {
        const auto retry = fixture.system.retryReward(def.id); EXPECT_EQ(retry.status, ActionStatus::AlreadyResolved) << def.id;
        EXPECT_EQ(retry.message, "奖励已经领取。");
        EXPECT_EQ(retry.anomalyId, def.id); }
    EXPECT_EQ(fixture.exploration.inventory().size(), 11u);
    EXPECT_TRUE(fixture.system.drainEvents().empty()); }

TEST(SoundMemory, RewardPersistenceFailureLeavesCluePendingThenRetry) {
    AnomalyFixture fixture; fixture.system.enterBasement();
    fixture.system.drainEvents(); fixture.repository.setFailSaves(true);
    const auto* def = fixture.system.definition("music_box"); ASSERT_NE(def, nullptr);
    ASSERT_EQ(def->steps.size(), 2u);
    const auto first = fixture.system.perform(actionFor(*def, def->steps[0]));
    EXPECT_EQ(first.status, ActionStatus::StepCompleted);
    auto events = fixture.system.drainEvents(); ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].type, basement::BasementEventType::StepCompleted);
    EXPECT_EQ(events[0].stepId, def->steps[0].id);
    const auto failed = fixture.system.perform(actionFor(*def, def->steps[1])); EXPECT_EQ(failed.status, ActionStatus::RewardPersistenceFailed);
    EXPECT_EQ(failed.message, "谜题已完成，但存档失败，记忆声片尚未回收；请重试。"); EXPECT_EQ(failed.nextHint, "谜题已完成，等待回收记忆声片。");
    EXPECT_EQ(fixture.system.state("music_box")->status, AnomalyStatus::Active); EXPECT_EQ(fixture.system.state("music_box")->completedSteps.size(), 2u);
    EXPECT_FALSE(fixture.exploration.inventory().contains("clue_music_box")); EXPECT_EQ(fixture.system.resolvedCount(), 0u);
    events = fixture.system.drainEvents(); ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].type, basement::BasementEventType::StepCompleted);
    EXPECT_EQ(events[0].stepId, def->steps[1].id);

    fixture.repository.setFailSaves(false); const auto retry = fixture.system.retryReward("music_box");
    EXPECT_EQ(retry.status, ActionStatus::AnomalyResolved); EXPECT_EQ(fixture.system.state("music_box")->status, AnomalyStatus::Resolved);
    EXPECT_TRUE(fixture.exploration.inventory().contains("clue_music_box")); events = fixture.system.drainEvents();
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].type, basement::BasementEventType::AnomalyResolved); SoundFake sound;
    repairs::Playback playback; playback.bind(&sound);
    playback.play(item(fixture.exploration.catalog(), "clue_music_box")); ASSERT_EQ(sound.plays.size(), 1u);
    EXPECT_EQ(sound.plays[0].second, "clue_music_box");
    EXPECT_FALSE(playback.subtitle.empty()); }

TEST(SoundMemory, RewardInventoryFullLeavesCluePendingThenRetry) {
    exploration::ExplorationConfig config =
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")); config.inventoryCapacity = 1;
    exploration::ExplorationService exploration(config);
    basement::BasementAnomalySystem system(
        basement::load_basement_config_file(qa::source_string("basement/config/anomalies.json")),
        exploration); ASSERT_TRUE(exploration.pickUp(qa::candidate("filler", "photo_childhood")).succeeded());
    system.enterBasement(); system.drainEvents();
    const auto* def = system.definition("music_box"); ASSERT_NE(def, nullptr);
    ASSERT_EQ(def->steps.size(), 2u);
    EXPECT_EQ(system.perform(actionFor(*def, def->steps[0])).status, ActionStatus::StepCompleted);
    const auto failed = system.perform(actionFor(*def, def->steps[1])); EXPECT_EQ(failed.status, ActionStatus::RewardInventoryFull);
    EXPECT_EQ(failed.message, "谜题已完成，但背包已满，无法回收记忆声片；腾出空间后重试。"); EXPECT_EQ(system.state("music_box")->status, AnomalyStatus::Active);
    EXPECT_EQ(system.state("music_box")->completedSteps.size(), 2u); EXPECT_FALSE(exploration.inventory().contains("clue_music_box"));
    EXPECT_EQ(system.resolvedCount(), 0u); EXPECT_EQ(system.retryReward("music_box").status, ActionStatus::RewardInventoryFull);
    exploration.reset(); const auto retry = system.retryReward("music_box");
    EXPECT_EQ(retry.status, ActionStatus::AnomalyResolved); EXPECT_EQ(system.state("music_box")->status, AnomalyStatus::Resolved);
    EXPECT_EQ(exploration.inventory().size(), 1u); EXPECT_TRUE(exploration.inventory().contains("clue_music_box"));
    SoundFake sound; repairs::Playback playback;
    playback.bind(&sound); const auto* clue = exploration.catalog().find("clue_music_box");
    ASSERT_NE(clue, nullptr);
    playback.play(*clue); ASSERT_EQ(sound.plays.size(), 1u);
    EXPECT_EQ(sound.plays[0].second, clue->audioCue);
    EXPECT_FALSE(playback.subtitle.empty()); }

TEST(SoundMemory, RepeatedPlaybackOfCollectedClueResetsSubtitleAndCue) {
    AnomalyFixture fixture; fixture.system.enterBasement();
    resolveAll(fixture.system); fixture.system.drainEvents();
    fixture.exploration.drainEvents(); const auto* clue = fixture.exploration.catalog().find("sound_confession_tape");
    ASSERT_NE(clue, nullptr);
    ASSERT_TRUE(fixture.exploration.inventory().contains("sound_confession_tape"));
    SoundFake sound; repairs::Playback playback;
    playback.bind(&sound); const std::string expected = "「" + clue->name + "」  " + clue->viewText;
    playback.play(*clue); ASSERT_EQ(sound.plays.size(), 1u);
    EXPECT_EQ(sound.plays[0].first, clue->id); EXPECT_EQ(sound.plays[0].second, clue->audioCue);
    EXPECT_EQ(playback.subtitle, expected); tickFor(playback, 0.1f, 60);
    EXPECT_FALSE(playback.subtitle.empty()); playback.play(*clue);
    ASSERT_EQ(sound.plays.size(), 2u);
    EXPECT_EQ(sound.plays[1], sound.plays[0]); EXPECT_EQ(playback.subtitle, expected);
    tickFor(playback, 0.1f, 60); EXPECT_FALSE(playback.subtitle.empty());
    tickFor(playback, 0.1f, 60); EXPECT_TRUE(playback.subtitle.empty());
    playback.stop(); EXPECT_EQ(sound.stops, 1);
    playback.play(*clue); ASSERT_EQ(sound.plays.size(), 3u);
    EXPECT_EQ(sound.plays[2].second, clue->audioCue);
    EXPECT_EQ(playback.subtitle, expected); }
