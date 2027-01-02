#include <gtest/gtest.h>

#include <array>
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
using exploration::ItemCategory;
using exploration::ItemDefinition;
using exploration::ItemId;
using exploration::ProgressSummary;
using exploration::RestoreStatus;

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

ItemDefinition makeClue(std::string id)
{
    ItemDefinition definition = qa::item(std::move(id), ItemCategory::MemoryClue);
    definition.audioCue = "audio:" + definition.id;
    return definition;
}

class ReadOnlyRepository final : public IExplorationRepository
{
public:
    explicit ReadOnlyRepository(ExplorationSnapshot snapshot)
        : saved_(std::move(snapshot))
    {
    }

    std::optional<ExplorationSnapshot> load() override { return saved_; }

    bool save(const ExplorationSnapshot&) override { return true; }

private:
    ExplorationSnapshot saved_;
};

class ThrowingLoadRepository final : public IExplorationRepository
{
public:
    std::optional<ExplorationSnapshot> load() override
    {
        throw std::runtime_error("simulated read failure");
    }

    bool save(const ExplorationSnapshot&) override { return true; }
};
} // namespace

TEST(AccessProgressTest, TrivialRuleUnlocksBasementFromTheStart)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), makeClue("clue")}, 4));

    const ProgressSummary progress = service.progress();

    EXPECT_EQ(progress.totalItems, 2u);
    EXPECT_EQ(progress.collectedItems, 0u);
    EXPECT_EQ(progress.growthTotal, 1u);
    EXPECT_EQ(progress.clueTotal, 1u);
    EXPECT_EQ(progress.minimumGrowthForBasement, 0u);
    EXPECT_EQ(progress.growthStillNeeded, 0u);
    EXPECT_TRUE(progress.missingRequiredItems.empty());
    EXPECT_TRUE(progress.basementUnlocked);
    EXPECT_FLOAT_EQ(progress.completionPercent, 0.0f);
}

TEST(AccessProgressTest, MinimumGrowthCountsOnlyGrowthMaterials)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book), qa::item("paper", ItemCategory::Paper),
         makeClue("clue")},
        5, 3));
    const ProgressSummary start = service.progress();
    EXPECT_EQ(start.growthTotal, 3u);
    EXPECT_EQ(start.clueTotal, 1u);
    EXPECT_EQ(start.minimumGrowthForBasement, 3u);
    EXPECT_EQ(start.growthStillNeeded, 3u);
    EXPECT_FALSE(start.basementUnlocked);

    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    const ProgressSummary afterPhoto = service.progress();
    EXPECT_EQ(afterPhoto.growthCollected, 1u);
    EXPECT_EQ(afterPhoto.growthStillNeeded, 2u);
    EXPECT_FALSE(afterPhoto.basementUnlocked);

    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "clue")).succeeded());
    const ProgressSummary afterClue = service.progress();
    EXPECT_EQ(afterClue.growthCollected, 1u);
    EXPECT_EQ(afterClue.clueCollected, 1u);
    EXPECT_EQ(afterClue.growthStillNeeded, 2u);
    EXPECT_FALSE(afterClue.basementUnlocked);

    ASSERT_TRUE(service.pickUp(qa::candidate("shelf", "book")).succeeded());
    EXPECT_EQ(service.progress().growthStillNeeded, 1u);
    ASSERT_TRUE(service.pickUp(qa::candidate("box", "paper")).succeeded());
    const ProgressSummary done = service.progress();
    EXPECT_EQ(done.growthCollected, 3u);
    EXPECT_EQ(done.growthStillNeeded, 0u);
    EXPECT_TRUE(done.basementUnlocked);
}

TEST(AccessProgressTest, CollectedBeyondMinimumKeepsStillNeededAtZero)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book), qa::item("paper", ItemCategory::Paper)},
        4, 1));
    EXPECT_FALSE(service.progress().basementUnlocked);

    ASSERT_TRUE(service.pickUp(qa::candidate("a", "photo")).succeeded());
    const ProgressSummary afterOne = service.progress();
    EXPECT_EQ(afterOne.growthStillNeeded, 0u);
    EXPECT_TRUE(afterOne.basementUnlocked);

    ASSERT_TRUE(service.pickUp(qa::candidate("b", "book")).succeeded());
    const ProgressSummary afterTwo = service.progress();
    EXPECT_EQ(afterTwo.growthCollected, 2u);
    EXPECT_EQ(afterTwo.growthStillNeeded, 0u);
    EXPECT_TRUE(afterTwo.basementUnlocked);

    ASSERT_TRUE(service.pickUp(qa::candidate("c", "paper")).succeeded());
    const ProgressSummary afterThree = service.progress();
    EXPECT_EQ(afterThree.growthCollected, 3u);
    EXPECT_EQ(afterThree.growthStillNeeded, 0u);
    EXPECT_TRUE(afterThree.basementUnlocked);
}

TEST(AccessProgressTest, RequiredItemsMustAllBeCollectedAndAreReportedMissing)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book), qa::item("paper", ItemCategory::Paper),
         makeClue("clue")},
        5, 0, {"book", "clue"}));
    const std::vector<ItemId> bothRequired = {"book", "clue"};
    const std::vector<ItemId> clueOnly = {"clue"};

    const ProgressSummary start = service.progress();
    EXPECT_FALSE(start.basementUnlocked);
    EXPECT_EQ(start.growthStillNeeded, 0u);
    EXPECT_EQ(start.missingRequiredItems, bothRequired);

    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    const ProgressSummary afterPhoto = service.progress();
    EXPECT_FALSE(afterPhoto.basementUnlocked);
    EXPECT_EQ(afterPhoto.missingRequiredItems, bothRequired);

    ASSERT_TRUE(service.pickUp(qa::candidate("shelf", "book")).succeeded());
    const ProgressSummary afterBook = service.progress();
    EXPECT_FALSE(afterBook.basementUnlocked);
    EXPECT_EQ(afterBook.missingRequiredItems, clueOnly);

    ASSERT_TRUE(service.pickUp(qa::candidate("box", "clue")).succeeded());
    const ProgressSummary afterClue = service.progress();
    EXPECT_TRUE(afterClue.basementUnlocked);
    EXPECT_TRUE(afterClue.missingRequiredItems.empty());

    ASSERT_TRUE(service.pickUp(qa::candidate("box", "paper")).succeeded());
    EXPECT_TRUE(service.progress().basementUnlocked);
}

TEST(AccessProgressTest, UnlockRequiresBothMinimumGrowthAndRequiredItems)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book), qa::item("paper", ItemCategory::Paper),
         makeClue("clue")},
        5, 2, {"book"}));
    ASSERT_EQ(service.progress().missingRequiredItems, std::vector<ItemId>{"book"});
    ASSERT_FALSE(service.progress().basementUnlocked);

    ASSERT_TRUE(service.pickUp(qa::candidate("shelf", "book")).succeeded());
    const ProgressSummary afterBook = service.progress();
    EXPECT_TRUE(afterBook.missingRequiredItems.empty());
    EXPECT_EQ(afterBook.growthCollected, 1u);
    EXPECT_EQ(afterBook.growthStillNeeded, 1u);
    EXPECT_FALSE(afterBook.basementUnlocked);

    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "clue")).succeeded());
    const ProgressSummary afterClue = service.progress();
    EXPECT_EQ(afterClue.growthCollected, 1u);
    EXPECT_EQ(afterClue.growthStillNeeded, 1u);
    EXPECT_FALSE(afterClue.basementUnlocked);

    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    const ProgressSummary afterPhoto = service.progress();
    EXPECT_EQ(afterPhoto.growthCollected, 2u);
    EXPECT_EQ(afterPhoto.growthStillNeeded, 0u);
    EXPECT_TRUE(afterPhoto.basementUnlocked);
}

TEST(AccessProgressTest, CompletionPercentIsCollectedOverTotal)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book), qa::item("paper", ItemCategory::Paper),
         makeClue("clue"), qa::item("book-two", ItemCategory::Book)},
        6));
    EXPECT_FLOAT_EQ(service.progress().completionPercent, 0.0f);

    ASSERT_TRUE(service.pickUp(qa::candidate("a", "photo")).succeeded());
    ASSERT_TRUE(service.pickUp(qa::candidate("b", "book")).succeeded());
    EXPECT_FLOAT_EQ(service.progress().completionPercent, 40.0f);

    ASSERT_TRUE(service.pickUp(qa::candidate("c", "paper")).succeeded());
    ASSERT_TRUE(service.pickUp(qa::candidate("d", "clue")).succeeded());
    EXPECT_FLOAT_EQ(service.progress().completionPercent, 80.0f);

    ASSERT_TRUE(service.pickUp(qa::candidate("e", "book-two")).succeeded());
    EXPECT_FLOAT_EQ(service.progress().completionPercent, 100.0f);

    ExplorationService thirds(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book), qa::item("paper", ItemCategory::Paper)}, 4));
    ASSERT_TRUE(thirds.pickUp(qa::candidate("a", "photo")).succeeded());
    EXPECT_NEAR(thirds.progress().completionPercent, 100.0f / 3.0f, 1.0e-4f);
}

TEST(AccessProgressTest, CategoryTotalsAndCollectedFollowCategoryIndexes)
{
    ExplorationService service(makeConfig(
        {qa::item("photo-1"), qa::item("photo-2"),
         qa::item("book-1", ItemCategory::Book), qa::item("paper-1", ItemCategory::Paper),
         makeClue("clue-1"), makeClue("clue-2")},
        8));
    const std::array<std::size_t, 4> expectedTotals = {2u, 1u, 1u, 2u};
    const std::array<std::size_t, 4> expectedPartial = {1u, 0u, 1u, 1u};

    const ProgressSummary start = service.progress();
    EXPECT_EQ(start.categoryTotal, expectedTotals);
    EXPECT_EQ(start.categoryCollected, (std::array<std::size_t, 4>{0u, 0u, 0u, 0u}));

    ASSERT_TRUE(service.pickUp(qa::candidate("a", "photo-1")).succeeded());
    ASSERT_TRUE(service.pickUp(qa::candidate("b", "paper-1")).succeeded());
    ASSERT_TRUE(service.pickUp(qa::candidate("c", "clue-1")).succeeded());

    const ProgressSummary partial = service.progress();
    EXPECT_EQ(partial.categoryTotal, expectedTotals);
    EXPECT_EQ(partial.categoryCollected, expectedPartial);

    ASSERT_TRUE(service.pickUp(qa::candidate("d", "book-1")).succeeded());
    ASSERT_TRUE(service.pickUp(qa::candidate("e", "photo-2")).succeeded());
    ASSERT_TRUE(service.pickUp(qa::candidate("f", "clue-2")).succeeded());

    const ProgressSummary done = service.progress();
    EXPECT_EQ(done.categoryTotal, expectedTotals);
    EXPECT_EQ(done.categoryCollected, expectedTotals);
    EXPECT_EQ(done.collectedItems, 6u);
}

TEST(AccessProgressTest, GroupTotalsSeparateGrowthMaterialsAndClues)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book), qa::item("paper", ItemCategory::Paper),
         makeClue("clue-1"), makeClue("clue-2")},
        6));
    const ProgressSummary start = service.progress();
    EXPECT_EQ(start.growthTotal, 3u);
    EXPECT_EQ(start.clueTotal, 2u);
    EXPECT_EQ(start.growthCollected, 0u);
    EXPECT_EQ(start.clueCollected, 0u);

    ASSERT_TRUE(service.pickUp(qa::candidate("a", "clue-1")).succeeded());
    const ProgressSummary afterClue = service.progress();
    EXPECT_EQ(afterClue.growthCollected, 0u);
    EXPECT_EQ(afterClue.clueCollected, 1u);

    ASSERT_TRUE(service.pickUp(qa::candidate("b", "photo")).succeeded());
    ASSERT_TRUE(service.pickUp(qa::candidate("c", "book")).succeeded());
    const ProgressSummary afterMixed = service.progress();
    EXPECT_EQ(afterMixed.growthCollected, 2u);
    EXPECT_EQ(afterMixed.clueCollected, 1u);
    EXPECT_EQ(afterMixed.totalItems, 5u);
    EXPECT_EQ(afterMixed.collectedItems, 3u);
}

TEST(AccessProgressTest, SnapshotRecordsVersionOrderAndViewedFlags)
{
    ExplorationService service(makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book), makeClue("clue")}, 4));
    const ExplorationSnapshot empty = service.snapshot();
    EXPECT_EQ(empty.schemaVersion, 1u);
    EXPECT_TRUE(empty.entries.empty());

    ASSERT_TRUE(service.pickUp(qa::candidate("a", "photo")).succeeded());
    ASSERT_TRUE(service.pickUp(qa::candidate("b", "book")).succeeded());
    ASSERT_TRUE(service.pickUp(qa::candidate("c", "clue")).succeeded());
    ASSERT_TRUE(service.openItem("book").succeeded());

    const ExplorationSnapshot snapshot = service.snapshot();
    EXPECT_EQ(snapshot.schemaVersion, 1u);
    ASSERT_EQ(snapshot.entries.size(), 3u);
    EXPECT_EQ(snapshot.entries[0].itemId, "photo");
    EXPECT_FALSE(snapshot.entries[0].viewed);
    EXPECT_EQ(snapshot.entries[1].itemId, "book");
    EXPECT_TRUE(snapshot.entries[1].viewed);
    EXPECT_EQ(snapshot.entries[2].itemId, "clue");
    EXPECT_FALSE(snapshot.entries[2].viewed);
}

TEST(AccessProgressTest, ValidRestoreRestoresInventoryProgressAndViewedState)
{
    ExplorationConfig config = makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book), qa::item("paper", ItemCategory::Paper)},
        3, 1);
    exploration::MemoryExplorationRepository writerRepository;
    ExplorationService writer(config, &writerRepository);
    ASSERT_TRUE(writer.pickUp(qa::candidate("desk", "photo")).succeeded());
    ASSERT_TRUE(writer.pickUp(qa::candidate("shelf", "book")).succeeded());
    ASSERT_TRUE(writer.openItem("book").succeeded());
    const std::optional<ExplorationSnapshot> saved = writerRepository.load();
    ASSERT_TRUE(saved.has_value());

    ReadOnlyRepository repository(*saved);
    ExplorationService reader(config, &repository);
    ASSERT_TRUE(reader.pickUp(qa::candidate("box", "paper")).succeeded());
    ASSERT_EQ(reader.inventory().size(), 1u);
    ASSERT_TRUE(reader.inventory().contains("paper"));
    ASSERT_FALSE(reader.drainEvents().empty());

    const RestoreStatus status = reader.restoreFromRepository();

    ASSERT_EQ(status, RestoreStatus::Restored);
    EXPECT_EQ(reader.inventory().size(), 2u);
    EXPECT_FALSE(reader.inventory().contains("paper"));
    const exploration::InventoryEntry* photo = reader.inventory().find("photo");
    const exploration::InventoryEntry* book = reader.inventory().find("book");
    ASSERT_NE(photo, nullptr);
    ASSERT_NE(book, nullptr);
    EXPECT_EQ(photo->acquiredSequence, 0u);
    EXPECT_EQ(book->acquiredSequence, 1u);
    EXPECT_FALSE(photo->viewed);
    EXPECT_TRUE(book->viewed);
    const ProgressSummary progress = reader.progress();
    EXPECT_EQ(progress.collectedItems, 2u);
    EXPECT_EQ(progress.growthCollected, 2u);
    EXPECT_EQ(progress.growthStillNeeded, 0u);
    EXPECT_TRUE(progress.basementUnlocked);
    EXPECT_NEAR(progress.completionPercent, 200.0f / 3.0f, 1.0e-4f);
    EXPECT_TRUE(reader.drainEvents().empty());

    const exploration::ViewResult view = reader.openItem("book");
    ASSERT_TRUE(view.succeeded());
    ASSERT_TRUE(view.view.has_value());
    EXPECT_FALSE(view.view->firstView);
}

TEST(AccessProgressTest, RestoreWithoutRepositoryOrSavedStateReportsNoSavedState)
{
    ExplorationConfig config = makeConfig({qa::item("photo")}, 4);
    ExplorationService memoryOnly(config);
    ASSERT_TRUE(memoryOnly.pickUp(qa::candidate("desk", "photo")).succeeded());

    EXPECT_EQ(memoryOnly.restoreFromRepository(), RestoreStatus::NoSavedState);
    EXPECT_TRUE(memoryOnly.inventory().contains("photo"));
    EXPECT_EQ(memoryOnly.drainEvents().size(), 2u);

    exploration::MemoryExplorationRepository repository;
    ExplorationService repoBacked(config, &repository);
    ASSERT_TRUE(repoBacked.pickUp(qa::candidate("desk", "photo")).succeeded());
    repository.clear();

    EXPECT_EQ(repoBacked.restoreFromRepository(), RestoreStatus::NoSavedState);
    EXPECT_TRUE(repoBacked.inventory().contains("photo"));
    EXPECT_FALSE(repoBacked.drainEvents().empty());
}

TEST(AccessProgressTest, RestoreRejectsUnsupportedSchemaVersionWithoutMutation)
{
    ExplorationConfig config = makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book)}, 4);
    exploration::MemoryExplorationRepository repository;
    ExplorationService service(config, &repository);
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    ExplorationSnapshot bad = service.snapshot();
    bad.schemaVersion = 2;
    ASSERT_TRUE(repository.save(bad));

    const RestoreStatus status = service.restoreFromRepository();

    EXPECT_EQ(status, RestoreStatus::InvalidSnapshot);
    EXPECT_TRUE(service.inventory().contains("photo"));
    EXPECT_FALSE(service.inventory().contains("book"));
    EXPECT_EQ(service.inventory().size(), 1u);
    EXPECT_EQ(service.drainEvents().size(), 2u);
}

TEST(AccessProgressTest, RestoreRejectsUnknownAndDuplicateItemsWithoutMutation)
{
    ExplorationConfig config = makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book), qa::item("paper", ItemCategory::Paper)}, 4);
    exploration::MemoryExplorationRepository repository;
    ExplorationService service(config, &repository);
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    ExplorationSnapshot unknown;
    unknown.schemaVersion = 1;
    unknown.entries = {{"ghost", false}};
    ASSERT_TRUE(repository.save(unknown));

    EXPECT_EQ(service.restoreFromRepository(), RestoreStatus::InvalidSnapshot);
    EXPECT_EQ(service.inventory().size(), 1u);
    EXPECT_TRUE(service.inventory().contains("photo"));

    ExplorationSnapshot duplicate;
    duplicate.schemaVersion = 1;
    duplicate.entries = {{"book", false}, {"book", true}};
    ASSERT_TRUE(repository.save(duplicate));

    EXPECT_EQ(service.restoreFromRepository(), RestoreStatus::InvalidSnapshot);
    EXPECT_EQ(service.inventory().size(), 1u);
    EXPECT_TRUE(service.inventory().contains("photo"));
    EXPECT_FALSE(service.inventory().contains("book"));
    const std::vector<ExplorationEvent> events = service.drainEvents();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].type, ExplorationEventType::ItemCollected);
}

TEST(AccessProgressTest, RestoreEnforcesCapacityAndAcceptsExactlyFullSnapshot)
{
    ExplorationConfig config = makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book), qa::item("paper", ItemCategory::Paper)}, 2);
    exploration::MemoryExplorationRepository repository;
    ExplorationService service(config, &repository);
    ExplorationSnapshot tooLarge;
    tooLarge.schemaVersion = 1;
    tooLarge.entries = {{"photo", false}, {"book", false}, {"paper", false}};
    ASSERT_TRUE(repository.save(tooLarge));

    EXPECT_EQ(service.restoreFromRepository(), RestoreStatus::InvalidSnapshot);
    EXPECT_EQ(service.inventory().size(), 0u);

    ExplorationSnapshot exact;
    exact.schemaVersion = 1;
    exact.entries = {{"photo", false}, {"book", true}};
    ASSERT_TRUE(repository.save(exact));

    EXPECT_EQ(service.restoreFromRepository(), RestoreStatus::Restored);
    ASSERT_EQ(service.inventory().size(), 2u);
    EXPECT_TRUE(service.inventory().full());
    EXPECT_TRUE(service.inventory().contains("photo"));
    EXPECT_TRUE(service.inventory().contains("book"));
    EXPECT_FALSE(service.inventory().contains("paper"));
    EXPECT_FALSE(service.inventory().find("photo")->viewed);
    EXPECT_TRUE(service.inventory().find("book")->viewed);
    EXPECT_EQ(service.inventory().find("book")->acquiredSequence, 1u);
}

TEST(AccessProgressTest, RestoreReportsStorageErrorWhenLoadThrows)
{
    ExplorationConfig config = makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book)}, 4, 1);
    ThrowingLoadRepository repository;
    ExplorationService service(config, &repository);
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());

    const RestoreStatus status = service.restoreFromRepository();

    EXPECT_EQ(status, RestoreStatus::StorageError);
    EXPECT_TRUE(service.inventory().contains("photo"));
    EXPECT_EQ(service.inventory().size(), 1u);
    EXPECT_TRUE(service.progress().basementUnlocked);
    const std::vector<ExplorationEvent> events = service.drainEvents();
    ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events.back().type, ExplorationEventType::BasementUnlocked);
}

TEST(AccessProgressTest, ResetClearsInventoryProgressAndEventsButKeepsCapacity)
{
    ExplorationConfig config = makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book)}, 3, 2);
    ExplorationService service(config);
    ASSERT_FALSE(service.progress().basementUnlocked);
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    ASSERT_TRUE(service.pickUp(qa::candidate("shelf", "book")).succeeded());
    ASSERT_TRUE(service.openItem("photo").succeeded());
    ASSERT_TRUE(service.progress().basementUnlocked);
    ASSERT_FALSE(service.drainEvents().empty());

    service.reset();

    EXPECT_EQ(service.inventory().size(), 0u);
    EXPECT_EQ(service.inventory().capacity(), 3u);
    EXPECT_FALSE(service.inventory().full());
    EXPECT_TRUE(service.inventory().entries().empty());
    EXPECT_TRUE(service.drainEvents().empty());
    const ProgressSummary progress = service.progress();
    EXPECT_EQ(progress.collectedItems, 0u);
    EXPECT_EQ(progress.growthCollected, 0u);
    EXPECT_EQ(progress.growthStillNeeded, 2u);
    EXPECT_FALSE(progress.basementUnlocked);
    EXPECT_FLOAT_EQ(progress.completionPercent, 0.0f);

    const auto again = service.pickUp(qa::candidate("desk", "photo"));
    ASSERT_TRUE(again.succeeded());
    ASSERT_NE(service.inventory().find("photo"), nullptr);
    EXPECT_EQ(service.inventory().find("photo")->acquiredSequence, 0u);
}

TEST(AccessProgressTest, ResetLeavesRepositoryStateRestorable)
{
    ExplorationConfig config = makeConfig(
        {qa::item("photo"), qa::item("book", ItemCategory::Book)}, 4, 1);
    exploration::MemoryExplorationRepository repository;
    ExplorationService service(config, &repository);
    ASSERT_TRUE(service.pickUp(qa::candidate("desk", "photo")).succeeded());
    ASSERT_TRUE(service.progress().basementUnlocked);

    service.reset();

    EXPECT_EQ(service.inventory().size(), 0u);
    EXPECT_FALSE(service.progress().basementUnlocked);
    const RestoreStatus status = service.restoreFromRepository();
    ASSERT_EQ(status, RestoreStatus::Restored);
    EXPECT_TRUE(service.inventory().contains("photo"));
    EXPECT_FALSE(service.inventory().contains("book"));
    ASSERT_NE(service.inventory().find("photo"), nullptr);
    EXPECT_EQ(service.inventory().find("photo")->acquiredSequence, 0u);
    EXPECT_TRUE(service.progress().basementUnlocked);
    EXPECT_TRUE(service.drainEvents().empty());
}

TEST(AccessProgressTest, BLOCKED_DoorOpeningIsEngineOnlyAndNotExercised)
{
    GTEST_SKIP() << "BLOCKED: door opening is implemented in the engine-only gameEngine/loader path "
                    "(setDoorOpen/change_door); no pure door API is exposed and the real gameEngine door path is not exercised here.";
}

TEST(AccessProgressTest, BLOCKED_DoorClosingIsEngineOnlyAndNotExercised)
{
    GTEST_SKIP() << "BLOCKED: door closing is implemented in the engine-only gameEngine/loader path; "
                    "the real gameEngine door path is not exercised by these progress tests.";
}

TEST(AccessProgressTest, BLOCKED_RestrictedDoorToggleIsEngineOnlyAndNotExercised)
{
    GTEST_SKIP() << "BLOCKED: restricted door toggling depends on engine interaction state and the loader; "
                    "no pure door API is exposed and the real gameEngine door path is not exercised here.";
}
