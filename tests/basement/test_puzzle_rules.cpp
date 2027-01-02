#include <gtest/gtest.h>

#include "qa_support.h"
#include "basement/anomaly_system.h"

#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace {
using basement::ActionStatus; using basement::AnomalyStatus;
using basement::EscapeStatus; using basement::PuzzleActionType;

basement::PuzzleStepDefinition step(const std::string& id, PuzzleActionType type,
                                    const std::string& key, double value = 0.0,
                                    double tolerance = 0.0,
                                    std::vector<std::string> prerequisites = {},
                                    const std::string& hint = "hint") {
    basement::PuzzleStepDefinition result; result.id = id;
    result.action = type; result.key = key;
    result.value = value; result.tolerance = tolerance;
    result.prerequisites = std::move(prerequisites); result.hint = hint;
    return result; }

basement::TriggerRule requires(std::vector<std::string> ids, std::size_t minimum = 0) {
    basement::TriggerRule trigger; trigger.requiredCompleted = std::move(ids);
    trigger.minimumResolvedAnomalies = minimum;
    return trigger; }

basement::AnomalyDefinition anomaly(const std::string& id, const std::string& reward,
                                    std::vector<basement::PuzzleStepDefinition> steps,
                                    basement::TriggerRule trigger = {}) {
    basement::AnomalyDefinition definition; definition.id = id;
    definition.name = "Anomaly " + id; definition.category = basement::AnomalyCategory::Environmental;
    definition.description = "QA description"; definition.trigger = std::move(trigger);
    definition.steps = std::move(steps); definition.rewardItemId = reward;
    return definition; }

basement::BasementConfig configWith(std::vector<basement::AnomalyDefinition> anomalies) {
    basement::BasementConfig config; config.schemaVersion = 1;
    for (const auto& definition : anomalies)
        config.taskRequiredAnomalies.push_back(definition.id); config.anomalies = std::move(anomalies);
    return config; }

basement::PuzzleAction actionFor(const basement::AnomalyDefinition& definition,
                                 const basement::PuzzleStepDefinition& current) {
    const bool numeric = current.action == PuzzleActionType::TuneFrequency ||
                         current.action == PuzzleActionType::SetClock; basement::PuzzleAction action;
    action.anomalyId = definition.id; action.type = current.action;
    action.key = current.key; action.value = numeric ? current.value : 0.0;
    return action; }

void resolveAnomaly(basement::BasementAnomalySystem& system, const std::string& id) {
    const auto* definition = system.definition(id); ASSERT_NE(definition, nullptr) << id;
    ASSERT_FALSE(definition->steps.empty()) << id;
    for (const auto& current : definition->steps) {
        const auto result = system.perform(actionFor(*definition, current));
        EXPECT_TRUE(result.progressed()) << id << "/" << current.id << " " << result.message; }
    ASSERT_EQ(system.state(id)->status, AnomalyStatus::Resolved) << id; }

void expectRejected(exploration::ExplorationService& exploration,
                    basement::BasementConfig config, const std::string& needle) {
    try {
        basement::BasementAnomalySystem system(std::move(config), exploration);
        ADD_FAILURE() << "expected BasementConfigError containing: " << needle; }
    catch (const basement::BasementConfigError& error) {
        EXPECT_NE(std::string(error.what()).find(needle), std::string::npos)
            << error.what(); } }
 } // namespace

TEST(PuzzleRules, LockedPrerequisiteTriggersUseResolvedState) {
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")));
    basement::BasementAnomalySystem system(
        basement::load_basement_config_file(qa::source_string("basement/config/anomalies.json")),
        exploration); system.enterBasement();
    system.drainEvents(); resolveAnomaly(system, "breaker");
    EXPECT_EQ(system.state("furniture_shift")->status, AnomalyStatus::Active); EXPECT_EQ(system.state("radio_auto")->status, AnomalyStatus::Active);
    EXPECT_EQ(system.state("vent_scream")->status, AnomalyStatus::Locked); EXPECT_EQ(system.state("storage_locked")->status, AnomalyStatus::Locked);
    EXPECT_EQ(system.state("emergency_call")->status, AnomalyStatus::Locked); resolveAnomaly(system, "photo_changed");
    EXPECT_EQ(system.state("vent_scream")->status, AnomalyStatus::Active); EXPECT_EQ(system.state("storage_locked")->status, AnomalyStatus::Locked);
    resolveAnomaly(system, "furniture_shift"); EXPECT_EQ(system.state("storage_locked")->status, AnomalyStatus::Active);
    EXPECT_EQ(system.state("emergency_call")->status, AnomalyStatus::Locked); resolveAnomaly(system, "phone_ringing");
    EXPECT_EQ(system.state("emergency_call")->status, AnomalyStatus::Locked); resolveAnomaly(system, "radio_auto");
    EXPECT_EQ(system.state("emergency_call")->status, AnomalyStatus::Active);
    EXPECT_EQ(system.state("confession_tape")->status, AnomalyStatus::Locked); }

TEST(PuzzleRules, MinimumResolvedAnomaliesActivatesAtCount) {
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")));
    basement::BasementConfig config = configWith({
        anomaly("a", "sound_rainy_argument", {step("sa", PuzzleActionType::PlaceObject, "a_key")}),
        anomaly("b", "sound_unanswered_phone", {step("sb", PuzzleActionType::PlaceObject, "b_key")}),
        anomaly("c", "sound_dragging", {step("sc", PuzzleActionType::PlaceObject, "c_key")},
                requires({}, 2))}); basement::BasementAnomalySystem system(config, exploration);
    system.enterBasement(); EXPECT_EQ(system.activeAnomalies(), (std::vector<std::string>{"a", "b"}));
    EXPECT_EQ(system.state("c")->status, AnomalyStatus::Locked); system.drainEvents();
    ASSERT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "a_key", 0.0}).status,
              ActionStatus::AnomalyResolved); EXPECT_EQ(system.state("c")->status, AnomalyStatus::Locked);
    EXPECT_EQ(system.resolvedCount(), 1u); auto events = system.drainEvents();
    for (const auto& event : events)
        EXPECT_FALSE(event.type == basement::BasementEventType::AnomalyActivated &&
                     event.anomalyId == "c");
    ASSERT_EQ(system.perform({std::string("b"), PuzzleActionType::PlaceObject, "b_key", 0.0}).status,
              ActionStatus::AnomalyResolved); EXPECT_EQ(system.state("c")->status, AnomalyStatus::Active);
    events = system.drainEvents(); bool activated = false;
    for (const auto& event : events)
        if (event.type == basement::BasementEventType::AnomalyActivated && event.anomalyId == "c")
            activated = true; EXPECT_TRUE(activated);
    ASSERT_EQ(system.perform({std::string("c"), PuzzleActionType::PlaceObject, "c_key", 0.0}).status,
              ActionStatus::AnomalyResolved);
    EXPECT_TRUE(system.taskComplete()); }

TEST(PuzzleRules, MinimumResolvedAndRequiredCompletedAreCombined) {
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")));
    basement::BasementConfig config = configWith({
        anomaly("a", "sound_rainy_argument", {step("sa", PuzzleActionType::PlaceObject, "a_key")}),
        anomaly("b", "sound_unanswered_phone", {step("sb", PuzzleActionType::PlaceObject, "b_key")}),
        anomaly("d", "sound_glass_break", {step("sd", PuzzleActionType::PlaceObject, "d_key")},
                requires({"a"}, 1)),
        anomaly("e", "sound_dragging", {step("se", PuzzleActionType::PlaceObject, "e_key")},
                requires({"a"}, 2))}); basement::BasementAnomalySystem system(config, exploration);
    system.enterBasement(); EXPECT_EQ(system.activeAnomalies(), (std::vector<std::string>{"a", "b"}));
    ASSERT_EQ(system.perform({std::string("b"), PuzzleActionType::PlaceObject, "b_key", 0.0}).status,
              ActionStatus::AnomalyResolved); EXPECT_EQ(system.state("d")->status, AnomalyStatus::Locked);
    EXPECT_EQ(system.state("e")->status, AnomalyStatus::Locked);
    ASSERT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "a_key", 0.0}).status,
              ActionStatus::AnomalyResolved); EXPECT_EQ(system.state("d")->status, AnomalyStatus::Active);
    EXPECT_EQ(system.state("e")->status, AnomalyStatus::Active); EXPECT_EQ(system.activeAnomalies(), (std::vector<std::string>{"d", "e"}));
    ASSERT_EQ(system.perform({std::string("d"), PuzzleActionType::PlaceObject, "d_key", 0.0}).status,
              ActionStatus::AnomalyResolved);
    ASSERT_EQ(system.perform({std::string("e"), PuzzleActionType::PlaceObject, "e_key", 0.0}).status,
              ActionStatus::AnomalyResolved);
    EXPECT_TRUE(system.taskComplete()); }

TEST(PuzzleRules, FailedRewardDoesNotCountTowardMinimumResolved) {
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")),
        &repository);
    basement::BasementConfig config = configWith({
        anomaly("a", "sound_rainy_argument", {step("sa", PuzzleActionType::PlaceObject, "a_key")}),
        anomaly("b", "sound_glass_break", {step("sb", PuzzleActionType::PlaceObject, "b_key")},
                requires({}, 1))}); basement::BasementAnomalySystem system(config, exploration);
    system.enterBasement(); system.drainEvents();
    repository.setFailSaves(true);
    const auto failed =
        system.perform({std::string("a"), PuzzleActionType::PlaceObject, "a_key", 0.0}); EXPECT_EQ(failed.status, ActionStatus::RewardPersistenceFailed);
    EXPECT_EQ(system.state("a")->status, AnomalyStatus::Active); EXPECT_EQ(system.state("a")->completedSteps.size(), 1u);
    EXPECT_EQ(system.resolvedCount(), 0u); EXPECT_EQ(system.state("b")->status, AnomalyStatus::Locked);
    auto events = system.drainEvents(); ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].type, basement::BasementEventType::StepCompleted); repository.setFailSaves(false);
    ASSERT_EQ(system.retryReward("a").status, ActionStatus::AnomalyResolved);
    EXPECT_EQ(system.resolvedCount(), 1u); EXPECT_EQ(system.state("b")->status, AnomalyStatus::Active);
    events = system.drainEvents(); bool activated = false;
    for (const auto& event : events)
        if (event.type == basement::BasementEventType::AnomalyActivated && event.anomalyId == "b")
            activated = true; EXPECT_TRUE(activated);
    ASSERT_EQ(system.perform({std::string("b"), PuzzleActionType::PlaceObject, "b_key", 0.0}).status,
              ActionStatus::AnomalyResolved);
    EXPECT_TRUE(system.taskComplete()); }

TEST(PuzzleRules, WrongActionVariantsDoNotMutateProgress) {
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")));
    basement::BasementAnomalySystem system(
        configWith({anomaly("a", "clue_music_box",
                            {step("sa", PuzzleActionType::PlaceObject, "chair")})}),
        exploration); system.enterBasement();
    const std::string hint = system.currentHint("a"); system.drainEvents();
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::CollectPart, "chair", 0.0}).status,
              ActionStatus::WrongAction);
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "other", 0.0}).status,
              ActionStatus::WrongAction);
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "", 0.0}).status,
              ActionStatus::WrongAction);
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::TakePhoto, "chair", 0.0}).status,
              ActionStatus::WrongAction); EXPECT_EQ(system.state("a")->failedAttempts, 4u);
    EXPECT_TRUE(system.state("a")->completedSteps.empty()); EXPECT_EQ(system.resolvedCount(), 0u);
    EXPECT_EQ(system.currentHint("a"), hint); EXPECT_TRUE(system.drainEvents().empty());
    EXPECT_TRUE(exploration.inventory().entries().empty());
    const auto resolved =
        system.perform({std::string("a"), PuzzleActionType::PlaceObject, "chair", 0.0}); EXPECT_EQ(resolved.status, ActionStatus::AnomalyResolved);
    EXPECT_EQ(system.state("a")->failedAttempts, 4u); }

TEST(PuzzleRules, DialNumberComparesDigitsOnly) {
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")));
    basement::BasementAnomalySystem system(
        configWith({anomaly("a", "sound_emergency_dial",
                            {step("s1", PuzzleActionType::DialNumber, "0317"),
                             step("s2", PuzzleActionType::DialNumber, "120"),
                             step("s3", PuzzleActionType::DialNumber, "120"),
                             step("s4", PuzzleActionType::DialNumber, "9")})}),
        exploration); system.enterBasement();
    system.drainEvents();
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::DialNumber, "00317", 0.0}).status,
              ActionStatus::WrongAction); auto result = system.perform({std::string("a"), PuzzleActionType::DialNumber, "0-3 1 7", 0.0});
    EXPECT_EQ(result.status, ActionStatus::StepCompleted); EXPECT_EQ(result.stepId, "s1");
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::DialNumber, "121", 0.0}).status,
              ActionStatus::WrongAction); result = system.perform({std::string("a"), PuzzleActionType::DialNumber, "12 0", 0.0});
    EXPECT_EQ(result.status, ActionStatus::StepCompleted); EXPECT_EQ(result.stepId, "s2");
    result = system.perform({std::string("a"), PuzzleActionType::DialNumber, "1a2b0c", 0.0}); EXPECT_EQ(result.status, ActionStatus::StepCompleted);
    EXPECT_EQ(result.stepId, "s3"); result = system.perform({std::string("a"), PuzzleActionType::DialNumber, " 9 ", 0.0});
    EXPECT_EQ(result.status, ActionStatus::AnomalyResolved); EXPECT_EQ(system.state("a")->failedAttempts, 2u);
    EXPECT_EQ(system.state("a")->completedSteps,
              (std::vector<std::string>{"s1", "s2", "s3", "s4"})); }

TEST(PuzzleRules, TuneFrequencyToleranceBoundaries) {
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")));
    basement::BasementAnomalySystem system(
        configWith({anomaly("a", "sound_reversed_lullaby",
                            {step("t1", PuzzleActionType::TuneFrequency, "basement_radio", 103.7, 0.15),
                             step("t2", PuzzleActionType::TuneFrequency, "basement_radio", 103.7, 0.15),
                             step("t3", PuzzleActionType::TuneFrequency, "basement_radio", 103.7, 0.15)})}),
        exploration); system.enterBasement();
    system.drainEvents();
    auto result =
        system.perform({std::string("a"), PuzzleActionType::TuneFrequency, "basement_radio", 103.55}); EXPECT_EQ(result.status, ActionStatus::StepCompleted);
    EXPECT_EQ(result.stepId, "t1"); ASSERT_EQ(system.state("a")->completedSteps.size(), 1u);
    result =
        system.perform({std::string("a"), PuzzleActionType::TuneFrequency, "basement_radio", 103.85}); EXPECT_EQ(result.status, ActionStatus::StepCompleted);
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::TuneFrequency, "basement_radio",
                              103.549}).status,
              ActionStatus::WrongAction);
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::TuneFrequency, "basement_radio",
                              103.851}).status,
              ActionStatus::WrongAction);
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::TuneFrequency, "other_radio",
                              103.7}).status,
              ActionStatus::WrongAction); EXPECT_EQ(system.state("a")->failedAttempts, 3u);
    result =
        system.perform({std::string("a"), PuzzleActionType::TuneFrequency, "basement_radio", 103.7});
    EXPECT_EQ(result.status, ActionStatus::AnomalyResolved); }

TEST(PuzzleRules, TuneFrequencyRejectsNonFiniteAndWrongKey) {
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")));
    basement::BasementAnomalySystem system(
        configWith({anomaly("a", "sound_reversed_lullaby",
                            {step("t", PuzzleActionType::TuneFrequency, "radio", 103.7, 0.15)})}),
        exploration); system.enterBasement();
    system.drainEvents();
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::TuneFrequency, "radio",
                              std::numeric_limits<double>::quiet_NaN()}).status,
              ActionStatus::WrongAction);
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::TuneFrequency, "radio",
                              std::numeric_limits<double>::infinity()}).status,
              ActionStatus::WrongAction);
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::TuneFrequency, "radio",
                              -std::numeric_limits<double>::infinity()}).status,
              ActionStatus::WrongAction);
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::TuneFrequency, "wrong", 103.7}).status,
              ActionStatus::WrongAction); EXPECT_EQ(system.state("a")->failedAttempts, 4u);
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::TuneFrequency, "radio", 103.7}).status,
              ActionStatus::AnomalyResolved); }

TEST(PuzzleRules, SetClockRequiresExactMinuteAtZeroTolerance) {
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")));
    basement::BasementAnomalySystem system(
        configWith({anomaly("a", "clue_stopped_clock",
                            {step("c1", PuzzleActionType::SetClock, "hall_clock", 197.0, 0.0),
                             step("c2", PuzzleActionType::SetClock, "hall_clock", 197.0, 0.0)})}),
        exploration); system.enterBasement();
    system.drainEvents();
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::SetClock, "hall_clock",
                              197.0000001}).status,
              ActionStatus::WrongAction);
    auto result =
        system.perform({std::string("a"), PuzzleActionType::SetClock, "hall_clock", 197.0}); EXPECT_EQ(result.status, ActionStatus::StepCompleted);
    EXPECT_EQ(result.stepId, "c1");
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::SetClock, "hall_clock", 196.999}).status,
              ActionStatus::WrongAction);
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::SetClock, "hall_clock", 197.0}).status,
              ActionStatus::AnomalyResolved);
    EXPECT_EQ(system.state("a")->failedAttempts, 2u); }

TEST(PuzzleRules, DuplicateStepAndResolvedAnomalyAreNotFailures) {
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")));
    basement::BasementAnomalySystem system(
        configWith({anomaly("a", "sound_glass_break",
                            {step("s1", PuzzleActionType::PlaceObject, "chair", 0.0, 0.0, {},
                                  "first hint"),
                             step("s2", PuzzleActionType::PlaceObject, "table", 0.0, 0.0, {},
                                  "second hint")})}),
        exploration); system.enterBasement();
    system.drainEvents();
    ASSERT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "chair", 0.0}).status,
              ActionStatus::StepCompleted); system.drainEvents();
    const auto duplicate =
        system.perform({std::string("a"), PuzzleActionType::PlaceObject, "chair", 0.0}); EXPECT_EQ(duplicate.status, ActionStatus::AlreadyCompletedStep);
    EXPECT_EQ(duplicate.nextHint, "second hint"); EXPECT_EQ(system.state("a")->failedAttempts, 0u);
    EXPECT_TRUE(system.drainEvents().empty());
    ASSERT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "table", 0.0}).status,
              ActionStatus::AnomalyResolved); system.drainEvents();
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "chair", 0.0}).status,
              ActionStatus::AlreadyResolved);
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "table", 0.0}).status,
              ActionStatus::AlreadyResolved); EXPECT_EQ(system.state("a")->failedAttempts, 0u);
    EXPECT_EQ(system.state("a")->completedSteps,
              (std::vector<std::string>{"s1", "s2"})); }

TEST(PuzzleRules, StepPrerequisiteSequenceAndHints) {
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")));
    basement::BasementAnomalySystem system(
        configWith({anomaly("a", "clue_music_box",
                            {step("s_a", PuzzleActionType::PlaceObject, "a", 0.0, 0.0, {}, "ha"),
                             step("s_b", PuzzleActionType::PlaceObject, "b", 0.0, 0.0, {"s_a"}, "hb"),
                             step("s_c", PuzzleActionType::PlaceObject, "c", 0.0, 0.0, {"s_a"}, "hc"),
                             step("s_d", PuzzleActionType::PlaceObject, "d", 0.0, 0.0, {"s_b", "s_c"},
                                  "hd")})}),
        exploration); system.enterBasement();
    EXPECT_EQ(system.currentHint("a"), "ha");
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "b", 0.0}).status,
              ActionStatus::PrerequisiteMissing);
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "c", 0.0}).status,
              ActionStatus::PrerequisiteMissing);
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "d", 0.0}).status,
              ActionStatus::PrerequisiteMissing); EXPECT_EQ(system.state("a")->failedAttempts, 0u);
    EXPECT_EQ(system.currentHint("a"), "ha");
    ASSERT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "a", 0.0}).status,
              ActionStatus::StepCompleted); EXPECT_EQ(system.currentHint("a"), "hb");
    ASSERT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "c", 0.0}).status,
              ActionStatus::StepCompleted); EXPECT_EQ(system.currentHint("a"), "hb");
    EXPECT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "d", 0.0}).status,
              ActionStatus::PrerequisiteMissing); EXPECT_EQ(system.currentHint("a"), "hb");
    ASSERT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "b", 0.0}).status,
              ActionStatus::StepCompleted); EXPECT_EQ(system.currentHint("a"), "hd");
    ASSERT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "d", 0.0}).status,
              ActionStatus::AnomalyResolved); EXPECT_EQ(system.state("a")->failedAttempts, 0u);
    EXPECT_EQ(system.state("a")->completedSteps,
              (std::vector<std::string>{"s_a", "s_c", "s_b", "s_d"})); }

TEST(PuzzleRules, InvalidStepDefinitionsRejectAtConstruction) {
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json"))); const auto base = step("s1", PuzzleActionType::PlaceObject, "k");
    auto build = [&](std::vector<basement::PuzzleStepDefinition> steps) {
        return configWith({anomaly("a", "sound_dragging", std::move(steps))}); };
    auto missing = base; missing.prerequisites = {"missing"};
    expectRejected(exploration, build({missing}), "无效前置步骤"); auto self = base;
    self.prerequisites = {"s1"}; expectRejected(exploration, build({self}), "无效前置步骤");
    auto first = step("s1", PuzzleActionType::PlaceObject, "k1"); auto second = step("s2", PuzzleActionType::PlaceObject, "k2");
    first.prerequisites = {"s2"}; second.prerequisites = {"s1"};
    expectRejected(exploration, build({first, second}), "循环依赖");
    expectRejected(exploration, build({base, step("s1", PuzzleActionType::PlaceObject, "k2")}),
                   "步骤 ID 为空或重复");
    expectRejected(exploration, build({step("", PuzzleActionType::PlaceObject, "k")}),
                   "步骤 ID 为空或重复"); expectRejected(exploration, build({step("s1", PuzzleActionType::PlaceObject, "")}), "缺少 key");
    expectRejected(exploration, build({step("s1", PuzzleActionType::PlaceObject, "k", 0.0, 0.0, {},
                                           "")}),
                   "缺少 hint"); }

TEST(PuzzleRules, RewardInventoryFullDefersResolution) {
    exploration::ExplorationConfig explorationConfig =
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")); explorationConfig.inventoryCapacity = 1;
    exploration::ExplorationService exploration(explorationConfig); ASSERT_TRUE(exploration.pickUp(qa::candidate("filler", "photo_childhood")).succeeded());
    basement::BasementAnomalySystem system(
        configWith({anomaly("a", "clue_music_box",
                            {step("sa", PuzzleActionType::PlaceObject, "a_key")})}),
        exploration); system.enterBasement();
    system.drainEvents();
    const auto failed =
        system.perform({std::string("a"), PuzzleActionType::PlaceObject, "a_key", 0.0}); EXPECT_EQ(failed.status, ActionStatus::RewardInventoryFull);
    EXPECT_EQ(failed.message, "谜题已完成，但背包已满，无法回收记忆声片；腾出空间后重试。"); EXPECT_EQ(failed.nextHint, "谜题已完成，等待回收记忆声片。");
    EXPECT_EQ(system.state("a")->status, AnomalyStatus::Active); EXPECT_EQ(system.state("a")->completedSteps.size(), 1u);
    EXPECT_FALSE(exploration.inventory().contains("clue_music_box")); EXPECT_EQ(system.resolvedCount(), 0u);
    auto events = system.drainEvents(); ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].type, basement::BasementEventType::StepCompleted);
    const auto unrelated =
        system.perform({std::string("a"), PuzzleActionType::TakePhoto, "junk", 0.0}); EXPECT_EQ(unrelated.status, ActionStatus::RewardInventoryFull);
    EXPECT_EQ(system.state("a")->failedAttempts, 0u); EXPECT_TRUE(system.drainEvents().empty());
    exploration.reset(); const auto retry = system.retryReward("a");
    EXPECT_EQ(retry.status, ActionStatus::AnomalyResolved); EXPECT_EQ(system.state("a")->status, AnomalyStatus::Resolved);
    EXPECT_TRUE(exploration.inventory().contains("clue_music_box")); events = system.drainEvents();
    ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[0].type, basement::BasementEventType::AnomalyResolved);
    EXPECT_EQ(events[1].type, basement::BasementEventType::TaskCompleted);
    EXPECT_EQ(events[2].type, basement::BasementEventType::EscapeUnlocked);
    EXPECT_TRUE(system.taskComplete()); }

TEST(PuzzleRules, RewardPersistenceFailureDefersResolution) {
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")),
        &repository);
    basement::BasementAnomalySystem system(
        configWith({anomaly("a", "clue_music_box",
                            {step("sa", PuzzleActionType::PlaceObject, "a_key")})}),
        exploration); system.enterBasement();
    system.drainEvents(); repository.setFailSaves(true);
    const auto failed =
        system.perform({std::string("a"), PuzzleActionType::PlaceObject, "a_key", 0.0}); EXPECT_EQ(failed.status, ActionStatus::RewardPersistenceFailed);
    EXPECT_EQ(failed.message, "谜题已完成，但存档失败，记忆声片尚未回收；请重试。"); EXPECT_EQ(system.state("a")->status, AnomalyStatus::Active);
    EXPECT_EQ(system.state("a")->completedSteps.size(), 1u); EXPECT_FALSE(exploration.inventory().contains("clue_music_box"));
    EXPECT_EQ(system.resolvedCount(), 0u); auto events = system.drainEvents();
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].type, basement::BasementEventType::StepCompleted); EXPECT_EQ(system.retryReward("a").status, ActionStatus::RewardPersistenceFailed);
    EXPECT_TRUE(system.drainEvents().empty()); repository.setFailSaves(false);
    ASSERT_EQ(system.retryReward("a").status, ActionStatus::AnomalyResolved);
    EXPECT_TRUE(exploration.inventory().contains("clue_music_box")); EXPECT_EQ(system.resolvedCount(), 1u);
    events = system.drainEvents(); ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[0].type, basement::BasementEventType::AnomalyResolved);
    EXPECT_EQ(events[1].type, basement::BasementEventType::TaskCompleted);
    EXPECT_EQ(events[2].type, basement::BasementEventType::EscapeUnlocked); }

TEST(PuzzleRules, PendingRewardPerformRetriesBeforeMatching) {
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")),
        &repository);
    basement::BasementAnomalySystem system(
        configWith({anomaly("a", "clue_music_box",
                            {step("sa", PuzzleActionType::PlaceObject, "a_key")})}),
        exploration); system.enterBasement();
    repository.setFailSaves(true);
    const auto failed =
        system.perform({std::string("a"), PuzzleActionType::PlaceObject, "a_key", 0.0}); ASSERT_EQ(failed.status, ActionStatus::RewardPersistenceFailed);
    system.drainEvents(); repository.setFailSaves(false);
    const auto recovered =
        system.perform({std::string("a"), PuzzleActionType::TakePhoto, "junk", 0.0}); EXPECT_EQ(recovered.status, ActionStatus::AnomalyResolved);
    EXPECT_EQ(recovered.anomalyId, "a"); EXPECT_EQ(system.state("a")->failedAttempts, 0u);
    EXPECT_EQ(system.state("a")->completedSteps.size(), 1u); EXPECT_TRUE(exploration.inventory().contains("clue_music_box"));
    const auto events = system.drainEvents(); ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[0].type, basement::BasementEventType::AnomalyResolved);
    EXPECT_EQ(events[0].message, "异常已解决：Anomaly a");
    EXPECT_EQ(events[1].type, basement::BasementEventType::TaskCompleted);
    EXPECT_EQ(events[2].type, basement::BasementEventType::EscapeUnlocked); }

TEST(PuzzleRules, RetryRewardStatusMatrix) {
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")),
        &repository);
    basement::BasementConfig config = configWith({
        anomaly("a", "clue_music_box",
                {step("sa", PuzzleActionType::PlaceObject, "a_key", 0.0, 0.0, {}, "ha")}),
        anomaly("b", "sound_glass_break",
                {step("sb", PuzzleActionType::PlaceObject, "b_key", 0.0, 0.0, {}, "hb")},
                requires({"a"}))}); basement::BasementAnomalySystem system(config, exploration);
    EXPECT_EQ(system.retryReward("a").status, ActionStatus::NotEntered); system.enterBasement();
    auto result = system.retryReward("a"); EXPECT_EQ(result.status, ActionStatus::NotActive);
    EXPECT_EQ(result.message, "异常尚未完成到可领取奖励的状态。"); EXPECT_EQ(result.nextHint, "ha");
    result = system.retryReward("b"); EXPECT_EQ(result.status, ActionStatus::NotActive);
    EXPECT_EQ(result.nextHint, "异常尚未触发：请先解决其他异常。"); EXPECT_EQ(system.retryReward("missing").status, ActionStatus::UnknownAnomaly);
    repository.setFailSaves(true);
    ASSERT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "a_key", 0.0}).status,
              ActionStatus::RewardPersistenceFailed); EXPECT_EQ(system.retryReward("a").status, ActionStatus::RewardPersistenceFailed);
    repository.setFailSaves(false); ASSERT_EQ(system.retryReward("a").status, ActionStatus::AnomalyResolved);
    result = system.retryReward("a"); EXPECT_EQ(result.status, ActionStatus::AlreadyResolved);
    EXPECT_EQ(result.message, "奖励已经领取。"); EXPECT_EQ(system.state("b")->status, AnomalyStatus::Active);
    result = system.retryReward("b"); EXPECT_EQ(result.status, ActionStatus::NotActive);
    EXPECT_EQ(result.nextHint, "hb");
    ASSERT_EQ(system.perform({std::string("b"), PuzzleActionType::PlaceObject, "b_key", 0.0}).status,
              ActionStatus::AnomalyResolved);
    EXPECT_TRUE(system.taskComplete()); }

TEST(PuzzleRules, EscapeRequiresCompletionAndExitZone) {
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")));
    basement::BasementAnomalySystem system(
        configWith({anomaly("a", "clue_music_box",
                            {step("sa", PuzzleActionType::PlaceObject, "a_key")})}),
        exploration); auto outcome = system.attemptEscape(false);
    EXPECT_EQ(outcome.status, EscapeStatus::NotEntered); system.enterBasement();
    outcome = system.attemptEscape(true); EXPECT_EQ(outcome.status, EscapeStatus::TaskIncomplete);
    EXPECT_EQ(outcome.message, "地下室任务尚未完成，仍缺少：Anomaly a"); EXPECT_FALSE(outcome.succeeded());
    EXPECT_FALSE(system.escaped());
    ASSERT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "a_key", 0.0}).status,
              ActionStatus::AnomalyResolved); system.drainEvents();
    outcome = system.attemptEscape(false); EXPECT_EQ(outcome.status, EscapeStatus::NotAtExitZone);
    EXPECT_TRUE(system.drainEvents().empty()); EXPECT_FALSE(system.escaped());
    outcome = system.attemptEscape(true); EXPECT_EQ(outcome.status, EscapeStatus::Success);
    EXPECT_TRUE(outcome.succeeded()); EXPECT_TRUE(system.escaped());
    auto events = system.drainEvents(); ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].type, basement::BasementEventType::Escaped); outcome = system.attemptEscape(true);
    EXPECT_EQ(outcome.status, EscapeStatus::AlreadyEscaped); EXPECT_EQ(outcome.message, "已经逃出地下室。");
    EXPECT_TRUE(system.drainEvents().empty()); }

TEST(PuzzleRules, EscapeFailuresPreserveProgressAndResetAllowsReescape) {
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")));
    basement::BasementAnomalySystem system(
        configWith({anomaly("a", "clue_music_box",
                            {step("sa", PuzzleActionType::PlaceObject, "a_key")})}),
        exploration); system.enterBasement();
    EXPECT_EQ(system.attemptEscape(true).status, EscapeStatus::TaskIncomplete); EXPECT_EQ(system.state("a")->status, AnomalyStatus::Active);
    EXPECT_EQ(system.resolvedCount(), 0u);
    ASSERT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "a_key", 0.0}).status,
              ActionStatus::AnomalyResolved); EXPECT_EQ(system.attemptEscape(false).status, EscapeStatus::NotAtExitZone);
    EXPECT_EQ(system.state("a")->status, AnomalyStatus::Resolved); EXPECT_TRUE(system.taskComplete());
    EXPECT_FALSE(system.escaped()); EXPECT_TRUE(exploration.inventory().contains("clue_music_box"));
    system.reset(); EXPECT_FALSE(system.entered());
    EXPECT_FALSE(system.escaped()); EXPECT_FALSE(system.taskComplete());
    EXPECT_EQ(system.state("a")->status, AnomalyStatus::Locked); EXPECT_EQ(system.resolvedCount(), 0u);
    EXPECT_TRUE(system.drainEvents().empty()); EXPECT_TRUE(exploration.inventory().contains("clue_music_box"));
    system.enterBasement(); EXPECT_EQ(system.state("a")->status, AnomalyStatus::Active);
    EXPECT_EQ(system.drainEvents().size(), 2u);
    ASSERT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "a_key", 0.0}).status,
              ActionStatus::AnomalyResolved); EXPECT_EQ(system.state("a")->status, AnomalyStatus::Resolved);
    EXPECT_TRUE(system.attemptEscape(true).succeeded());
    EXPECT_TRUE(system.escaped()); }

TEST(PuzzleRules, EventDrainReturnsOrderedQueueAndClears) {
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")));
    basement::BasementAnomalySystem system(
        configWith({anomaly("a", "sound_rainy_argument",
                            {step("sa", PuzzleActionType::PlaceObject, "a_key")}),
                    anomaly("b", "sound_glass_break",
                            {step("sb", PuzzleActionType::PlaceObject, "b_key")}),
                    anomaly("c", "clue_music_box",
                            {step("sc", PuzzleActionType::PlaceObject, "c_key")},
                            requires({"a", "b"}))}),
        exploration); system.enterBasement();
    auto events = system.drainEvents(); ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[0].type, basement::BasementEventType::Entered); EXPECT_EQ(events[0].message, "进入地下室，异常开始出现。");
    EXPECT_EQ(events[1].type, basement::BasementEventType::AnomalyActivated); EXPECT_EQ(events[1].anomalyId, "a");
    EXPECT_EQ(events[2].type, basement::BasementEventType::AnomalyActivated); EXPECT_EQ(events[2].anomalyId, "b");
    EXPECT_EQ(system.state("c")->status, AnomalyStatus::Locked); EXPECT_TRUE(system.drainEvents().empty());
    ASSERT_EQ(system.perform({std::string("a"), PuzzleActionType::PlaceObject, "a_key", 0.0}).status,
              ActionStatus::AnomalyResolved); events = system.drainEvents();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].type, basement::BasementEventType::StepCompleted); EXPECT_EQ(events[0].anomalyId, "a");
    EXPECT_EQ(events[0].stepId, "sa"); EXPECT_EQ(events[0].message, "异常步骤完成：sa");
    EXPECT_EQ(events[1].type, basement::BasementEventType::AnomalyResolved); EXPECT_EQ(events[1].anomalyId, "a");
    EXPECT_EQ(events[1].message, "异常已解决：Anomaly a"); EXPECT_TRUE(system.drainEvents().empty());
    ASSERT_EQ(system.perform({std::string("b"), PuzzleActionType::PlaceObject, "b_key", 0.0}).status,
              ActionStatus::AnomalyResolved); events = system.drainEvents();
    ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[0].type, basement::BasementEventType::StepCompleted); EXPECT_EQ(events[1].type, basement::BasementEventType::AnomalyResolved);
    EXPECT_EQ(events[2].type, basement::BasementEventType::AnomalyActivated); EXPECT_EQ(events[2].anomalyId, "c");
    EXPECT_EQ(system.state("c")->status, AnomalyStatus::Active); EXPECT_FALSE(system.taskComplete());
    ASSERT_EQ(system.perform({std::string("c"), PuzzleActionType::PlaceObject, "c_key", 0.0}).status,
              ActionStatus::AnomalyResolved); events = system.drainEvents();
    ASSERT_EQ(events.size(), 4u);
    EXPECT_EQ(events[0].type, basement::BasementEventType::StepCompleted); EXPECT_EQ(events[1].type, basement::BasementEventType::AnomalyResolved);
    EXPECT_EQ(events[2].type, basement::BasementEventType::TaskCompleted); EXPECT_EQ(events[3].type, basement::BasementEventType::EscapeUnlocked);
    EXPECT_TRUE(system.taskComplete());
    EXPECT_TRUE(system.drainEvents().empty()); }

TEST(PuzzleRules, InvalidTriggerAndStructuralConfigsRejected) {
    exploration::ExplorationService exploration(
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")));
    const auto base = anomaly("a", "sound_dragging",
                              {step("sa", PuzzleActionType::PlaceObject, "a_key")}); expectRejected(exploration, configWith({}), "anomalies 不能为空");
    basement::BasementConfig bad = configWith({base}); bad.schemaVersion = 2;
    expectRejected(exploration, bad, "不支持的 schemaVersion"); auto changed = base;
    changed.id.clear(); expectRejected(exploration, configWith({changed}), "异常 ID 不能为空");
    changed = base; changed.name.clear();
    expectRejected(exploration, configWith({changed}), "名称/描述不能为空"); changed = base;
    changed.description.clear(); expectRejected(exploration, configWith({changed}), "名称/描述不能为空");
    changed = base; changed.rewardItemId = "missing_reward";
    expectRejected(exploration, configWith({changed}), "奖励不在探索物品目录中"); changed = base;
    changed.rewardItemId = "photo_childhood"; expectRejected(exploration, configWith({changed}), "奖励必须是 MemoryClue");
    expectRejected(exploration, configWith({base, base}), "异常 ID 重复：a"); auto secondId = base;
    secondId.id = "b"; expectRejected(exploration, configWith({base, secondId}), "多个异常不能绑定同一奖励");
    bad = configWith({base}); bad.taskRequiredAnomalies.clear();
    expectRejected(exploration, bad, "taskRequiredAnomalies 不能为空"); bad.taskRequiredAnomalies = {"missing"};
    expectRejected(exploration, bad, "taskRequiredAnomalies 引用未知或重复异常"); bad.taskRequiredAnomalies = {"a", "a"};
    expectRejected(exploration, bad, "taskRequiredAnomalies 引用未知或重复异常");
    const auto root = anomaly("root", "sound_rainy_argument",
                              {step("sr", PuzzleActionType::PlaceObject, "r_key")});
    const auto unknown = anomaly("u", "sound_glass_break",
                                 {step("su", PuzzleActionType::PlaceObject, "u_key")},
                                 requires({"missing"})); expectRejected(exploration, configWith({root, unknown}), "引用了无效前置异常");
    const auto self = anomaly("self", "sound_glass_break",
                              {step("ss", PuzzleActionType::PlaceObject, "s_key")},
                              requires({"self"})); expectRejected(exploration, configWith({root, self}), "引用了无效前置异常");
    const auto cycleA = anomaly("cycle_a", "sound_glass_break",
                                {step("ca", PuzzleActionType::PlaceObject, "ca_key")},
                                requires({"cycle_b"}));
    const auto cycleB = anomaly("cycle_b", "clue_music_box",
                                {step("cb", PuzzleActionType::PlaceObject, "cb_key")},
                                requires({"cycle_a"})); expectRejected(exploration, configWith({root, cycleA, cycleB}), "前置依赖存在循环");
    expectRejected(exploration, configWith({cycleA, cycleB}), "异常依赖图没有根节点");
    const auto highMinimum = anomaly("high", "sound_glass_break",
                                     {step("sh", PuzzleActionType::PlaceObject, "h_key")},
                                     requires({}, 2)); expectRejected(exploration, configWith({root, highMinimum}), "minimumResolved 无法达到");

    exploration::ExplorationConfig custom; custom.inventoryCapacity = 4;
    custom.basementRule.minimumGrowthCollected = 0; exploration::ItemDefinition clue;
    clue.id = "mem_reward"; clue.name = "Memory reward";
    clue.category = exploration::ItemCategory::MemoryClue; clue.chapter = exploration::Chapter::Memories;
    clue.viewText = "text"; clue.audioCue = "cue";
    custom.items.push_back(clue); exploration::ExplorationService chapterExploration(custom);
    expectRejected(chapterExploration,
                   configWith({anomaly("a", "mem_reward",
                                       {step("sa", PuzzleActionType::PlaceObject, "a_key")})}),
                   "必须属于第二章《封存》"); }
