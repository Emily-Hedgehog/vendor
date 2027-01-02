#include <gtest/gtest.h>
#include "qa_support.h"
#include "basement/anomaly_system.h"
#include "exploration/exploration_system.h"
#include "controller.h"
#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {
using basement::ActionStatus;
using basement::AnomalyStatus;
using basement::BasementEventType;
using basement::EscapeStatus;
using basement::PuzzleActionType;

struct Fixture {
    exploration::ExplorationConfig explorationConfig;
    basement::BasementConfig basementConfig;
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationService exploration;
    basement::BasementAnomalySystem system;

    Fixture()
        : explorationConfig(exploration::load_config_file(
              qa::source_string("exploration/config/collectibles.json"))),
          basementConfig(basement::load_basement_config_file(
              qa::source_string("basement/config/anomalies.json"))),
          exploration(explorationConfig, &repository),
          system(basementConfig, exploration)
    {
    }
};

exploration::PickupResult pick(exploration::ExplorationService& service, const std::string& id)
{
    exploration::InteractionCandidate candidate;
    candidate.interactableId = "integration/" + id;
    candidate.itemId = id;
    return service.pickUp(candidate);
}

std::vector<std::string> growthIds(const exploration::ExplorationConfig& config)
{
    std::vector<std::string> ids;
    for (const auto& item : config.items) {
        if (exploration::group_of(item.category) == exploration::ItemGroup::GrowthMaterial) {
            ids.push_back(item.id);
        }
    }
    return ids;
}

void unlockBasement(Fixture& fixture)
{
    for (const auto& id : growthIds(fixture.explorationConfig)) {
        ASSERT_TRUE(pick(fixture.exploration, id).succeeded()) << id;
        if (fixture.exploration.progress().basementUnlocked) {
            return;
        }
    }
    FAIL() << "real catalog did not unlock the basement";
}

basement::PuzzleAction actionFor(const basement::AnomalyDefinition& definition,
                                 const basement::PuzzleStepDefinition& step)
{
    const bool numeric = step.action == PuzzleActionType::TuneFrequency ||
                         step.action == PuzzleActionType::SetClock;
    basement::PuzzleAction action;
    action.anomalyId = definition.id;
    action.type = step.action;
    action.key = step.key;
    action.value = numeric ? step.value : 0.0;
    return action;
}

void resolveAnomaly(Fixture& fixture, const std::string& id)
{
    const auto* definition = fixture.system.definition(id);
    ASSERT_NE(definition, nullptr) << id;
    for (const auto& step : definition->steps) {
        const auto result = fixture.system.perform(actionFor(*definition, step));
        ASSERT_TRUE(result.progressed()) << id << "/" << step.id << " " << result.message;
    }
    ASSERT_EQ(fixture.system.state(id)->status, AnomalyStatus::Resolved) << id;
}

void resolveAll(Fixture& fixture)
{
    for (const auto& definition : fixture.system.config().anomalies) {
        resolveAnomaly(fixture, definition.id);
    }
}

bool hasEvent(const std::vector<basement::BasementEvent>& events, BasementEventType type)
{
    return std::any_of(events.begin(), events.end(),
                       [&](const auto& event) { return event.type == type; });
}

bool hasExplorationEvent(const std::vector<exploration::ExplorationEvent>& events,
                         exploration::ExplorationEventType type)
{
    return std::any_of(events.begin(), events.end(),
                       [&](const auto& event) { return event.type == type; });
}

} // namespace

TEST(SystemIntegration, SharedConfigsReferenceAllElevenClueRewards)
{
    Fixture fixture;
    const auto& catalog = fixture.exploration.catalog();
    std::set<std::string> rewards;
    for (const auto& definition : fixture.basementConfig.anomalies) {
        const auto* item = catalog.find(definition.rewardItemId);
        ASSERT_NE(item, nullptr) << definition.rewardItemId;
        EXPECT_EQ(exploration::group_of(item->category), exploration::ItemGroup::MemoryClue);
        EXPECT_FALSE(item->audioCue.empty()) << definition.rewardItemId;
        EXPECT_TRUE(rewards.insert(definition.rewardItemId).second);
    }
    EXPECT_EQ(rewards.size(), 11u);
    EXPECT_EQ(fixture.basementConfig.taskRequiredAnomalies.size(), 11u);
    for (const auto& id : fixture.basementConfig.taskRequiredAnomalies) {
        EXPECT_NE(fixture.basementConfig.anomalies.end(),
                  std::find_if(fixture.basementConfig.anomalies.begin(),
                               fixture.basementConfig.anomalies.end(),
                               [&](const auto& value) { return value.id == id; }));
    }
}

TEST(SystemIntegration, UnlockNeedsTenGrowthIncludingAllRequiredIds)
{
    Fixture fixture;
    const std::vector<std::string> others = {
        "photo_school_gate", "photo_family_dinner", "photo_old_house", "book_picture_book",
        "book_textbook", "book_recipe", "paper_drawing", "paper_report_card",
        "paper_movie_ticket"};
    for (int i = 0; i < 7; ++i) {
        ASSERT_TRUE(pick(fixture.exploration, others[i]).succeeded());
    }
    ASSERT_TRUE(pick(fixture.exploration, "photo_childhood").succeeded());
    ASSERT_TRUE(pick(fixture.exploration, "book_father_diary").succeeded());
    auto progress = fixture.exploration.progress();
    EXPECT_EQ(progress.growthCollected, 9u);
    EXPECT_FALSE(progress.basementUnlocked);
    EXPECT_EQ(progress.missingRequiredItems, (std::vector<std::string>{"paper_letter_home"}));
    ASSERT_TRUE(pick(fixture.exploration, "paper_letter_home").succeeded());
    progress = fixture.exploration.progress();
    EXPECT_EQ(progress.growthCollected, 10u);
    EXPECT_TRUE(progress.basementUnlocked);
    EXPECT_TRUE(progress.missingRequiredItems.empty());
    EXPECT_EQ(progress.growthStillNeeded, 0u);
}

TEST(SystemIntegration, UnlockEventFiresOnlyOnTheThresholdPickup)
{
    Fixture fixture;
    const std::vector<std::string> ids = {
        "photo_childhood", "book_father_diary", "photo_school_gate", "photo_family_dinner",
        "photo_old_house", "book_picture_book", "book_textbook", "book_recipe",
        "paper_drawing", "paper_letter_home"};
    for (std::size_t i = 0; i + 1 < ids.size(); ++i) {
        ASSERT_TRUE(pick(fixture.exploration, ids[i]).succeeded());
    }
    EXPECT_FALSE(hasExplorationEvent(fixture.exploration.drainEvents(),
                                     exploration::ExplorationEventType::BasementUnlocked));
    ASSERT_TRUE(pick(fixture.exploration, ids.back()).succeeded());
    const auto unlocking = fixture.exploration.drainEvents();
    EXPECT_TRUE(hasExplorationEvent(unlocking, exploration::ExplorationEventType::BasementUnlocked));
    ASSERT_TRUE(pick(fixture.exploration, "paper_movie_ticket").succeeded());
    EXPECT_FALSE(hasExplorationEvent(fixture.exploration.drainEvents(),
                                     exploration::ExplorationEventType::BasementUnlocked));
}

TEST(SystemIntegration, EnteringActivatesFiveRootAnomaliesAndEmitsEvents)
{
    Fixture fixture;
    ASSERT_FALSE(fixture.exploration.progress().basementUnlocked);
    fixture.system.enterBasement();
    EXPECT_TRUE(fixture.system.entered());
    EXPECT_EQ(fixture.system.activeAnomalies().size(), 5u);
    const auto events = fixture.system.drainEvents();
    EXPECT_TRUE(hasEvent(events, BasementEventType::Entered));
    int activations = 0;
    for (const auto& event : events) {
        activations += event.type == BasementEventType::AnomalyActivated ? 1 : 0;
    }
    EXPECT_EQ(activations, 5);
}

TEST(SystemIntegration, EnteringTheBasementIsIdempotent)
{
    Fixture fixture;
    fixture.system.enterBasement();
    const auto firstActive = fixture.system.activeAnomalies();
    const auto firstEvents = fixture.system.drainEvents();
    ASSERT_FALSE(firstEvents.empty());
    fixture.system.enterBasement();
    EXPECT_EQ(fixture.system.activeAnomalies(), firstActive);
    EXPECT_TRUE(fixture.system.drainEvents().empty());
    EXPECT_EQ(fixture.system.resolvedCount(), 0u);
}

TEST(SystemIntegration, TenResolvedAnomaliesLeaveTheTaskIncomplete)
{
    Fixture fixture;
    fixture.system.enterBasement();
    for (const auto& definition : fixture.system.config().anomalies) {
        if (definition.id != "confession_tape") {
            resolveAnomaly(fixture, definition.id);
        }
    }
    EXPECT_FALSE(fixture.system.taskComplete());
    EXPECT_FALSE(fixture.system.escapeUnlocked());
    EXPECT_EQ(fixture.system.resolvedCount(), 10u);
    EXPECT_EQ(fixture.system.state("confession_tape")->status, AnomalyStatus::Active);
}

TEST(SystemIntegration, FinalAnomalyWaitsForAllTenPrerequisites)
{
    Fixture fixture;
    fixture.system.enterBasement();
    for (const auto& definition : fixture.system.config().anomalies) {
        if (definition.id != "confession_tape" && definition.id != "phone_ringing" &&
            definition.id != "emergency_call") {
            resolveAnomaly(fixture, definition.id);
        }
    }
    EXPECT_EQ(fixture.system.state("phone_ringing")->status, AnomalyStatus::Active);
    EXPECT_EQ(fixture.system.state("emergency_call")->status, AnomalyStatus::Locked);
    EXPECT_EQ(fixture.system.state("confession_tape")->status, AnomalyStatus::Locked);
    resolveAnomaly(fixture, "phone_ringing");
    EXPECT_EQ(fixture.system.state("emergency_call")->status, AnomalyStatus::Active);
    EXPECT_EQ(fixture.system.state("confession_tape")->status, AnomalyStatus::Locked);
    resolveAnomaly(fixture, "emergency_call");
    EXPECT_EQ(fixture.system.state("confession_tape")->status, AnomalyStatus::Active);
}

TEST(SystemIntegration, SolvingAllElevenCompletesTheTaskExactlyOnce)
{
    Fixture fixture;
    fixture.system.enterBasement();
    fixture.system.drainEvents();
    resolveAll(fixture);
    EXPECT_TRUE(fixture.system.taskComplete());
    EXPECT_TRUE(fixture.system.escapeUnlocked());
    EXPECT_EQ(fixture.system.resolvedCount(), 11u);
    const auto events = fixture.system.drainEvents();
    int completions = 0;
    int unlocks = 0;
    for (const auto& event : events) {
        completions += event.type == BasementEventType::TaskCompleted ? 1 : 0;
        unlocks += event.type == BasementEventType::EscapeUnlocked ? 1 : 0;
    }
    EXPECT_EQ(completions, 1);
    EXPECT_EQ(unlocks, 1);
}

TEST(SystemIntegration, EveryResolvedAnomalyBecomesOneExplorationClue)
{
    Fixture fixture;
    unlockBasement(fixture);
    fixture.system.enterBasement();
    resolveAll(fixture);
    const auto progress = fixture.exploration.progress();
    EXPECT_EQ(progress.clueCollected, 11u);
    EXPECT_EQ(progress.clueTotal, 11u);
    for (const auto& definition : fixture.system.config().anomalies) {
        EXPECT_TRUE(fixture.exploration.inventory().contains(definition.rewardItemId))
            << definition.id;
    }
}

TEST(SystemIntegration, RepeatingACompletedAnomalyCannotGrantASecondClue)
{
    Fixture fixture;
    unlockBasement(fixture);
    fixture.system.enterBasement();
    resolveAll(fixture);
    fixture.exploration.drainEvents();
    fixture.system.drainEvents();
    const auto* breaker = fixture.system.definition("breaker");
    ASSERT_NE(breaker, nullptr);
    ASSERT_FALSE(breaker->steps.empty());
    const auto repeated = fixture.system.perform(actionFor(*breaker, breaker->steps.front()));
    EXPECT_EQ(repeated.status, ActionStatus::AlreadyResolved);
    EXPECT_FALSE(repeated.progressed());
    EXPECT_EQ(fixture.exploration.progress().clueCollected, 11u);
    EXPECT_TRUE(fixture.exploration.drainEvents().empty());
    EXPECT_TRUE(fixture.system.drainEvents().empty());
}

TEST(SystemIntegration, EscapeBeforeEntryIsRejected)
{
    Fixture fixture;
    const auto outcome = fixture.system.attemptEscape(true);
    EXPECT_EQ(outcome.status, EscapeStatus::NotEntered);
    EXPECT_FALSE(outcome.succeeded());
    EXPECT_FALSE(fixture.system.escaped());
}

TEST(SystemIntegration, EscapeWithAnIncompleteTaskNamesTheBlockedState)
{
    Fixture fixture;
    fixture.system.enterBasement();
    const auto outcome = fixture.system.attemptEscape(true);
    EXPECT_EQ(outcome.status, EscapeStatus::TaskIncomplete);
    EXPECT_FALSE(outcome.succeeded());
    EXPECT_NE(outcome.message.find("仍缺少"), std::string::npos);
    EXPECT_FALSE(fixture.system.escaped());
}

TEST(SystemIntegration, EscapeNeedsTheExitZoneAndSucceedsOnlyOnce)
{
    Fixture fixture;
    fixture.system.enterBasement();
    resolveAll(fixture);
    fixture.system.drainEvents();
    const auto away = fixture.system.attemptEscape(false);
    EXPECT_EQ(away.status, EscapeStatus::NotAtExitZone);
    EXPECT_FALSE(fixture.system.escaped());
    const auto success = fixture.system.attemptEscape(true);
    EXPECT_EQ(success.status, EscapeStatus::Success);
    EXPECT_TRUE(success.succeeded());
    EXPECT_TRUE(fixture.system.escaped());
    const auto repeated = fixture.system.attemptEscape(true);
    EXPECT_EQ(repeated.status, EscapeStatus::AlreadyEscaped);
    EXPECT_FALSE(repeated.succeeded());
    const auto events = fixture.system.drainEvents();
    int escaped = 0;
    for (const auto& event : events) {
        escaped += event.type == BasementEventType::Escaped ? 1 : 0;
    }
    EXPECT_EQ(escaped, 1);
}

TEST(SystemIntegration, FullFlowLeavesARestorableClueSnapshot)
{
    Fixture fixture;
    unlockBasement(fixture);
    fixture.system.enterBasement();
    resolveAll(fixture);
    EXPECT_TRUE(fixture.system.attemptEscape(true).succeeded());
    const auto snapshot = fixture.exploration.snapshot();
    ASSERT_EQ(snapshot.entries.size(), 22u);
    exploration::ExplorationService restored(fixture.explorationConfig, &fixture.repository);
    ASSERT_EQ(restored.restoreFromRepository(), exploration::RestoreStatus::Restored);
    const auto progress = restored.progress();
    EXPECT_EQ(progress.growthCollected, 11u);
    EXPECT_EQ(progress.clueCollected, 11u);
    EXPECT_EQ(progress.collectedItems, 22u);
    EXPECT_TRUE(progress.basementUnlocked);
}

TEST(SystemIntegration, RepairDefaultsMatchTheBasementTaskContract)
{
    const std::string path = qa::source_string("gameplay/repairs/defaults.json");
    const auto repairConfig = repairs::load(path.c_str());
    Fixture fixture;
    EXPECT_EQ(repairConfig.anomalies.size(), fixture.basementConfig.anomalies.size());
    EXPECT_EQ(repairConfig.taskRequiredAnomalies, fixture.basementConfig.taskRequiredAnomalies);
    for (const auto& expected : fixture.basementConfig.anomalies) {
        const auto found = std::find_if(
            repairConfig.anomalies.begin(), repairConfig.anomalies.end(),
            [&](const auto& value) { return value.id == expected.id; });
        ASSERT_NE(found, repairConfig.anomalies.end()) << expected.id;
        EXPECT_EQ(found->rewardItemId, expected.rewardItemId) << expected.id;
        EXPECT_FALSE(found->steps.empty()) << expected.id;
        EXPECT_NE(repairs::locate(found->steps.back().id), nullptr) << expected.id;
    }
}
