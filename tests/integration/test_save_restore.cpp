#include <gtest/gtest.h>
#include "qa_support.h"
#include "exploration/exploration_system.h"
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

exploration::ExplorationConfig actualConfig()
{
    return exploration::load_config_file(
        qa::source_string("exploration/config/collectibles.json"));
}

exploration::PickupResult pick(exploration::ExplorationService& service, const std::string& id)
{
    exploration::InteractionCandidate candidate;
    candidate.interactableId = "qa/" + id;
    candidate.itemId = id;
    candidate.enabled = true;
    return service.pickUp(candidate);
}

std::vector<std::string> growthIds(const exploration::ExplorationConfig& config)
{
    std::vector<std::string> result;
    for (const auto& item : config.items) {
        if (exploration::group_of(item.category) == exploration::ItemGroup::GrowthMaterial) {
            result.push_back(item.id);
        }
    }
    return result;
}

struct ThrowingRepository : exploration::IExplorationRepository {
    bool throwOnLoad = false;
    bool throwOnSave = false;
    std::optional<exploration::ExplorationSnapshot> stored;

    std::optional<exploration::ExplorationSnapshot> load() override
    {
        if (throwOnLoad) {
            throw std::runtime_error("disk unavailable");
        }
        return stored;
    }

    bool save(const exploration::ExplorationSnapshot& value) override
    {
        if (throwOnSave) {
            throw std::runtime_error("disk full");
        }
        stored = value;
        return true;
    }
};

} // namespace

TEST(SaveRestore, EmptyServiceSnapshotsSchemaOneAndNoEntries)
{
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationService service(actualConfig(), &repository);
    const auto snapshot = service.snapshot();
    EXPECT_EQ(snapshot.schemaVersion, 1u);
    EXPECT_TRUE(snapshot.entries.empty());
    EXPECT_FALSE(repository.load().has_value());
}

TEST(SaveRestore, PickupWritesStableIdsInAcquisitionOrder)
{
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationService service(actualConfig(), &repository);
    const auto ids = growthIds(actualConfig());
    ASSERT_GE(ids.size(), 3u);
    ASSERT_TRUE(pick(service, ids[2]).succeeded());
    ASSERT_TRUE(pick(service, ids[0]).succeeded());
    const auto saved = repository.load();
    ASSERT_TRUE(saved.has_value());
    ASSERT_EQ(saved->entries.size(), 2u);
    EXPECT_EQ(saved->entries[0].itemId, ids[2]);
    EXPECT_EQ(saved->entries[1].itemId, ids[0]);
    EXPECT_FALSE(saved->entries[0].viewed);
    EXPECT_FALSE(saved->entries[1].viewed);
}

TEST(SaveRestore, ViewingAnItemPersistsOnlyItsStableState)
{
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationService service(actualConfig(), &repository);
    const auto ids = growthIds(actualConfig());
    ASSERT_TRUE(pick(service, ids[0]).succeeded());
    ASSERT_TRUE(repository.load().has_value());
    EXPECT_FALSE(repository.load()->entries[0].viewed);
    auto view = service.openItem(ids[0]);
    ASSERT_TRUE(view.succeeded());
    EXPECT_TRUE(view.view->firstView);
    const auto saved = repository.load();
    ASSERT_TRUE(saved.has_value());
    ASSERT_EQ(saved->entries.size(), 1u);
    EXPECT_TRUE(saved->entries[0].viewed);
    auto second = service.openItem(ids[0]);
    ASSERT_TRUE(second.succeeded());
    EXPECT_FALSE(second.view->firstView);
    EXPECT_TRUE(repository.load()->entries[0].viewed);
    EXPECT_EQ(repository.load()->entries[0].itemId, ids[0]);
}

TEST(SaveRestore, RestoreReconstructsOrderAndViewedFlags)
{
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationConfig config = actualConfig();
    exploration::ExplorationService source(config, &repository);
    const auto ids = growthIds(config);
    ASSERT_GE(ids.size(), 3u);
    ASSERT_TRUE(pick(source, ids[1]).succeeded());
    ASSERT_TRUE(pick(source, ids[2]).succeeded());
    ASSERT_TRUE(pick(source, ids[0]).succeeded());
    ASSERT_TRUE(source.openItem(ids[2]).succeeded());
    exploration::ExplorationService restored(config, &repository);
    ASSERT_EQ(restored.restoreFromRepository(), exploration::RestoreStatus::Restored);
    ASSERT_EQ(restored.inventory().size(), 3u);
    EXPECT_EQ(restored.inventory().entries()[0].itemId, ids[1]);
    EXPECT_EQ(restored.inventory().entries()[1].itemId, ids[2]);
    EXPECT_EQ(restored.inventory().entries()[2].itemId, ids[0]);
    EXPECT_FALSE(restored.inventory().entries()[0].viewed);
    EXPECT_TRUE(restored.inventory().entries()[1].viewed);
    EXPECT_FALSE(restored.inventory().entries()[2].viewed);
    EXPECT_EQ(restored.progress().growthCollected, 3u);
}

TEST(SaveRestore, UnsupportedSchemaIsRejectedWithoutRestoring)
{
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationSnapshot bad;
    bad.schemaVersion = 99;
    ASSERT_TRUE(repository.save(bad));
    exploration::ExplorationService service(actualConfig(), &repository);
    EXPECT_EQ(service.restoreFromRepository(), exploration::RestoreStatus::InvalidSnapshot);
    EXPECT_TRUE(service.inventory().entries().empty());
}

TEST(SaveRestore, UnknownItemIdMakesWholeSnapshotInvalid)
{
    exploration::MemoryExplorationRepository repository;
    const auto ids = growthIds(actualConfig());
    exploration::ExplorationSnapshot snapshot;
    snapshot.entries.push_back({ids[0], false});
    snapshot.entries.push_back({"not_in_catalog", false});
    ASSERT_TRUE(repository.save(snapshot));
    exploration::ExplorationService service(actualConfig(), &repository);
    EXPECT_EQ(service.restoreFromRepository(), exploration::RestoreStatus::InvalidSnapshot);
    EXPECT_TRUE(service.inventory().entries().empty());
}

TEST(SaveRestore, DuplicateItemIdsMakeWholeSnapshotInvalid)
{
    exploration::MemoryExplorationRepository repository;
    const auto ids = growthIds(actualConfig());
    exploration::ExplorationSnapshot snapshot;
    snapshot.entries.push_back({ids[0], false});
    snapshot.entries.push_back({ids[0], true});
    ASSERT_TRUE(repository.save(snapshot));
    exploration::ExplorationService service(actualConfig(), &repository);
    EXPECT_EQ(service.restoreFromRepository(), exploration::RestoreStatus::InvalidSnapshot);
    EXPECT_TRUE(service.inventory().entries().empty());
}

TEST(SaveRestore, SnapshotLargerThanConfiguredCapacityIsInvalid)
{
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationConfig config = actualConfig();
    config.inventoryCapacity = 1;
    const auto ids = growthIds(config);
    exploration::ExplorationSnapshot snapshot;
    snapshot.entries.push_back({ids[0], false});
    snapshot.entries.push_back({ids[1], false});
    ASSERT_TRUE(repository.save(snapshot));
    exploration::ExplorationService service(config, &repository);
    EXPECT_EQ(service.restoreFromRepository(), exploration::RestoreStatus::InvalidSnapshot);
    EXPECT_TRUE(service.inventory().entries().empty());
}

TEST(SaveRestore, InvalidRestoreLeavesLiveInventoryUntouched)
{
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationConfig config = actualConfig();
    exploration::ExplorationService service(config, &repository);
    const auto ids = growthIds(config);
    ASSERT_TRUE(pick(service, ids[1]).succeeded());
    exploration::ExplorationSnapshot bad;
    bad.entries.push_back({"not_in_catalog", false});
    ASSERT_TRUE(repository.save(bad));
    EXPECT_EQ(service.restoreFromRepository(), exploration::RestoreStatus::InvalidSnapshot);
    ASSERT_EQ(service.inventory().size(), 1u);
    EXPECT_EQ(service.inventory().entries()[0].itemId, ids[1]);
    EXPECT_EQ(service.progress().growthCollected, 1u);
    ASSERT_TRUE(service.inventory().contains(ids[1]));
}

TEST(SaveRestore, ServiceWithoutRepositoryHasNothingToLoad)
{
    exploration::ExplorationService service(actualConfig());
    EXPECT_EQ(service.restoreFromRepository(), exploration::RestoreStatus::NoSavedState);
    EXPECT_TRUE(service.inventory().entries().empty());
    EXPECT_TRUE(pick(service, growthIds(actualConfig())[0]).succeeded());
}

TEST(SaveRestore, RepositoryLoadExceptionBecomesStorageError)
{
    ThrowingRepository repository;
    repository.throwOnLoad = true;
    exploration::ExplorationService service(actualConfig(), &repository);
    EXPECT_EQ(service.restoreFromRepository(), exploration::RestoreStatus::StorageError);
    EXPECT_TRUE(service.inventory().entries().empty());
}

TEST(SaveRestore, RepositorySaveExceptionRollsBackPickup)
{
    ThrowingRepository repository;
    repository.throwOnSave = true;
    exploration::ExplorationService service(actualConfig(), &repository);
    const auto ids = growthIds(actualConfig());
    const auto result = pick(service, ids[0]);
    EXPECT_EQ(result.status, exploration::PickupStatus::PersistenceFailed);
    EXPECT_FALSE(result.succeeded());
    EXPECT_TRUE(service.inventory().entries().empty());
    EXPECT_EQ(service.progress().growthCollected, 0u);
    EXPECT_TRUE(service.drainEvents().empty());
}

TEST(SaveRestore, FalseFromRepositorySaveAlsoRollsBackPickup)
{
    exploration::MemoryExplorationRepository repository;
    repository.setFailSaves(true);
    exploration::ExplorationService service(actualConfig(), &repository);
    const auto ids = growthIds(actualConfig());
    const auto result = pick(service, ids[0]);
    EXPECT_EQ(result.status, exploration::PickupStatus::PersistenceFailed);
    EXPECT_TRUE(service.inventory().entries().empty());
    EXPECT_FALSE(repository.load().has_value());
    EXPECT_TRUE(service.drainEvents().empty());
}

TEST(SaveRestore, ResetClearsLiveStateButKeepsLastStoredSnapshot)
{
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationConfig config = actualConfig();
    exploration::ExplorationService service(config, &repository);
    const auto ids = growthIds(config);
    ASSERT_TRUE(pick(service, ids[0]).succeeded());
    service.reset();
    EXPECT_TRUE(service.inventory().entries().empty());
    ASSERT_TRUE(repository.load().has_value());
    EXPECT_EQ(repository.load()->entries.size(), 1u);
    EXPECT_EQ(service.restoreFromRepository(), exploration::RestoreStatus::Restored);
    EXPECT_TRUE(service.inventory().contains(ids[0]));
}

TEST(SaveRestore, SuccessfulRestoreDropsPendingInMemoryEvents)
{
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationConfig config = actualConfig();
    exploration::ExplorationService service(config, &repository);
    const auto ids = growthIds(config);
    ASSERT_TRUE(pick(service, ids[0]).succeeded());
    ASSERT_FALSE(service.drainEvents().empty());
    ASSERT_TRUE(pick(service, ids[1]).succeeded());
    ASSERT_FALSE(service.drainEvents().empty());
    ASSERT_EQ(service.restoreFromRepository(), exploration::RestoreStatus::Restored);
    EXPECT_TRUE(service.drainEvents().empty());
    EXPECT_EQ(service.inventory().size(), 2u);
}

TEST(SaveRestore, BLOCKEDFullGameSaveManagerHasNoImplementation)
{
    GTEST_SKIP() << "BLOCKED: gameplay/save.h declares SaveManager but has no implementation "
                    "in this repository; only the exploration snapshot component is covered.";
}

TEST(SaveRestore, BLOCKEDFullSaveFileRoundTrip)
{
    GTEST_SKIP() << "BLOCKED: no implemented game::SaveManager::save/load(file) to exercise.";
}

TEST(SaveRestore, BLOCKEDCorruptFullSaveRecovery)
{
    GTEST_SKIP() << "BLOCKED: corrupt-file recovery belongs to the unimplemented full SaveManager.";
}

TEST(SaveRestore, BLOCKEDFullSaveVersionCompatibility)
{
    GTEST_SKIP() << "BLOCKED: save schema migration is not implemented for game::SaveData.";
}

TEST(SaveRestore, BLOCKEDAutosaveManualSlotsAndChapterRestore)
{
    GTEST_SKIP() << "BLOCKED: native autosave/manual WebView2 slots and game::SaveManager::restore "
                    "are not exposed to this C++ test process.";
}
