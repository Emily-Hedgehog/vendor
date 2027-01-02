#include <gtest/gtest.h>

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "qa_support.h"

namespace
{
using exploration::ExplorationConfig;
using exploration::ExplorationEvent;
using exploration::ExplorationEventType;
using exploration::ExplorationService;
using exploration::ExplorationSnapshot;
using exploration::IExplorationRepository;
using exploration::InventoryAddResult;
using exploration::ItemCategory;
using exploration::ItemDefinition;
using exploration::ItemId;
using exploration::PickupResult;
using exploration::PickupStatus;

ExplorationConfig makeConfig(std::vector<ItemDefinition> items,
                             std::size_t capacity,
                             std::size_t minimumGrowth = 0,
                             std::vector<ItemId> required = {})
{
    ExplorationConfig config;
    config.inventoryCapacity = capacity;
    config.items = std::move(items);
    config.basementRule.minimumGrowthCollected = minimumGrowth;
    config.basementRule.requiredItemIds = std::move(required);
    return config;
}

class RecordingRepository final : public IExplorationRepository
{
public:
    std::optional<ExplorationSnapshot> load() override { return saved_; }

    bool save(const ExplorationSnapshot& snapshot) override
    {
        saved_ = snapshot;
        ++saveCalls;
        return true;
    }

    const std::optional<ExplorationSnapshot>& saved() const { return saved_; }

    int saveCalls = 0;

private:
    std::optional<ExplorationSnapshot> saved_;
};

class ThrowingSaveRepository final : public IExplorationRepository
{
public:
    std::optional<ExplorationSnapshot> load() override { return std::nullopt; }

    bool save(const ExplorationSnapshot&) override
    {
        throw std::runtime_error("simulated disk failure");
    }
};
} // namespace

TEST(PickupTest, PickUpAddsKnownEnabledItem)
{
    ExplorationService service(makeConfig({qa::item("photo")}, 4));
    const auto candidate = qa::candidate("desk", "photo", 0.0f, 0.0f, -1.0f);

    const PickupResult result = service.pickUp(candidate);

    ASSERT_EQ(result.status, PickupStatus::Success);
    EXPECT_TRUE(result.succeeded());
    EXPECT_EQ(result.itemId, "photo");
    EXPECT_EQ(result.message, std::string("已拾取「QA photo」"));
    EXPECT_TRUE(service.inventory().contains("photo"));
    const exploration::InventoryEntry* entry = service.inventory().find("photo");
    ASSERT_NE(entry, nullptr);
    EXPECT_EQ(entry->category, ItemCategory::Photo);
    EXPECT_EQ(entry->group, exploration::ItemGroup::GrowthMaterial);
    EXPECT_EQ(entry->acquiredSequence, 0u);
    EXPECT_FALSE(entry->viewed);
    EXPECT_EQ(result.progress.collectedItems, 1u);
    EXPECT_EQ(result.progress.totalItems, 1u);
    EXPECT_FLOAT_EQ(result.progress.completionPercent, 100.0f);
}

TEST(PickupTest, SuccessfulPickUpPublishesCollectedThenProgressChangedEvents)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book)}, 4));
    const PickupResult result = service.pickUp(qa::candidate("desk", "photo"));
    ASSERT_TRUE(result.succeeded());

    const std::vector<ExplorationEvent> events = service.drainEvents();

    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].type, ExplorationEventType::ItemCollected);
    EXPECT_EQ(events[0].itemId, "photo");
    EXPECT_TRUE(events[0].firstTime);
    EXPECT_EQ(events[0].progress.collectedItems, 1u);
    EXPECT_EQ(events[1].type, ExplorationEventType::ProgressChanged);
    EXPECT_EQ(events[1].itemId, "photo");
    EXPECT_FALSE(events[1].firstTime);
    EXPECT_EQ(events[1].progress.collectedItems, 1u);
    EXPECT_EQ(events[1].progress.totalItems, 2u);
    EXPECT_NEAR(events[1].progress.completionPercent, 50.0f, 1.0e-4f);
    EXPECT_TRUE(service.drainEvents().empty());
}

TEST(PickupTest, PickUpDoesNotMarkItemViewed)
{
    ExplorationService service(makeConfig({qa::item("photo")}, 4));
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    ASSERT_NE(service.inventory().find("photo"), nullptr);
    ASSERT_FALSE(service.inventory().find("photo")->viewed);

    const exploration::ViewResult viewed = service.openItem("photo");

    ASSERT_TRUE(viewed.succeeded());
    ASSERT_TRUE(viewed.view.has_value());
    EXPECT_TRUE(viewed.view->firstView);
    EXPECT_TRUE(service.inventory().find("photo")->viewed);
}

TEST(PickupTest, SuccessfulPickUpPersistsSnapshot)
{
    exploration::MemoryExplorationRepository repository;
    ExplorationService service(makeConfig({qa::item("photo")}, 4), &repository);
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());

    const std::optional<ExplorationSnapshot> saved = repository.load();

    ASSERT_TRUE(saved.has_value());
    EXPECT_EQ(saved->schemaVersion, 1u);
    ASSERT_EQ(saved->entries.size(), 1u);
    EXPECT_EQ(saved->entries[0].itemId, "photo");
    EXPECT_FALSE(saved->entries[0].viewed);
}

TEST(PickupTest, ConfiguredCapacityIsEnforcedAtPickup)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book), qa::item("paper", ItemCategory::Paper)}, 2));
    EXPECT_FALSE(service.inventory().full());
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    EXPECT_FALSE(service.inventory().full());
    ASSERT_TRUE(service.pickUp(qa::candidate("shelf", "book")).succeeded());
    EXPECT_TRUE(service.inventory().full());
    service.drainEvents();

    const PickupResult third = service.pickUp(qa::candidate("box", "paper"));

    EXPECT_EQ(third.status, PickupStatus::InventoryFull);
    EXPECT_EQ(third.message, std::string("背包已满，无法拾取"));
    EXPECT_EQ(third.itemId, "paper");
    EXPECT_EQ(service.inventory().size(), 2u);
    EXPECT_FALSE(service.inventory().contains("paper"));
    EXPECT_EQ(third.progress.collectedItems, 2u);
    EXPECT_EQ(third.progress.totalItems, 3u);
    EXPECT_TRUE(service.drainEvents().empty());
}

TEST(PickupTest, DuplicatePickUpOfSameItemIsRejected)
{
    ExplorationService service(makeConfig({qa::item("photo")}, 4));
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    service.drainEvents();

    const PickupResult duplicate = service.pickUp(qa::candidate("desk", "photo"));

    EXPECT_EQ(duplicate.status, PickupStatus::AlreadyCollected);
    EXPECT_FALSE(duplicate.succeeded());
    EXPECT_EQ(duplicate.message, std::string("物品已收集，不能重复拾取"));
    EXPECT_EQ(duplicate.itemId, "photo");
    EXPECT_EQ(service.inventory().size(), 1u);
    EXPECT_EQ(duplicate.progress.collectedItems, 1u);
    EXPECT_TRUE(service.drainEvents().empty());
}

TEST(PickupTest, SecondSceneCandidateForSameItemIsRejected)
{
    ExplorationService service(makeConfig({qa::item("photo")}, 4));

    const PickupResult first = service.pickUp(
        qa::candidate("desk-photo", "photo", 0.0f, 1.6f, -1.0f));
    const PickupResult second = service.pickUp(
        qa::candidate("wall-photo", "photo", 5.0f, 1.6f, -4.0f));

    ASSERT_TRUE(first.succeeded());
    EXPECT_EQ(second.status, PickupStatus::AlreadyCollected);
    EXPECT_EQ(service.inventory().size(), 1u);
    ASSERT_NE(service.inventory().find("photo"), nullptr);
    EXPECT_EQ(service.inventory().find("photo")->acquiredSequence, 0u);
    const std::vector<ExplorationEvent> events = service.drainEvents();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].type, ExplorationEventType::ItemCollected);
    EXPECT_EQ(events[0].itemId, "photo");
    EXPECT_EQ(events[1].type, ExplorationEventType::ProgressChanged);
}

TEST(PickupTest, UnknownItemIsRejectedWithoutStateChange)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book)}, 4));

    const PickupResult result = service.pickUp(
        qa::candidate("ghost", "missing", 0.0f, 0.0f, -0.2f));

    EXPECT_EQ(result.status, PickupStatus::UnknownItem);
    EXPECT_EQ(result.message, std::string("未知物品：missing"));
    EXPECT_EQ(result.itemId, "missing");
    EXPECT_EQ(result.progress.collectedItems, 0u);
    EXPECT_EQ(result.progress.totalItems, 2u);
    EXPECT_TRUE(service.inventory().entries().empty());
    EXPECT_TRUE(service.drainEvents().empty());

    auto disabledUnknown = qa::candidate("ghost", "missing");
    disabledUnknown.enabled = false;
    EXPECT_EQ(service.pickUp(disabledUnknown).status, PickupStatus::UnknownItem);
}

TEST(PickupTest, DisabledCandidateIsUnavailable)
{
    ExplorationService service(makeConfig({qa::item("photo")}, 4));
    auto disabled = qa::candidate("desk", "photo");
    disabled.enabled = false;

    const PickupResult result = service.pickUp(disabled);

    EXPECT_EQ(result.status, PickupStatus::Unavailable);
    EXPECT_FALSE(result.succeeded());
    EXPECT_EQ(result.message, std::string("该物品当前不可拾取"));
    EXPECT_FALSE(service.inventory().contains("photo"));
    EXPECT_EQ(result.progress.collectedItems, 0u);
    EXPECT_TRUE(service.drainEvents().empty());
}

TEST(PickupTest, DisabledCheckPrecedesAlreadyCollectedCheck)
{
    ExplorationService service(makeConfig({qa::item("photo")}, 4));
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    service.drainEvents();
    auto disabled = qa::candidate("desk", "photo");
    disabled.enabled = false;

    const PickupResult result = service.pickUp(disabled);

    EXPECT_EQ(result.status, PickupStatus::Unavailable);
    EXPECT_EQ(result.message, std::string("该物品当前不可拾取"));
    EXPECT_EQ(service.inventory().size(), 1u);
    EXPECT_TRUE(service.drainEvents().empty());
}

TEST(PickupTest, FullInventoryRejectsNewItem)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book)}, 1));
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    service.drainEvents();
    ASSERT_TRUE(service.inventory().full());

    const PickupResult result = service.pickUp(qa::candidate("shelf", "book"));

    EXPECT_EQ(result.status, PickupStatus::InventoryFull);
    EXPECT_EQ(result.message, std::string("背包已满，无法拾取"));
    EXPECT_TRUE(service.inventory().contains("photo"));
    EXPECT_FALSE(service.inventory().contains("book"));
    EXPECT_EQ(result.progress.collectedItems, 1u);
    EXPECT_EQ(result.progress.totalItems, 2u);
    EXPECT_TRUE(service.drainEvents().empty());
}

TEST(PickupTest, AlreadyCollectedTakesPrecedenceOverFullInventory)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book)}, 1));
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    service.drainEvents();

    const PickupResult again = service.pickUp(qa::candidate("desk", "photo"));
    const PickupResult other = service.pickUp(qa::candidate("shelf", "book"));

    EXPECT_EQ(again.status, PickupStatus::AlreadyCollected);
    EXPECT_EQ(other.status, PickupStatus::InventoryFull);
    EXPECT_EQ(service.inventory().size(), 1u);
    EXPECT_TRUE(service.drainEvents().empty());
}

TEST(PickupTest, RepositorySaveFailureRollsBackInventory)
{
    exploration::MemoryExplorationRepository repository;
    repository.setFailSaves(true);
    ExplorationService service(makeConfig({qa::item("photo")}, 4), &repository);

    const PickupResult result = service.pickUp(qa::candidate("desk", "photo"));

    EXPECT_EQ(result.status, PickupStatus::PersistenceFailed);
    EXPECT_FALSE(result.succeeded());
    EXPECT_EQ(result.message, std::string("保存进度失败，物品未拾取，请重试"));
    EXPECT_EQ(result.itemId, "photo");
    EXPECT_FALSE(service.inventory().contains("photo"));
    EXPECT_TRUE(service.inventory().entries().empty());
    EXPECT_EQ(result.progress.collectedItems, 0u);
    EXPECT_EQ(service.progress().collectedItems, 0u);
    EXPECT_TRUE(service.drainEvents().empty());
    EXPECT_FALSE(repository.load().has_value());
}

TEST(PickupTest, RepositoryFailureLeavesEarlierPickupsIntact)
{
    exploration::MemoryExplorationRepository repository;
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book), qa::item("paper", ItemCategory::Paper)}, 3),
        &repository);
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    service.drainEvents();
    repository.setFailSaves(true);

    const PickupResult failed = service.pickUp(qa::candidate("shelf", "book"));

    EXPECT_EQ(failed.status, PickupStatus::PersistenceFailed);
    EXPECT_EQ(service.inventory().size(), 1u);
    EXPECT_TRUE(service.inventory().contains("photo"));
    EXPECT_FALSE(service.inventory().contains("book"));
    EXPECT_EQ(service.progress().collectedItems, 1u);
    EXPECT_TRUE(service.drainEvents().empty());
    const std::optional<ExplorationSnapshot> saved = repository.load();
    ASSERT_TRUE(saved.has_value());
    ASSERT_EQ(saved->entries.size(), 1u);
    EXPECT_EQ(saved->entries[0].itemId, "photo");

    repository.setFailSaves(false);
    const PickupResult retried = service.pickUp(qa::candidate("shelf", "book"));

    ASSERT_TRUE(retried.succeeded());
    ASSERT_NE(service.inventory().find("book"), nullptr);
    EXPECT_EQ(service.inventory().find("book")->acquiredSequence, 1u);
    EXPECT_TRUE(service.inventory().contains("photo"));
}

TEST(PickupTest, SnapshotsCaptureAcquisitionOrderAndViewedFlags)
{
    RecordingRepository repository;
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book)}, 4), &repository);
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    EXPECT_EQ(repository.saveCalls, 1);
    ASSERT_TRUE(repository.saved().has_value());
    ASSERT_EQ(repository.saved()->entries.size(), 1u);

    ASSERT_TRUE(service.openItem("photo").succeeded());
    EXPECT_EQ(repository.saveCalls, 2);
    ASSERT_TRUE(service.pickUp(qa::candidate("shelf", "book")).succeeded());
    EXPECT_EQ(repository.saveCalls, 3);

    const std::optional<ExplorationSnapshot>& saved = repository.saved();
    ASSERT_TRUE(saved.has_value());
    EXPECT_EQ(saved->schemaVersion, 1u);
    ASSERT_EQ(saved->entries.size(), 2u);
    EXPECT_EQ(saved->entries[0].itemId, "photo");
    EXPECT_TRUE(saved->entries[0].viewed);
    EXPECT_EQ(saved->entries[1].itemId, "book");
    EXPECT_FALSE(saved->entries[1].viewed);
    EXPECT_EQ(service.pickUp(qa::candidate("shelf", "book")).status,
              PickupStatus::AlreadyCollected);
    EXPECT_EQ(repository.saveCalls, 3);
}

TEST(PickupTest, ThrowingRepositoryIsHandledAsPersistenceFailure)
{
    ThrowingSaveRepository repository;
    ExplorationService service(makeConfig({qa::item("photo")}, 4), &repository);

    const PickupResult result = service.pickUp(qa::candidate("desk", "photo"));

    EXPECT_EQ(result.status, PickupStatus::PersistenceFailed);
    EXPECT_EQ(result.message, std::string("保存进度失败，物品未拾取，请重试"));
    EXPECT_FALSE(service.inventory().contains("photo"));
    EXPECT_TRUE(service.inventory().entries().empty());
    EXPECT_EQ(service.progress().collectedItems, 0u);
    EXPECT_TRUE(service.drainEvents().empty());
}

TEST(PickupTest, BasementUnlockEventIsEmittedWhenMinimumGrowthIsReached)
{
    ExplorationService service(makeConfig({qa::item("photo")}, 4, 1));
    ASSERT_FALSE(service.progress().basementUnlocked);

    const PickupResult result = service.pickUp(qa::candidate("desk", "photo"));

    ASSERT_TRUE(result.succeeded());
    EXPECT_TRUE(result.progress.basementUnlocked);
    EXPECT_EQ(result.progress.growthStillNeeded, 0u);
    const std::vector<ExplorationEvent> events = service.drainEvents();
    ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[0].type, ExplorationEventType::ItemCollected);
    EXPECT_EQ(events[1].type, ExplorationEventType::ProgressChanged);
    EXPECT_EQ(events[2].type, ExplorationEventType::BasementUnlocked);
    EXPECT_EQ(events[2].itemId, "photo");
    EXPECT_FALSE(events[2].firstTime);
    EXPECT_TRUE(events[2].progress.basementUnlocked);
}

TEST(PickupTest, BasementUnlockEventIsEmittedOnlyOnce)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book)}, 4, 1));
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    const std::vector<ExplorationEvent> first = service.drainEvents();
    ASSERT_EQ(first.size(), 3u);
    ASSERT_EQ(first.back().type, ExplorationEventType::BasementUnlocked);

    const PickupResult second = service.pickUp(qa::candidate("shelf", "book"));

    ASSERT_TRUE(second.succeeded());
    EXPECT_TRUE(second.progress.basementUnlocked);
    const std::vector<ExplorationEvent> events = service.drainEvents();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].type, ExplorationEventType::ItemCollected);
    EXPECT_EQ(events[1].type, ExplorationEventType::ProgressChanged);
    for (const ExplorationEvent& event : events)
        EXPECT_NE(event.type, ExplorationEventType::BasementUnlocked);
}

TEST(PickupTest, RequiredItemControlsBasementUnlockEvent)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book)}, 4, 0, {"book"}));
    ASSERT_FALSE(service.progress().basementUnlocked);

    const PickupResult growthOnly = service.pickUp(qa::candidate("desk", "photo"));
    ASSERT_TRUE(growthOnly.succeeded());
    EXPECT_FALSE(growthOnly.progress.basementUnlocked);
    EXPECT_EQ(growthOnly.progress.missingRequiredItems.size(), 1u);
    std::vector<ExplorationEvent> events = service.drainEvents();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].type, ExplorationEventType::ItemCollected);
    EXPECT_EQ(events[1].type, ExplorationEventType::ProgressChanged);

    const PickupResult required = service.pickUp(qa::candidate("shelf", "book"));

    ASSERT_TRUE(required.succeeded());
    EXPECT_TRUE(required.progress.basementUnlocked);
    EXPECT_TRUE(required.progress.missingRequiredItems.empty());
    events = service.drainEvents();
    ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[2].type, ExplorationEventType::BasementUnlocked);
    EXPECT_TRUE(events[2].progress.basementUnlocked);
}

TEST(PickupTest, UnknownAndDisabledChecksPrecedeFullInventory)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book)}, 1));
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    service.drainEvents();
    ASSERT_TRUE(service.inventory().full());

    const PickupResult unknown = service.pickUp(qa::candidate("box", "ghost"));
    auto disabled = qa::candidate("box", "book");
    disabled.enabled = false;
    const PickupResult unavailable = service.pickUp(disabled);
    const PickupResult full = service.pickUp(qa::candidate("box", "book"));

    EXPECT_EQ(unknown.status, PickupStatus::UnknownItem);
    EXPECT_EQ(unavailable.status, PickupStatus::Unavailable);
    EXPECT_EQ(full.status, PickupStatus::InventoryFull);
    EXPECT_EQ(service.inventory().size(), 1u);
    EXPECT_TRUE(service.drainEvents().empty());
}
