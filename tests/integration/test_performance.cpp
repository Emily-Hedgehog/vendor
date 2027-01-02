#include <gtest/gtest.h>
#include "qa_support.h"
#include "exploration/exploration_system.h"
#include "basement/anomaly_system.h"
#include "monologue.h"
#include "controller.h"
#include <chrono>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace {

template <class F>
double milliseconds(F&& action)
{
    const auto begin = std::chrono::steady_clock::now();
    action();
    return std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - begin).count();
}

exploration::ExplorationConfig explorationConfig()
{
    return exploration::load_config_file(
        qa::source_string("exploration/config/collectibles.json"));
}

basement::BasementConfig anomalyConfig()
{
    return basement::load_basement_config_file(
        qa::source_string("basement/config/anomalies.json"));
}

exploration::PickupResult pick(exploration::ExplorationService& service, const std::string& id)
{
    exploration::InteractionCandidate candidate;
    candidate.interactableId = "perf/" + id;
    candidate.itemId = id;
    return service.pickUp(candidate);
}

basement::PuzzleAction actionFor(const basement::AnomalyDefinition& definition,
                                 const basement::PuzzleStepDefinition& step)
{
    const bool numeric = step.action == basement::PuzzleActionType::TuneFrequency ||
                         step.action == basement::PuzzleActionType::SetClock;
    basement::PuzzleAction action;
    action.anomalyId = definition.id;
    action.type = step.action;
    action.key = step.key;
    action.value = numeric ? step.value : 0.0;
    return action;
}

void resolveAll(basement::BasementAnomalySystem& system)
{
    for (const auto& definition : system.config().anomalies) {
        for (const auto& step : definition.steps) {
            system.perform(actionFor(definition, step));
        }
    }
}

} // namespace

TEST(Performance, SelectInteractableScansTenThousandCandidates)
{
    exploration::ExplorationConfig config = explorationConfig();
    exploration::ExplorationService service(config);
    const std::string id = config.items.front().id;
    std::vector<exploration::InteractionCandidate> candidates;
    candidates.reserve(10000);
    for (int i = 0; i < 10000; ++i) {
        auto candidate = qa::candidate("perf/out/" + std::to_string(i), id, 0.0f, 1.6f, -20.0f);
        candidate.priority = i;
        candidates.push_back(std::move(candidate));
    }
    const auto found = service.selectInteractable(qa::view(), candidates);
    EXPECT_FALSE(found.has_value());
    const double elapsed = milliseconds([&] {
        for (int i = 0; i < 20; ++i) {
            EXPECT_FALSE(service.selectInteractable(qa::view(), candidates).has_value());
        }
    });
    EXPECT_LT(elapsed, 3000.0);
}

TEST(Performance, SelectInteractableResolvesFiftyThousandOverlappingCandidates)
{
    exploration::ExplorationConfig config = explorationConfig();
    exploration::ExplorationService service(config);
    const std::string id = config.items.front().id;
    std::vector<exploration::InteractionCandidate> candidates;
    candidates.reserve(50000);
    for (int i = 0; i < 50000; ++i) {
        candidates.push_back(qa::candidate("perf/" + std::to_string(i), id, 0.0f, 1.6f, -1.0f));
    }
    std::optional<exploration::InteractionCandidate> found;
    const double elapsed = milliseconds([&] {
        found = service.selectInteractable(qa::view(), candidates);
    });
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found->interactableId, "perf/0");
    EXPECT_LT(elapsed, 2000.0);
}

TEST(Performance, RepeatedEmptySelectionStaysBelowBudget)
{
    exploration::ExplorationConfig config = explorationConfig();
    exploration::ExplorationService service(config);
    const std::vector<exploration::InteractionCandidate> empty;
    int selected = 0;
    const double elapsed = milliseconds([&] {
        for (int i = 0; i < 100000; ++i) {
            selected += service.selectInteractable(qa::view(), empty).has_value() ? 1 : 0;
        }
    });
    EXPECT_EQ(selected, 0);
    EXPECT_LT(elapsed, 2000.0);
}

TEST(Performance, FillingARealInventoryThroughPickups)
{
    exploration::ExplorationConfig config = explorationConfig();
    exploration::ExplorationService service(config);
    const std::vector<std::string> ids = [&] {
        std::vector<std::string> result;
        for (const auto& item : config.items) {
            if (exploration::group_of(item.category) == exploration::ItemGroup::GrowthMaterial) {
                result.push_back(item.id);
            }
        }
        return result;
    }();
    const double elapsed = milliseconds([&] {
        for (const auto& id : ids) {
            ASSERT_TRUE(pick(service, id).succeeded());
        }
    });
    EXPECT_EQ(service.inventory().size(), ids.size());
    EXPECT_LT(elapsed, 1000.0);
}

TEST(Performance, TenThousandDuplicatePickupRequests)
{
    exploration::ExplorationConfig config = explorationConfig();
    exploration::ExplorationService service(config);
    const std::string id = config.items.front().id;
    ASSERT_TRUE(pick(service, id).succeeded());
    int rejected = 0;
    const double elapsed = milliseconds([&] {
        for (int i = 0; i < 10000; ++i) {
            rejected += pick(service, id).status == exploration::PickupStatus::AlreadyCollected ? 1 : 0;
        }
    });
    EXPECT_EQ(rejected, 10000);
    EXPECT_EQ(service.inventory().size(), 1u);
    EXPECT_LT(elapsed, 1500.0);
}

TEST(Performance, FiftyThousandHintQueriesAreReadOnly)
{
    exploration::ExplorationConfig config = explorationConfig();
    exploration::ExplorationService service(config);
    const auto candidate = qa::candidate("perf/hint", config.items.front().id);
    int available = 0;
    const double elapsed = milliseconds([&] {
        for (int i = 0; i < 50000; ++i) {
            available += service.queryHint(candidate).code ==
                exploration::InteractionHintCode::PickupAvailable ? 1 : 0;
        }
    });
    EXPECT_EQ(available, 50000);
    EXPECT_TRUE(service.inventory().entries().empty());
    EXPECT_LT(elapsed, 2000.0);
}

TEST(Performance, InventoryAddAndDuplicateLookupAtLargeCapacity)
{
    exploration::Inventory inventory(100000);
    const double elapsed = milliseconds([&] {
        for (int i = 0; i < 100000; ++i) {
            const auto definition = qa::item("bulk/" + std::to_string(i));
            ASSERT_EQ(inventory.add(definition), exploration::InventoryAddResult::Added);
        }
    });
    EXPECT_EQ(inventory.size(), 100000u);
    EXPECT_TRUE(inventory.full());
    EXPECT_LT(elapsed, 3000.0);
}

TEST(Performance, InventoryCategoryAndGroupFiltersScale)
{
    exploration::Inventory inventory(100000);
    for (int i = 0; i < 100000; ++i) {
        inventory.add(qa::item("bulk/" + std::to_string(i),
                               exploration::ItemCategory::Photo));
    }
    std::vector<const exploration::InventoryEntry*> photos;
    std::vector<const exploration::InventoryEntry*> clues;
    const double elapsed = milliseconds([&] {
        photos = inventory.entries_of(exploration::ItemCategory::Photo);
        clues = inventory.entries_of(exploration::ItemGroup::MemoryClue);
    });
    EXPECT_EQ(photos.size(), 100000u);
    EXPECT_TRUE(clues.empty());
    EXPECT_LT(elapsed, 2000.0);
}

TEST(Performance, SnapshotRestoreReconstructsTwoHundredItemsRepeatedly)
{
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationConfig config = explorationConfig();
    config.items.clear();
    config.basementRule = {};
    config.inventoryCapacity = 200;
    for (int i = 0; i < 200; ++i) {
        config.items.push_back(qa::item("bulk/" + std::to_string(i)));
    }
    exploration::ExplorationService source(config, &repository);
    for (const auto& item : config.items) {
        ASSERT_TRUE(pick(source, item.id).succeeded());
    }
    exploration::ExplorationService target(config, &repository);
    int restored = 0;
    const double elapsed = milliseconds([&] {
        for (int i = 0; i < 200; ++i) {
            restored += target.restoreFromRepository() == exploration::RestoreStatus::Restored ? 1 : 0;
        }
    });
    EXPECT_EQ(restored, 200);
    EXPECT_EQ(target.inventory().size(), 200u);
    EXPECT_LT(elapsed, 3000.0);
}

TEST(Performance, RepeatedBasementConfigLoadsStayValid)
{
    int loaded = 0;
    const double elapsed = milliseconds([&] {
        for (int i = 0; i < 100; ++i) {
            const auto config = anomalyConfig();
            loaded += config.anomalies.size() == 11 ? 1 : 0;
        }
    });
    EXPECT_EQ(loaded, 100);
    EXPECT_LT(elapsed, 3000.0);
}

TEST(Performance, TenThousandRejectedActionsBeforeEntry)
{
    exploration::ExplorationService exploration(explorationConfig());
    auto config = anomalyConfig();
    basement::BasementAnomalySystem system(std::move(config), exploration);
    int notEntered = 0;
    const double elapsed = milliseconds([&] {
        for (int i = 0; i < 10000; ++i) {
            notEntered += system.perform({"breaker", basement::PuzzleActionType::CollectPart,
                                          "fuse_01", 0.0}).status ==
                basement::ActionStatus::NotEntered ? 1 : 0;
        }
    });
    EXPECT_EQ(notEntered, 10000);
    EXPECT_LT(elapsed, 1500.0);
}

TEST(Performance, ResolveAllElevenAnomaliesFiftyTimes)
{
    int completions = 0;
    const double elapsed = milliseconds([&] {
        for (int i = 0; i < 50; ++i) {
            exploration::ExplorationService exploration(explorationConfig());
            auto config = anomalyConfig();
            basement::BasementAnomalySystem system(std::move(config), exploration);
            system.enterBasement();
            resolveAll(system);
            completions += system.taskComplete() ? 1 : 0;
        }
    });
    EXPECT_EQ(completions, 50);
    EXPECT_LT(elapsed, 3000.0);
}

TEST(Performance, RepairControllerSelectsTwentyThousandTimes)
{
    exploration::ExplorationService exploration(explorationConfig());
    const std::string path = qa::source_string("gameplay/repairs/defaults.json");
    basement::BasementAnomalySystem system(repairs::load(path.c_str()), exploration);
    system.enterBasement();
    repairs::Controller controller;
    repairs::Input input;
    input.zone = 1;
    int selected = 0;
    const double elapsed = milliseconds([&] {
        for (int i = 0; i < 20000; ++i) {
            selected += controller.select(system, input).place != nullptr ? 1 : 0;
        }
    });
    EXPECT_EQ(selected, 20000);
    EXPECT_LT(elapsed, 2000.0);
}

TEST(Performance, MonologueProducesTenThousandLinesWithinBudget)
{
    spirit::Monologue story;
    std::vector<std::string> lines;
    lines.reserve(10000);
    const auto begin = std::chrono::steady_clock::now();
    ASSERT_TRUE(story.update(5.0).has_value());
    ASSERT_TRUE(story.update(9.0).has_value());
    for (int i = 0; i < 9998; ++i) {
        auto line = story.update(40.0);
        ASSERT_TRUE(line.has_value()) << i;
        ASSERT_FALSE(line->generated);
        lines.push_back(line->text);
    }
    const double elapsed = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - begin).count();
    EXPECT_EQ(lines.size(), 9998u);
    EXPECT_FALSE(lines.empty());
    EXPECT_LT(elapsed, 3000.0);
}

TEST(Performance, BLOCKEDInGameFpsAtTargetResolutions)
{
    GTEST_SKIP() << "BLOCKED: frame timing needs the GPU/GLFW game loop; component timings above "
                    "are not an in-game FPS measurement.";
}

TEST(Performance, BLOCKEDThirtyMinuteCpuUsage)
{
    GTEST_SKIP() << "BLOCKED: continuous in-game CPU sampling is not exposed by the engine.";
}

TEST(Performance, BLOCKEDThirtyMinuteMemorySoak)
{
    GTEST_SKIP() << "BLOCKED: 30-minute game soak and process working-set tracking require a "
                    "long-running visible game session.";
}

TEST(Performance, BLOCKEDResolutionWindowAndHardwareCompatibility)
{
    GTEST_SKIP() << "BLOCKED: automated multi-resolution/hardware matrix is not implemented.";
}

TEST(Performance, BLOCKEDContinuousInputRestartAndLongPlayStability)
{
    GTEST_SKIP() << "BLOCKED: end-to-end input soak, restart and four-chapter runtime stability "
                    "cannot be exercised headlessly in this suite.";
}

TEST(Performance, BLOCKEDLiveOllamaLatencyAndFallbackTiming)
{
    GTEST_SKIP() << "BLOCKED: no live Ollama/model endpoint is available in the test environment; "
                    "real AI response latency is unmeasured.";
}

