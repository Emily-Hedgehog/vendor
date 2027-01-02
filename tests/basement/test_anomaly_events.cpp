#include <gtest/gtest.h>

#include "qa_support.h"
#include "basement/anomaly_system.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace {
using basement::ActionStatus; using basement::AnomalyCategory; using basement::AnomalyStatus; using basement::BasementEventType; using basement::PuzzleActionType;

struct AnomalyFixture {
    exploration::ExplorationConfig explorationConfig =
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json"));
    basement::BasementConfig config =
        basement::load_basement_config_file(qa::source_string("basement/config/anomalies.json")); exploration::ExplorationService exploration{explorationConfig};
    basement::BasementAnomalySystem system{config, exploration}; };

basement::PuzzleAction action(const std::string& id, PuzzleActionType type,
                              const std::string& key = "", double value = 0.0) {
    basement::PuzzleAction result; result.anomalyId = id; result.type = type; result.key = key;
    result.value = value; return result; }
basement::PuzzleAction actionFor(const basement::AnomalyDefinition& def,
                                 const basement::PuzzleStepDefinition& step) {
    const bool numeric = step.action == PuzzleActionType::TuneFrequency ||
                         step.action == PuzzleActionType::SetClock;
    return action(def.id, step.action, step.key, numeric ? step.value : 0.0); }
void resolveAnomaly(basement::BasementAnomalySystem& system, const std::string& id) {
    const auto* def = system.definition(id); ASSERT_NE(def, nullptr) << id;
    ASSERT_FALSE(def->steps.empty()) << id;
    for (std::size_t i = 0; i < def->steps.size(); ++i) {
        const auto result = system.perform(actionFor(*def, def->steps[i]));
        if (i + 1 == def->steps.size())
            ASSERT_EQ(result.status, ActionStatus::AnomalyResolved) << id;
        else
            ASSERT_EQ(result.status, ActionStatus::StepCompleted) << id << "/" << def->steps[i].id; } }
void resolveAll(basement::BasementAnomalySystem& system) {
    for (const auto& def : system.config().anomalies) resolveAnomaly(system, def.id); }
std::vector<BasementEventType> eventTypes(const std::vector<basement::BasementEvent>& events) {
    std::vector<BasementEventType> types; for (const auto& event : events) types.push_back(event.type);
    return types; }
bool hasActivation(const std::vector<basement::BasementEvent>& events, const std::string& id) {
    for (const auto& event : events)
        if (event.type == BasementEventType::AnomalyActivated && event.anomalyId == id) return true;
    return false; }
const std::vector<std::string>& rootIds() {
    static const std::vector<std::string> ids = {
        "breaker", "music_box", "phone_ringing", "photo_changed", "clock_stopped"};
    return ids; }
const std::vector<std::string>& firstTenIds() {
    static const std::vector<std::string> ids = {
        "breaker", "music_box", "phone_ringing", "photo_changed", "clock_stopped",
        "furniture_shift", "radio_auto", "vent_scream", "storage_locked", "emergency_call"};
    return ids; } } // namespace

TEST(BasementAnomalyEvents, ActualConfigContainsAllElevenAnomalies) {
    const auto config = basement::load_basement_config_file(
        qa::source_string("basement/config/anomalies.json")); EXPECT_EQ(config.schemaVersion, 1u); ASSERT_EQ(config.anomalies.size(), 11u);
    ASSERT_EQ(config.taskRequiredAnomalies.size(), 11u);
    const std::set<std::string> expected = {
        "breaker", "music_box", "phone_ringing", "photo_changed", "clock_stopped",
        "furniture_shift", "radio_auto", "vent_scream", "storage_locked",
        "emergency_call", "confession_tape"}; std::set<std::string> actual, rewards;
    for (const auto& def : config.anomalies) {
        actual.insert(def.id); EXPECT_FALSE(def.id.empty()); EXPECT_FALSE(def.name.empty()); EXPECT_FALSE(def.description.empty()); EXPECT_FALSE(def.steps.empty());
        EXPECT_TRUE(rewards.insert(def.rewardItemId).second) << def.id; }
    EXPECT_EQ(actual, expected); EXPECT_EQ(rewards.size(), 11u);
    for (const auto& id : config.taskRequiredAnomalies) EXPECT_EQ(actual.count(id), 1u) << id; }

TEST(BasementAnomalyEvents, ActualConfigCoversAllCategoriesAndActionKinds) {
    const auto config = basement::load_basement_config_file(
        qa::source_string("basement/config/anomalies.json"));
    const std::map<AnomalyCategory, std::string> names = {
        {AnomalyCategory::Electrical, "electrical"},
        {AnomalyCategory::ObjectDisplacement, "object_displacement"},
        {AnomalyCategory::Communication, "communication"},
        {AnomalyCategory::AccessLock, "access_lock"},
        {AnomalyCategory::MediaPlayback, "media_playback"},
        {AnomalyCategory::PhotoEvidence, "photo_evidence"},
        {AnomalyCategory::Timepiece, "timepiece"},
        {AnomalyCategory::Environmental, "environmental"}}; std::set<std::string> categories, actions;
    for (const auto& def : config.anomalies) {
        ASSERT_EQ(names.count(def.category), 1u);
        EXPECT_EQ(std::string(basement::to_string(def.category)), names.at(def.category)); categories.insert(basement::to_string(def.category));
        for (const auto& step : def.steps) actions.insert(basement::to_string(step.action)); }
    EXPECT_EQ(categories.size(), 8u);
    EXPECT_EQ(actions, (std::set<std::string>{
                           "collect_part", "install_part", "place_object", "dial_number",
                           "collect_fragment", "unlock_code", "tune_frequency", "take_photo",
                           "set_clock", "wind_crank", "capture_sound", "insert_tape"})); EXPECT_STREQ(basement::to_string(AnomalyStatus::Locked), "locked");
    EXPECT_STREQ(basement::to_string(AnomalyStatus::Active), "active");
    EXPECT_STREQ(basement::to_string(AnomalyStatus::Resolved), "resolved"); }

TEST(BasementAnomalyEvents, ActualTriggerGraphRequiresExpectedAnomalies) {
    const auto config = basement::load_basement_config_file(
        qa::source_string("basement/config/anomalies.json"));
    const std::map<std::string, std::vector<std::string>> expected = {
        {"breaker", {}}, {"music_box", {}}, {"phone_ringing", {}}, {"photo_changed", {}},
        {"clock_stopped", {}}, {"furniture_shift", {"breaker"}}, {"radio_auto", {"breaker"}},
        {"vent_scream", {"breaker", "photo_changed"}},
        {"storage_locked", {"breaker", "furniture_shift"}},
        {"emergency_call", {"phone_ringing", "radio_auto"}},
        {"confession_tape", {"breaker", "music_box", "phone_ringing", "photo_changed",
                             "clock_stopped", "furniture_shift", "radio_auto", "vent_scream",
                             "storage_locked", "emergency_call"}}}; ASSERT_EQ(expected.size(), config.anomalies.size());
    for (const auto& def : config.anomalies) {
        ASSERT_EQ(expected.count(def.id), 1u) << def.id;
        EXPECT_EQ(def.trigger.requiredCompleted, expected.at(def.id)) << def.id;
        EXPECT_EQ(def.trigger.minimumResolvedAnomalies, 0u) << def.id; } }

TEST(BasementAnomalyEvents, InitialStateIsLockedAndUnentered) {
    AnomalyFixture fixture; EXPECT_FALSE(fixture.system.entered()); EXPECT_FALSE(fixture.system.taskComplete());
    EXPECT_FALSE(fixture.system.escapeUnlocked()); EXPECT_FALSE(fixture.system.escaped()); EXPECT_EQ(fixture.system.resolvedCount(), 0u);
    EXPECT_TRUE(fixture.system.activeAnomalies().empty()); EXPECT_TRUE(fixture.system.drainEvents().empty());
    ASSERT_EQ(fixture.system.states().size(), 11u);
    for (const auto& def : fixture.config.anomalies) {
        ASSERT_NE(fixture.system.definition(def.id), nullptr) << def.id;
        const auto* state = fixture.system.state(def.id); ASSERT_NE(state, nullptr) << def.id;
        EXPECT_EQ(state->status, AnomalyStatus::Locked) << def.id; EXPECT_TRUE(state->completedSteps.empty()) << def.id;
        EXPECT_EQ(state->failedAttempts, 0u) << def.id;
        EXPECT_EQ(fixture.system.currentHint(def.id), "异常尚未触发：请先解决其他异常。") << def.id; }
    EXPECT_EQ(fixture.system.currentHint("not_an_anomaly"), "未知异常。"); }

TEST(BasementAnomalyEvents, EnterActivatesRootsAndEmitsEventsInConfigOrder) {
    AnomalyFixture fixture; fixture.system.enterBasement(); EXPECT_TRUE(fixture.system.entered());
    const auto events = fixture.system.drainEvents(); ASSERT_EQ(events.size(), 6u);
    EXPECT_EQ(events[0].type, BasementEventType::Entered); EXPECT_TRUE(events[0].anomalyId.empty());
    EXPECT_EQ(events[0].message, "进入地下室，异常开始出现。");
    for (std::size_t i = 0; i < rootIds().size(); ++i) {
        const auto& def = *fixture.system.definition(rootIds()[i]); const auto& event = events[i + 1];
        EXPECT_EQ(event.type, BasementEventType::AnomalyActivated); EXPECT_EQ(event.anomalyId, rootIds()[i]); EXPECT_EQ(event.message, "异常出现：" + def.name);
        EXPECT_EQ(fixture.system.state(rootIds()[i])->status, AnomalyStatus::Active); }
    EXPECT_EQ(fixture.system.activeAnomalies(), rootIds()); EXPECT_EQ(fixture.system.state("furniture_shift")->status, AnomalyStatus::Locked);
    EXPECT_TRUE(fixture.system.drainEvents().empty()); }

TEST(BasementAnomalyEvents, EnterBasementIsIdempotent) {
    AnomalyFixture fixture; fixture.system.enterBasement();
    const auto firstEvents = fixture.system.drainEvents(); const auto firstActive = fixture.system.activeAnomalies();
    fixture.system.enterBasement(); fixture.system.enterBasement(); EXPECT_TRUE(fixture.system.entered()); EXPECT_TRUE(fixture.system.drainEvents().empty());
    EXPECT_EQ(fixture.system.activeAnomalies(), firstActive); EXPECT_EQ(firstEvents.size(), 6u); EXPECT_EQ(fixture.system.resolvedCount(), 0u);
    for (const auto& id : rootIds())
        EXPECT_EQ(fixture.system.state(id)->status, AnomalyStatus::Active); }

TEST(BasementAnomalyEvents, PerformBeforeEnterAndOnLockedAnomaliesIsRejected) {
    AnomalyFixture fixture;
    const auto before = fixture.system.perform(
        action("breaker", PuzzleActionType::CollectPart, "fuse_01")); EXPECT_EQ(before.status, ActionStatus::NotEntered);
    EXPECT_EQ(before.message, "尚未进入地下室。"); EXPECT_EQ(fixture.system.state("breaker")->status, AnomalyStatus::Locked);
    EXPECT_TRUE(fixture.system.drainEvents().empty()); EXPECT_EQ(fixture.system.retryReward("breaker").status, ActionStatus::NotEntered);
    fixture.system.enterBasement(); fixture.system.drainEvents();
    const auto locked = fixture.system.perform(
        action("furniture_shift", PuzzleActionType::PlaceObject, "dining_chair_head")); EXPECT_EQ(locked.status, ActionStatus::NotActive);
    EXPECT_EQ(locked.message, "异常尚未触发：前置条件未满足。"); EXPECT_EQ(locked.nextHint, "异常尚未触发：请先解决其他异常。");
    EXPECT_EQ(fixture.system.state("furniture_shift")->failedAttempts, 0u); EXPECT_TRUE(fixture.system.state("furniture_shift")->completedSteps.empty());
    EXPECT_TRUE(fixture.system.drainEvents().empty()); const auto retry = fixture.system.retryReward("furniture_shift");
    EXPECT_EQ(retry.status, ActionStatus::NotActive);
    EXPECT_EQ(retry.message, "异常尚未完成到可领取奖励的状态。"); }

TEST(BasementAnomalyEvents, UnknownAnomalyQueriesReturnNullOrUnknown) {
    AnomalyFixture fixture; EXPECT_EQ(fixture.system.definition("missing"), nullptr);
    EXPECT_EQ(fixture.system.state("missing"), nullptr); EXPECT_EQ(fixture.system.currentHint("missing"), "未知异常。");
    fixture.system.enterBasement(); fixture.system.drainEvents();
    const auto result = fixture.system.perform(
        action("missing", PuzzleActionType::CollectPart, "x")); EXPECT_EQ(result.status, ActionStatus::UnknownAnomaly);
    EXPECT_EQ(result.anomalyId, "missing"); EXPECT_EQ(result.message, "未知异常：missing"); const auto retry = fixture.system.retryReward("missing");
    EXPECT_EQ(retry.status, ActionStatus::UnknownAnomaly); EXPECT_EQ(retry.message, "未知异常：missing");
    EXPECT_TRUE(fixture.system.drainEvents().empty()); }

TEST(BasementAnomalyEvents, WrongActionsIncrementFailedAttemptsWithoutEvents) {
    AnomalyFixture fixture; fixture.system.enterBasement(); fixture.system.drainEvents();
    const auto wrongKey = fixture.system.perform(
        action("breaker", PuzzleActionType::CollectPart, "wrong")); EXPECT_EQ(wrongKey.status, ActionStatus::WrongAction);
    EXPECT_EQ(fixture.system.state("breaker")->failedAttempts, 1u); EXPECT_TRUE(fixture.system.state("breaker")->completedSteps.empty());
    EXPECT_EQ(wrongKey.nextHint, fixture.system.definition("breaker")->steps[0].hint);
    const auto wrongType = fixture.system.perform(
        action("breaker", PuzzleActionType::DialNumber, "0317")); EXPECT_EQ(wrongType.status, ActionStatus::WrongAction);
    EXPECT_EQ(fixture.system.state("breaker")->failedAttempts, 2u); EXPECT_TRUE(fixture.system.drainEvents().empty());
    const auto correct = fixture.system.perform(
        action("breaker", PuzzleActionType::CollectPart, "fuse_01")); EXPECT_EQ(correct.status, ActionStatus::StepCompleted);
    EXPECT_EQ(correct.stepId, "fuse_found"); EXPECT_EQ(fixture.system.state("breaker")->failedAttempts, 2u);
    ASSERT_EQ(fixture.system.state("breaker")->completedSteps.size(), 1u);
    EXPECT_EQ(fixture.system.state("breaker")->completedSteps[0], "fuse_found"); const auto events = fixture.system.drainEvents(); ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].type, BasementEventType::StepCompleted);
    EXPECT_EQ(events[0].anomalyId, "breaker"); EXPECT_EQ(events[0].stepId, "fuse_found"); }

TEST(BasementAnomalyEvents, PrerequisiteMissingIsReportedBeforeStepCompletes) {
    AnomalyFixture fixture; fixture.system.enterBasement(); fixture.system.drainEvents();
    const auto missing = fixture.system.perform(
        action("breaker", PuzzleActionType::InstallPart, "fuse_01")); EXPECT_EQ(missing.status, ActionStatus::PrerequisiteMissing);
    EXPECT_EQ(missing.message, "这一步的前置操作尚未完成。"); EXPECT_EQ(missing.nextHint, fixture.system.definition("breaker")->steps[0].hint);
    EXPECT_EQ(fixture.system.state("breaker")->failedAttempts, 0u); EXPECT_TRUE(fixture.system.state("breaker")->completedSteps.empty());
    EXPECT_TRUE(fixture.system.drainEvents().empty());
    const auto wrongKey = fixture.system.perform(
        action("breaker", PuzzleActionType::InstallPart, "other")); EXPECT_EQ(wrongKey.status, ActionStatus::WrongAction);
    EXPECT_EQ(fixture.system.state("breaker")->failedAttempts, 1u);
    EXPECT_EQ(fixture.system.perform(
        action("breaker", PuzzleActionType::CollectPart, "fuse_01")).status,
        ActionStatus::StepCompleted);
    EXPECT_EQ(fixture.system.perform(
        action("breaker", PuzzleActionType::InstallPart, "fuse_01")).status,
        ActionStatus::AnomalyResolved); }

TEST(BasementAnomalyEvents, DuplicateStepAttemptIsAlreadyCompleted) {
    AnomalyFixture fixture; fixture.system.enterBasement(); fixture.system.drainEvents();
    ASSERT_EQ(fixture.system.perform(
        action("breaker", PuzzleActionType::CollectPart, "fuse_01")).status,
        ActionStatus::StepCompleted); fixture.system.drainEvents();
    const auto duplicate = fixture.system.perform(
        action("breaker", PuzzleActionType::CollectPart, "fuse_01")); EXPECT_EQ(duplicate.status, ActionStatus::AlreadyCompletedStep);
    EXPECT_EQ(duplicate.message, "这一步已经完成，无需重复操作。"); EXPECT_EQ(fixture.system.state("breaker")->failedAttempts, 0u);
    ASSERT_EQ(fixture.system.state("breaker")->completedSteps.size(), 1u);
    EXPECT_EQ(duplicate.nextHint, fixture.system.definition("breaker")->steps[1].hint);
    EXPECT_TRUE(fixture.system.drainEvents().empty()); }

TEST(BasementAnomalyEvents, SolvingBreakerResolvesRewardAndActivatesDependents) {
    AnomalyFixture fixture; fixture.system.enterBasement(); fixture.system.drainEvents();
    ASSERT_EQ(fixture.system.perform(
        action("breaker", PuzzleActionType::CollectPart, "fuse_01")).status,
        ActionStatus::StepCompleted); fixture.system.drainEvents();
    const auto resolved = fixture.system.perform(
        action("breaker", PuzzleActionType::InstallPart, "fuse_01")); EXPECT_EQ(resolved.status, ActionStatus::AnomalyResolved);
    EXPECT_TRUE(resolved.progressed()); EXPECT_TRUE(resolved.resolved()); EXPECT_EQ(resolved.message, "已解决「电闸损坏」，回收记忆声片「雨夜争吵」。");
    EXPECT_TRUE(fixture.exploration.inventory().contains("sound_rainy_argument")); EXPECT_EQ(fixture.exploration.inventory().size(), 1u);
    const auto* state = fixture.system.state("breaker"); ASSERT_NE(state, nullptr);
    EXPECT_EQ(state->status, AnomalyStatus::Resolved); EXPECT_EQ(state->completedSteps.size(), 2u); const auto events = fixture.system.drainEvents(); ASSERT_EQ(events.size(), 4u);
    EXPECT_EQ(events[0].type, BasementEventType::StepCompleted); EXPECT_EQ(events[0].stepId, "fuse_installed");
    EXPECT_EQ(events[0].message, "异常步骤完成：fuse_installed"); EXPECT_EQ(events[1].type, BasementEventType::AnomalyResolved);
    EXPECT_EQ(events[1].anomalyId, "breaker"); EXPECT_EQ(events[1].message, "异常已解决：电闸损坏"); EXPECT_EQ(events[2].type, BasementEventType::AnomalyActivated);
    EXPECT_EQ(events[2].anomalyId, "furniture_shift"); EXPECT_EQ(events[3].type, BasementEventType::AnomalyActivated);
    EXPECT_EQ(events[3].anomalyId, "radio_auto");
    EXPECT_EQ(fixture.system.activeAnomalies(), (std::vector<std::string>{
        "music_box", "phone_ringing", "photo_changed", "clock_stopped",
        "furniture_shift", "radio_auto"})); EXPECT_EQ(fixture.system.resolvedCount(), 1u);
    EXPECT_FALSE(fixture.system.taskComplete()); EXPECT_FALSE(fixture.system.escapeUnlocked()); }

TEST(BasementAnomalyEvents, ResolvedAnomalyRejectsFurtherActionsAndRetry) {
    AnomalyFixture fixture; fixture.system.enterBasement(); resolveAnomaly(fixture.system, "breaker");
    fixture.system.drainEvents();
    const auto repeated = fixture.system.perform(
        action("breaker", PuzzleActionType::CollectPart, "fuse_01")); EXPECT_EQ(repeated.status, ActionStatus::AlreadyResolved);
    EXPECT_EQ(repeated.message, "异常已解决，不会重复触发或重复发放奖励。"); EXPECT_EQ(fixture.system.state("breaker")->completedSteps.size(), 2u);
    EXPECT_EQ(fixture.exploration.inventory().size(), 1u); EXPECT_TRUE(fixture.system.drainEvents().empty());
    const auto retry = fixture.system.retryReward("breaker"); EXPECT_EQ(retry.status, ActionStatus::AlreadyResolved);
    EXPECT_EQ(retry.message, "奖励已经领取。");
    EXPECT_EQ(fixture.system.currentHint("breaker"), "异常已解决：「电闸损坏」不会再次触发。"); }

TEST(BasementAnomalyEvents, FurnitureShiftStepsCompleteInOrderWithHints) {
    AnomalyFixture fixture; fixture.system.enterBasement(); resolveAnomaly(fixture.system, "breaker");
    EXPECT_EQ(fixture.system.state("furniture_shift")->status, AnomalyStatus::Active); const auto* def = fixture.system.definition("furniture_shift"); ASSERT_NE(def, nullptr);
    EXPECT_EQ(fixture.system.currentHint("furniture_shift"), def->steps[0].hint);
    EXPECT_EQ(fixture.system.perform(action(
        "furniture_shift", PuzzleActionType::PlaceObject, "dining_chair_head")).status,
        ActionStatus::StepCompleted); EXPECT_EQ(fixture.system.currentHint("furniture_shift"), def->steps[1].hint);
    EXPECT_EQ(fixture.system.perform(action(
        "furniture_shift", PuzzleActionType::PlaceObject, "dining_chair_head")).status,
        ActionStatus::AlreadyCompletedStep); EXPECT_EQ(fixture.system.currentHint("furniture_shift"), def->steps[1].hint);
    EXPECT_EQ(fixture.system.perform(action(
        "furniture_shift", PuzzleActionType::PlaceObject, "dining_chair_west")).status,
        ActionStatus::StepCompleted); EXPECT_EQ(fixture.system.currentHint("furniture_shift"), def->steps[2].hint);
    EXPECT_EQ(fixture.system.perform(action(
        "furniture_shift", PuzzleActionType::PlaceObject, "dining_table")).status,
        ActionStatus::AnomalyResolved); const auto& steps = fixture.system.state("furniture_shift")->completedSteps;
    ASSERT_EQ(steps.size(), 3u); EXPECT_EQ(steps[0], "chair_head_restored");
    EXPECT_EQ(steps[1], "chair_west_restored"); EXPECT_EQ(steps[2], "table_restored");
    EXPECT_TRUE(fixture.exploration.inventory().contains("sound_glass_break")); }

TEST(BasementAnomalyEvents, ConfessionTapeRequiresAllTenOtherAnomalies) {
    AnomalyFixture fixture; fixture.system.enterBasement();
    for (const auto& id : firstTenIds()) {
        if (id == "emergency_call") {
            EXPECT_EQ(fixture.system.state("confession_tape")->status, AnomalyStatus::Locked);
            fixture.system.drainEvents(); }
        resolveAnomaly(fixture.system, id);
        if (id == "emergency_call") {
            EXPECT_EQ(fixture.system.state("confession_tape")->status, AnomalyStatus::Active); EXPECT_TRUE(hasActivation(fixture.system.drainEvents(), "confession_tape"));
            EXPECT_EQ(fixture.system.resolvedCount(), 10u);
            EXPECT_FALSE(fixture.system.taskComplete()); } }
    EXPECT_EQ(fixture.system.state("phone_ringing")->status, AnomalyStatus::Resolved); }

TEST(BasementAnomalyEvents, CompletingFinalAnomalyEmitsTaskAndEscapeEvents) {
    AnomalyFixture fixture; fixture.system.enterBasement();
    for (const auto& id : firstTenIds()) resolveAnomaly(fixture.system, id); fixture.system.drainEvents();
    const auto first = fixture.system.perform(
        action("confession_tape", PuzzleActionType::CollectPart, "confession_tape")); EXPECT_EQ(first.status, ActionStatus::StepCompleted); EXPECT_EQ(first.stepId, "tape_found");
    EXPECT_FALSE(fixture.system.taskComplete()); fixture.system.drainEvents();
    const auto last = fixture.system.perform(
        action("confession_tape", PuzzleActionType::InsertTape, "confession_tape")); EXPECT_EQ(last.status, ActionStatus::AnomalyResolved);
    EXPECT_EQ(last.message, "已解决「老式录音机自转」，回收记忆声片「磁带里的自白」。"); const auto events = fixture.system.drainEvents(); ASSERT_EQ(events.size(), 4u);
    EXPECT_EQ(events[0].type, BasementEventType::StepCompleted); EXPECT_EQ(events[0].stepId, "tape_inserted");
    EXPECT_EQ(events[1].type, BasementEventType::AnomalyResolved); EXPECT_EQ(events[1].anomalyId, "confession_tape");
    EXPECT_EQ(events[2].type, BasementEventType::TaskCompleted); EXPECT_EQ(events[3].type, BasementEventType::EscapeUnlocked);
    EXPECT_EQ(events[3].message, "地下室出口解锁，可以逃离。"); EXPECT_TRUE(fixture.system.taskComplete()); EXPECT_TRUE(fixture.system.escapeUnlocked());
    EXPECT_FALSE(fixture.system.escaped()); EXPECT_TRUE(fixture.system.activeAnomalies().empty()); }

TEST(BasementAnomalyEvents, PreCollectedRewardStillResolvesAnomaly) {
    AnomalyFixture fixture;
    ASSERT_TRUE(fixture.exploration.pickUp(
        qa::candidate("precollected", "sound_rainy_argument")).succeeded()); ASSERT_TRUE(fixture.exploration.inventory().contains("sound_rainy_argument"));
    fixture.system.enterBasement(); resolveAnomaly(fixture.system, "breaker"); EXPECT_EQ(fixture.system.state("breaker")->status, AnomalyStatus::Resolved);
    EXPECT_EQ(fixture.exploration.inventory().size(), 1u);
    EXPECT_EQ(fixture.system.resolvedCount(), 1u); }

TEST(BasementAnomalyEvents, AllAnomaliesResolveInConfigOrder) {
    AnomalyFixture fixture; fixture.system.enterBasement(); resolveAll(fixture.system);
    EXPECT_EQ(fixture.system.resolvedCount(), 11u); EXPECT_TRUE(fixture.system.taskComplete()); EXPECT_TRUE(fixture.system.escapeUnlocked());
    EXPECT_TRUE(fixture.system.activeAnomalies().empty()); ASSERT_EQ(fixture.system.states().size(), 11u);
    std::set<std::string> rewards;
    for (const auto& def : fixture.config.anomalies) {
        const auto* state = fixture.system.state(def.id); ASSERT_NE(state, nullptr) << def.id;
        EXPECT_EQ(state->status, AnomalyStatus::Resolved) << def.id; EXPECT_EQ(state->completedSteps.size(), def.steps.size()) << def.id;
        EXPECT_TRUE(fixture.exploration.inventory().contains(def.rewardItemId)) << def.id;
        EXPECT_TRUE(rewards.insert(def.rewardItemId).second) << def.id; }
    EXPECT_EQ(fixture.exploration.inventory().size(), 11u); EXPECT_EQ(fixture.exploration.progress().clueCollected, 11u);
    EXPECT_GT(fixture.system.drainEvents().size(), 0u);
    EXPECT_TRUE(fixture.system.drainEvents().empty()); }

TEST(BasementAnomalyEvents, StatesReturnsSnapshotAndActiveListKeepsConfigOrder) {
    AnomalyFixture fixture; fixture.system.enterBasement(); resolveAnomaly(fixture.system, "music_box");
    EXPECT_EQ(fixture.system.activeAnomalies(), (std::vector<std::string>{
        "breaker", "phone_ringing", "photo_changed", "clock_stopped"})); auto snapshot = fixture.system.states(); ASSERT_EQ(snapshot.size(), 11u);
    EXPECT_EQ(snapshot[0].id, "breaker"); snapshot[0].status = AnomalyStatus::Resolved; snapshot[0].completedSteps.push_back("injected");
    EXPECT_EQ(fixture.system.state("breaker")->status, AnomalyStatus::Active); EXPECT_TRUE(fixture.system.state("breaker")->completedSteps.empty());
    EXPECT_EQ(fixture.system.states()[0].id, "breaker"); resolveAnomaly(fixture.system, "breaker");
    EXPECT_EQ(fixture.system.activeAnomalies(), (std::vector<std::string>{
        "phone_ringing", "photo_changed", "clock_stopped", "furniture_shift", "radio_auto"})); const auto* def = fixture.system.definition("breaker"); ASSERT_NE(def, nullptr);
    EXPECT_EQ(def, fixture.system.definition("breaker"));
    EXPECT_EQ(fixture.system.config().anomalies.size(), 11u); }

TEST(BasementAnomalyEvents, EscapeAttemptsAndResetLifecycle) {
    AnomalyFixture fixture; auto outcome = fixture.system.attemptEscape(true);
    EXPECT_EQ(outcome.status, basement::EscapeStatus::NotEntered); EXPECT_EQ(outcome.message, "尚未进入地下室，无法逃离。");
    fixture.system.enterBasement(); outcome = fixture.system.attemptEscape(true);
    EXPECT_EQ(outcome.status, basement::EscapeStatus::TaskIncomplete); EXPECT_EQ(outcome.message.rfind("地下室任务尚未完成，仍缺少：", 0), 0u);
    EXPECT_NE(outcome.message.find("电闸损坏"), std::string::npos); EXPECT_NE(outcome.message.find("老式录音机自转"), std::string::npos);
    EXPECT_FALSE(fixture.system.escaped()); resolveAll(fixture.system); fixture.system.drainEvents();
    outcome = fixture.system.attemptEscape(false); EXPECT_EQ(outcome.status, basement::EscapeStatus::NotAtExitZone);
    EXPECT_EQ(outcome.message, "出口已解锁，请先到达地下室出口。"); EXPECT_FALSE(fixture.system.escaped()); EXPECT_TRUE(fixture.system.drainEvents().empty());
    outcome = fixture.system.attemptEscape(true); EXPECT_EQ(outcome.status, basement::EscapeStatus::Success); EXPECT_TRUE(outcome.succeeded());
    EXPECT_EQ(outcome.message, "逃出地下室：游戏测试完成。"); EXPECT_TRUE(fixture.system.escaped());
    auto events = fixture.system.drainEvents(); ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].type, BasementEventType::Escaped); EXPECT_EQ(fixture.system.attemptEscape(true).status, basement::EscapeStatus::AlreadyEscaped);
    EXPECT_TRUE(fixture.system.drainEvents().empty()); fixture.system.reset();
    EXPECT_FALSE(fixture.system.entered()); EXPECT_FALSE(fixture.system.escaped()); EXPECT_EQ(fixture.system.resolvedCount(), 0u); EXPECT_FALSE(fixture.system.taskComplete());
    EXPECT_FALSE(fixture.system.escapeUnlocked()); EXPECT_TRUE(fixture.system.activeAnomalies().empty());
    EXPECT_TRUE(fixture.system.drainEvents().empty());
    for (const auto& def : fixture.config.anomalies) {
        EXPECT_EQ(fixture.system.state(def.id)->status, AnomalyStatus::Locked) << def.id; EXPECT_TRUE(fixture.system.state(def.id)->completedSteps.empty()) << def.id;
        EXPECT_EQ(fixture.system.state(def.id)->failedAttempts, 0u) << def.id; }
    EXPECT_EQ(fixture.system.attemptEscape(true).status, basement::EscapeStatus::NotEntered); EXPECT_EQ(fixture.exploration.inventory().size(), 11u);
    fixture.system.enterBasement(); EXPECT_TRUE(fixture.system.entered()); EXPECT_EQ(fixture.system.activeAnomalies(), rootIds());
    EXPECT_EQ(eventTypes(fixture.system.drainEvents()), (std::vector<BasementEventType>{
        BasementEventType::Entered, BasementEventType::AnomalyActivated,
        BasementEventType::AnomalyActivated, BasementEventType::AnomalyActivated,
        BasementEventType::AnomalyActivated, BasementEventType::AnomalyActivated})); }
