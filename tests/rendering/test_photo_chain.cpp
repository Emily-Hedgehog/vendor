#include <gtest/gtest.h>

#include "qa_support.h"

#include <basement/anomaly_system.h>
#include <exploration/exploration_system.h>

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "../../gameplay/ai/scene.h"

// Event-level photo chain only: motif classification, exploration growth progress
// and the basement "photo_changed" puzzle. This file deliberately does not claim
// that a picture was rendered or captured by the engine camera.
namespace {

using exploration::Chapter;
using exploration::ExplorationConfig;
using exploration::ItemCategory;
using exploration::ItemDefinition;
using exploration::ItemGroup;

ItemDefinition growthItem(std::string id, ItemCategory category,
                          Chapter chapter = Chapter::Memories)
{
    return qa::item(std::move(id), category, chapter);
}

ItemDefinition clueItem(std::string id)
{
    ItemDefinition item = qa::item(std::move(id), ItemCategory::MemoryClue, Chapter::Sealed);
    item.audioCue = "audio:" + item.id;
    return item;
}

ExplorationConfig makeConfig(std::size_t capacity, std::size_t minimumGrowth,
                             std::vector<std::string> required,
                             std::vector<ItemDefinition> items)
{
    ExplorationConfig config;
    config.inventoryCapacity = capacity;
    config.basementRule.minimumGrowthCollected = minimumGrowth;
    config.basementRule.requiredItemIds = std::move(required);
    config.items = std::move(items);
    return config;
}

std::size_t categoryIndex(ItemCategory category)
{
    return static_cast<std::size_t>(category);
}

ExplorationConfig loadRealCatalog()
{
    return exploration::load_config_file(
        qa::source("exploration/config/collectibles.json").u8string());
}

basement::BasementConfig loadRealAnomalies()
{
    return basement::load_basement_config_file(
        qa::source("basement/config/anomalies.json").u8string());
}

void resolveBreaker(basement::BasementAnomalySystem& system)
{
    const auto found = system.perform(
        {"breaker", basement::PuzzleActionType::CollectPart, "fuse_01", 0.0});
    ASSERT_TRUE(found.progressed());
    const auto installed = system.perform(
        {"breaker", basement::PuzzleActionType::InstallPart, "fuse_01", 0.0});
    ASSERT_TRUE(installed.resolved());
}

void resolvePhotoChanged(basement::BasementAnomalySystem& system)
{
    const auto result = system.perform(
        {"photo_changed", basement::PuzzleActionType::TakePhoto, "wall_photo_changed", 0.0});
    ASSERT_TRUE(result.resolved());
}

} // namespace

TEST(PhotoChain, ClassifyPhotoObjectIdAndCaseSensitiveSubstring)
{
    EXPECT_EQ(spirit::classify("PROP_Corridor_Photo_3_147"), spirit::Motif::Photo);
    EXPECT_EQ(spirit::classify("Photo"), spirit::Motif::Photo);
    EXPECT_EQ(spirit::classify("OldPhoto_001"), spirit::Motif::Photo);
    EXPECT_EQ(spirit::classify("Photograph"), spirit::Motif::Photo);
    for (const char* other : {"Books", "Papers", "_Door_", "Toolbox", "Pipes"}) {
        EXPECT_EQ(spirit::classify(std::string("Photo") + other), spirit::Motif::Photo);
        EXPECT_EQ(spirit::classify(std::string(other) + "_Photo"), spirit::Motif::Photo);
    }
    EXPECT_EQ(spirit::classify("Books_Papers_Photo"), spirit::Motif::Photo);

    EXPECT_EQ(spirit::classify("photo_childhood"), spirit::Motif::Quiet);
    EXPECT_EQ(spirit::classify("PROP_Corridor_photo_3_147"), spirit::Motif::Quiet);
    EXPECT_EQ(spirit::classify("PHOTO"), spirit::Motif::Quiet);
    EXPECT_EQ(spirit::classify(""), spirit::Motif::Quiet);

    EXPECT_EQ(spirit::classify("PROP_Living_Books_1"), spirit::Motif::Books);
    EXPECT_EQ(spirit::classify("PROP_Papers_2"), spirit::Motif::Papers);
    EXPECT_EQ(spirit::classify("ARCH_Door_Living_33"), spirit::Motif::Door);
    EXPECT_EQ(spirit::classify("PROP_Toolbox_4"), spirit::Motif::Toolbox);
    EXPECT_EQ(spirit::classify("Pipes_01"), spirit::Motif::Pipes);
    EXPECT_EQ(spirit::classify("Door_Without_Leading_Underscore"), spirit::Motif::Quiet);
    EXPECT_EQ(spirit::classify("PROP_Table_01"), spirit::Motif::Quiet);

    const spirit::Scene scene;
    EXPECT_EQ(scene.focus, spirit::Motif::Quiet);
    EXPECT_FALSE(scene.flashlight);
    spirit::Scene photo;
    photo.focus = spirit::Motif::Photo;
    photo.flashlight = true;
    EXPECT_EQ(photo.focus, spirit::Motif::Photo);
    EXPECT_TRUE(photo.flashlight);
}

TEST(PhotoChain, PhotoCategoryBelongsToGrowthMaterials)
{
    EXPECT_EQ(exploration::group_of(ItemCategory::Photo), ItemGroup::GrowthMaterial);
    EXPECT_EQ(exploration::group_of(ItemCategory::Book), ItemGroup::GrowthMaterial);
    EXPECT_EQ(exploration::group_of(ItemCategory::Paper), ItemGroup::GrowthMaterial);
    EXPECT_EQ(exploration::group_of(ItemCategory::MemoryClue), ItemGroup::MemoryClue);

    EXPECT_STREQ(exploration::to_string(ItemCategory::Photo), "photo");
    EXPECT_STREQ(exploration::to_string(ItemCategory::Book), "book");
    EXPECT_STREQ(exploration::to_string(ItemCategory::Paper), "paper");
    EXPECT_STREQ(exploration::to_string(ItemCategory::MemoryClue), "memory_clue");
    EXPECT_STREQ(exploration::to_string(ItemGroup::GrowthMaterial), "growth_material");
    EXPECT_STREQ(exploration::to_string(ItemGroup::MemoryClue), "memory_clue");
    EXPECT_STREQ(exploration::to_string(Chapter::Memories), "memories");
    EXPECT_STREQ(exploration::to_string(Chapter::Sealed), "sealed");
}

TEST(PhotoChain, PickingUpPhotoUpdatesPhotoGrowthCountersAndEvents)
{
    ExplorationConfig config = makeConfig(8, 2, {"photo_a"},
        {growthItem("photo_a", ItemCategory::Photo),
         growthItem("photo_b", ItemCategory::Photo),
         growthItem("book_a", ItemCategory::Book),
         growthItem("paper_a", ItemCategory::Paper),
         clueItem("clue_a")});
    exploration::ExplorationService service(config);

    const exploration::ProgressSummary before = service.progress();
    EXPECT_EQ(before.totalItems, 5u);
    EXPECT_EQ(before.collectedItems, 0u);
    EXPECT_EQ(before.growthTotal, 4u);
    EXPECT_EQ(before.growthCollected, 0u);
    EXPECT_EQ(before.clueTotal, 1u);
    EXPECT_EQ(before.categoryTotal[categoryIndex(ItemCategory::Photo)], 2u);
    EXPECT_EQ(before.categoryCollected[categoryIndex(ItemCategory::Photo)], 0u);
    EXPECT_EQ(before.minimumGrowthForBasement, 2u);
    EXPECT_EQ(before.growthStillNeeded, 2u);
    EXPECT_EQ(before.missingRequiredItems.size(), 1u);
    EXPECT_FALSE(before.basementUnlocked);

    const exploration::PickupResult picked =
        service.pickUp(qa::candidate("photo_instance_a", "photo_a"));
    ASSERT_TRUE(picked.succeeded());
    EXPECT_EQ(picked.status, exploration::PickupStatus::Success);
    EXPECT_EQ(picked.progress.collectedItems, 1u);
    EXPECT_EQ(picked.progress.growthCollected, 1u);
    EXPECT_EQ(picked.progress.clueCollected, 0u);
    EXPECT_EQ(picked.progress.categoryCollected[categoryIndex(ItemCategory::Photo)], 1u);
    EXPECT_EQ(picked.progress.categoryCollected[categoryIndex(ItemCategory::Book)], 0u);
    EXPECT_FLOAT_EQ(picked.progress.completionPercent, 20.0f);
    EXPECT_EQ(picked.progress.growthStillNeeded, 1u);
    EXPECT_TRUE(picked.progress.missingRequiredItems.empty());
    EXPECT_FALSE(picked.progress.basementUnlocked);

    ASSERT_EQ(service.inventory().size(), 1u);
    const exploration::InventoryEntry* entry = service.inventory().find("photo_a");
    ASSERT_NE(entry, nullptr);
    EXPECT_EQ(entry->category, ItemCategory::Photo);
    EXPECT_EQ(entry->group, ItemGroup::GrowthMaterial);
    EXPECT_EQ(entry->acquiredSequence, 0u);
    EXPECT_FALSE(entry->viewed);

    const auto events = service.drainEvents();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].type, exploration::ExplorationEventType::ItemCollected);
    EXPECT_EQ(events[0].itemId, "photo_a");
    EXPECT_TRUE(events[0].firstTime);
    EXPECT_EQ(events[1].type, exploration::ExplorationEventType::ProgressChanged);
    EXPECT_FALSE(events[1].firstTime);
}

TEST(PhotoChain, GrowthCountersExcludeMemoryClues)
{
    ExplorationConfig config = makeConfig(8, 0, {},
        {growthItem("photo_a", ItemCategory::Photo),
         growthItem("book_a", ItemCategory::Book),
         growthItem("paper_a", ItemCategory::Paper),
         clueItem("clue_a")});
    exploration::ExplorationService service(config);

    ASSERT_TRUE(service.pickUp(qa::candidate("c", "clue_a")).succeeded());
    exploration::ProgressSummary progress = service.progress();
    EXPECT_EQ(progress.growthCollected, 0u);
    EXPECT_EQ(progress.clueCollected, 1u);
    EXPECT_EQ(progress.categoryCollected[categoryIndex(ItemCategory::MemoryClue)], 1u);
    EXPECT_EQ(progress.growthStillNeeded, 0u);
    EXPECT_EQ(service.inventory().find("clue_a")->group, ItemGroup::MemoryClue);

    ASSERT_TRUE(service.pickUp(qa::candidate("b", "book_a")).succeeded());
    ASSERT_TRUE(service.pickUp(qa::candidate("p", "paper_a")).succeeded());
    ASSERT_TRUE(service.pickUp(qa::candidate("ph", "photo_a")).succeeded());
    progress = service.progress();
    EXPECT_EQ(progress.growthCollected, 3u);
    EXPECT_EQ(progress.clueCollected, 1u);
    EXPECT_EQ(progress.categoryCollected[categoryIndex(ItemCategory::Photo)], 1u);
    EXPECT_EQ(progress.categoryCollected[categoryIndex(ItemCategory::Book)], 1u);
    EXPECT_EQ(progress.categoryCollected[categoryIndex(ItemCategory::Paper)], 1u);
    EXPECT_EQ(service.inventory().entries_of(ItemGroup::GrowthMaterial).size(), 3u);
    EXPECT_EQ(service.inventory().entries_of(ItemGroup::MemoryClue).size(), 1u);
    EXPECT_EQ(service.inventory().entries_of(ItemCategory::Photo).size(), 1u);
}

TEST(PhotoChain, PhotoPickupRejectsDuplicateDisabledUnknownAndFullInventory)
{
    ExplorationConfig config = makeConfig(1, 0, {},
        {growthItem("photo_a", ItemCategory::Photo),
         growthItem("photo_b", ItemCategory::Photo)});
    exploration::ExplorationService service(config);

    exploration::InteractionCandidate unknown = qa::candidate("i", "missing");
    EXPECT_EQ(service.pickUp(unknown).status, exploration::PickupStatus::UnknownItem);
    EXPECT_EQ(service.progress().collectedItems, 0u);

    exploration::InteractionCandidate disabled = qa::candidate("i", "photo_a");
    disabled.enabled = false;
    const exploration::PickupResult unavailable = service.pickUp(disabled);
    EXPECT_EQ(unavailable.status, exploration::PickupStatus::Unavailable);
    EXPECT_FALSE(unavailable.succeeded());
    const exploration::InteractionHint disabledHint = service.queryHint(disabled);
    EXPECT_EQ(disabledHint.code, exploration::InteractionHintCode::Unavailable);
    EXPECT_FALSE(disabledHint.interactable);

    const exploration::InteractionHint availableHint =
        service.queryHint(qa::candidate("i", "photo_a"));
    EXPECT_EQ(availableHint.code, exploration::InteractionHintCode::PickupAvailable);
    EXPECT_TRUE(availableHint.interactable);
    EXPECT_EQ(availableHint.text, "pick:photo_a");

    ASSERT_TRUE(service.pickUp(qa::candidate("i", "photo_a")).succeeded());
    EXPECT_EQ(service.pickUp(qa::candidate("i", "photo_a")).status,
              exploration::PickupStatus::AlreadyCollected);
    const exploration::InteractionHint collectedHint =
        service.queryHint(qa::candidate("other_instance", "photo_a"));
    EXPECT_EQ(collectedHint.code, exploration::InteractionHintCode::AlreadyCollected);
    EXPECT_FALSE(collectedHint.interactable);

    const exploration::PickupResult full = service.pickUp(qa::candidate("i", "photo_b"));
    EXPECT_EQ(full.status, exploration::PickupStatus::InventoryFull);
    EXPECT_EQ(service.progress().collectedItems, 1u);
    const exploration::InteractionHint fullHint = service.queryHint(qa::candidate("i", "photo_b"));
    EXPECT_EQ(fullHint.code, exploration::InteractionHintCode::InventoryFull);

    const auto events = service.drainEvents();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].type, exploration::ExplorationEventType::ItemCollected);
    EXPECT_EQ(events[1].type, exploration::ExplorationEventType::ProgressChanged);
}

TEST(PhotoChain, PhotoPickupRollsBackWhenPersistenceFails)
{
    ExplorationConfig config = makeConfig(4, 0, {},
        {growthItem("photo_a", ItemCategory::Photo)});
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationService service(config, &repository);

    repository.setFailSaves(true);
    const exploration::PickupResult failed =
        service.pickUp(qa::candidate("photo_instance", "photo_a"));
    EXPECT_EQ(failed.status, exploration::PickupStatus::PersistenceFailed);
    EXPECT_FALSE(failed.succeeded());
    EXPECT_EQ(failed.message, "保存进度失败，物品未拾取，请重试");
    EXPECT_EQ(service.inventory().size(), 0u);
    EXPECT_EQ(failed.progress.collectedItems, 0u);
    EXPECT_EQ(service.progress().growthCollected, 0u);
    EXPECT_TRUE(service.drainEvents().empty());
    EXPECT_FALSE(repository.load().has_value());

    repository.setFailSaves(false);
    const exploration::PickupResult retried =
        service.pickUp(qa::candidate("photo_instance", "photo_a"));
    ASSERT_TRUE(retried.succeeded());
    EXPECT_EQ(retried.status, exploration::PickupStatus::Success);
    EXPECT_EQ(service.inventory().size(), 1u);
    const auto saved = repository.load();
    ASSERT_TRUE(saved.has_value());
    ASSERT_EQ(saved->entries.size(), 1u);
    EXPECT_EQ(saved->entries[0].itemId, "photo_a");
    EXPECT_FALSE(saved->entries[0].viewed);
    EXPECT_EQ(service.drainEvents().size(), 2u);
}

TEST(PhotoChain, GrowthThresholdUnlocksBasementWithPhotosAndEmitsOnce)
{
    ExplorationConfig config = makeConfig(8, 2, {},
        {growthItem("photo_a", ItemCategory::Photo),
         growthItem("photo_b", ItemCategory::Photo),
         growthItem("photo_c", ItemCategory::Photo)});
    exploration::ExplorationService service(config);

    const exploration::PickupResult first =
        service.pickUp(qa::candidate("a", "photo_a"));
    ASSERT_TRUE(first.succeeded());
    EXPECT_EQ(first.progress.growthCollected, 1u);
    EXPECT_EQ(first.progress.growthStillNeeded, 1u);
    EXPECT_FALSE(first.progress.basementUnlocked);
    auto events = service.drainEvents();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events.back().type, exploration::ExplorationEventType::ProgressChanged);

    const exploration::PickupResult second =
        service.pickUp(qa::candidate("b", "photo_b"));
    ASSERT_TRUE(second.succeeded());
    EXPECT_EQ(second.progress.growthCollected, 2u);
    EXPECT_EQ(second.progress.growthStillNeeded, 0u);
    EXPECT_TRUE(second.progress.basementUnlocked);
    events = service.drainEvents();
    ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[0].type, exploration::ExplorationEventType::ItemCollected);
    EXPECT_EQ(events[1].type, exploration::ExplorationEventType::ProgressChanged);
    EXPECT_EQ(events[2].type, exploration::ExplorationEventType::BasementUnlocked);
    EXPECT_TRUE(events[2].progress.basementUnlocked);

    const exploration::PickupResult third =
        service.pickUp(qa::candidate("c", "photo_c"));
    ASSERT_TRUE(third.succeeded());
    EXPECT_EQ(third.progress.growthCollected, 3u);
    EXPECT_TRUE(third.progress.basementUnlocked);
    events = service.drainEvents();
    ASSERT_EQ(events.size(), 2u);
    for (const auto& event : events)
        EXPECT_NE(event.type, exploration::ExplorationEventType::BasementUnlocked);
}

TEST(PhotoChain, RequiredPhotoStillBlocksUnlockAfterGrowthThreshold)
{
    ExplorationConfig config = makeConfig(8, 1, {"photo_keep"},
        {growthItem("photo_keep", ItemCategory::Photo),
         growthItem("photo_other", ItemCategory::Photo)});
    exploration::ExplorationService service(config);

    const exploration::PickupResult other =
        service.pickUp(qa::candidate("other", "photo_other"));
    ASSERT_TRUE(other.succeeded());
    EXPECT_EQ(other.progress.growthCollected, 1u);
    EXPECT_EQ(other.progress.growthStillNeeded, 0u);
    ASSERT_EQ(other.progress.missingRequiredItems.size(), 1u);
    EXPECT_EQ(other.progress.missingRequiredItems[0], "photo_keep");
    EXPECT_FALSE(other.progress.basementUnlocked);

    const exploration::PickupResult required =
        service.pickUp(qa::candidate("keep", "photo_keep"));
    ASSERT_TRUE(required.succeeded());
    EXPECT_TRUE(required.progress.missingRequiredItems.empty());
    EXPECT_EQ(required.progress.growthStillNeeded, 0u);
    EXPECT_TRUE(required.progress.basementUnlocked);
    const auto events = service.drainEvents();
    const auto unlocked = std::find_if(events.begin(), events.end(), [](const auto& event) {
        return event.type == exploration::ExplorationEventType::BasementUnlocked;
    });
    EXPECT_NE(unlocked, events.end());
    EXPECT_TRUE(unlocked->progress.basementUnlocked);
}

TEST(PhotoChain, RealCatalogGrowthItemsUnlockBasementWithFourPhotos)
{
    ExplorationConfig config = loadRealCatalog();
    exploration::ExplorationService service(config);
    const exploration::ProgressSummary before = service.progress();
    EXPECT_EQ(before.totalItems, 23u);
    EXPECT_EQ(before.growthTotal, 12u);
    EXPECT_EQ(before.categoryTotal[categoryIndex(ItemCategory::Photo)], 4u);
    EXPECT_EQ(before.clueTotal, 11u);
    EXPECT_EQ(before.minimumGrowthForBasement, 10u);
    ASSERT_EQ(before.missingRequiredItems.size(), 3u);

    for (const ItemDefinition& item : config.items) {
        if (exploration::group_of(item.category) != ItemGroup::GrowthMaterial)
            continue;
        const exploration::PickupResult result =
            service.pickUp(qa::candidate("candidate_" + item.id, item.id));
        ASSERT_TRUE(result.succeeded()) << item.id;
    }

    const exploration::ProgressSummary after = service.progress();
    EXPECT_EQ(after.growthCollected, 12u);
    EXPECT_EQ(after.categoryCollected[categoryIndex(ItemCategory::Photo)], 4u);
    EXPECT_EQ(after.categoryCollected[categoryIndex(ItemCategory::Book)], 4u);
    EXPECT_EQ(after.categoryCollected[categoryIndex(ItemCategory::Paper)], 4u);
    EXPECT_EQ(after.collectedItems, 12u);
    EXPECT_EQ(after.clueCollected, 0u);
    EXPECT_TRUE(after.missingRequiredItems.empty());
    EXPECT_EQ(after.growthStillNeeded, 0u);
    EXPECT_TRUE(after.basementUnlocked);
    EXPECT_NEAR(after.completionPercent, 12.0f * 100.0f / 23.0f, 1e-3f);
}

TEST(PhotoChain, PhotoViewReportsCategoryGroupAndFirstViewFlag)
{
    ExplorationConfig config = makeConfig(4, 0, {},
        {growthItem("photo_a", ItemCategory::Photo)});
    exploration::ExplorationService service(config);

    EXPECT_EQ(service.openItem("missing").status, exploration::ViewStatus::UnknownItem);
    const exploration::ViewResult early = service.openItem("photo_a");
    EXPECT_EQ(early.status, exploration::ViewStatus::NotCollected);
    EXPECT_FALSE(early.view.has_value());

    ASSERT_TRUE(service.pickUp(qa::candidate("i", "photo_a")).succeeded());
    service.drainEvents();

    const exploration::ViewResult first = service.openItem("photo_a");
    ASSERT_TRUE(first.succeeded());
    ASSERT_TRUE(first.view.has_value());
    EXPECT_EQ(first.view->itemId, "photo_a");
    EXPECT_EQ(first.view->name, "QA photo_a");
    EXPECT_EQ(first.view->category, ItemCategory::Photo);
    EXPECT_EQ(first.view->group, ItemGroup::GrowthMaterial);
    EXPECT_EQ(first.view->chapter, Chapter::Memories);
    EXPECT_EQ(first.view->text, "text:photo_a");
    EXPECT_TRUE(first.view->firstView);
    EXPECT_TRUE(service.inventory().find("photo_a")->viewed);

    const exploration::ViewResult second = service.openItem("photo_a");
    ASSERT_TRUE(second.succeeded());
    EXPECT_FALSE(second.view->firstView);
    EXPECT_EQ(service.inventory().size(), 1u);

    const auto events = service.drainEvents();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].type, exploration::ExplorationEventType::ItemViewed);
    EXPECT_TRUE(events[0].firstTime);
    EXPECT_EQ(events[1].type, exploration::ExplorationEventType::ItemViewed);
    EXPECT_FALSE(events[1].firstTime);
}

TEST(PhotoChain, SnapshotRoundTripRestoresPhotoOrderAndViewedState)
{
    ExplorationConfig config = makeConfig(8, 0, {},
        {growthItem("photo_a", ItemCategory::Photo),
         growthItem("book_a", ItemCategory::Book),
         growthItem("photo_b", ItemCategory::Photo)});
    exploration::MemoryExplorationRepository repository;
    exploration::ExplorationService original(config, &repository);
    ASSERT_TRUE(original.pickUp(qa::candidate("b", "photo_b")).succeeded());
    ASSERT_TRUE(original.pickUp(qa::candidate("k", "book_a")).succeeded());
    ASSERT_TRUE(original.pickUp(qa::candidate("a", "photo_a")).succeeded());
    ASSERT_TRUE(original.openItem("photo_b").succeeded());
    original.drainEvents();

    const exploration::ExplorationSnapshot snapshot = original.snapshot();
    EXPECT_EQ(snapshot.schemaVersion, 1u);
    ASSERT_EQ(snapshot.entries.size(), 3u);
    EXPECT_EQ(snapshot.entries[0].itemId, "photo_b");
    EXPECT_EQ(snapshot.entries[1].itemId, "book_a");
    EXPECT_EQ(snapshot.entries[2].itemId, "photo_a");
    EXPECT_TRUE(snapshot.entries[0].viewed);
    EXPECT_FALSE(snapshot.entries[1].viewed);
    EXPECT_FALSE(snapshot.entries[2].viewed);

    exploration::ExplorationService restored(config, &repository);
    EXPECT_EQ(restored.restoreFromRepository(), exploration::RestoreStatus::Restored);
    const auto entries = restored.inventory().entries();
    ASSERT_EQ(entries.size(), 3u);
    EXPECT_EQ(entries[0].itemId, "photo_b");
    EXPECT_TRUE(entries[0].viewed);
    EXPECT_EQ(entries[0].category, ItemCategory::Photo);
    EXPECT_EQ(entries[1].itemId, "book_a");
    EXPECT_FALSE(entries[1].viewed);
    EXPECT_EQ(entries[2].itemId, "photo_a");
    EXPECT_FALSE(entries[2].viewed);
    EXPECT_EQ(entries[2].acquiredSequence, 2u);
    EXPECT_EQ(restored.progress().collectedItems, 3u);
    EXPECT_EQ(restored.progress().growthCollected, 3u);

    const exploration::ViewResult again = restored.openItem("photo_b");
    ASSERT_TRUE(again.succeeded());
    EXPECT_FALSE(again.view->firstView);
    const exploration::ViewResult fresh = restored.openItem("photo_a");
    ASSERT_TRUE(fresh.succeeded());
    EXPECT_TRUE(fresh.view->firstView);
}

TEST(PhotoChain, RealPhotoChangedAnomalyConfigUsesTakePhotoEvidence)
{
    ExplorationConfig catalog = loadRealCatalog();
    ASSERT_NE(exploration::ItemCatalog(catalog.items).find("sound_dragging"), nullptr);
    const basement::BasementConfig config = loadRealAnomalies();

    const basement::AnomalyDefinition* photo = nullptr;
    for (const auto& anomaly : config.anomalies)
        if (anomaly.id == "photo_changed")
            photo = &anomaly;
    ASSERT_NE(photo, nullptr);
    EXPECT_EQ(photo->category, basement::AnomalyCategory::PhotoEvidence);
    EXPECT_STREQ(basement::to_string(photo->category), "photo_evidence");
    EXPECT_EQ(photo->trigger.requiredCompleted.size(), 0u);
    EXPECT_EQ(photo->trigger.minimumResolvedAnomalies, 0u);
    EXPECT_EQ(photo->rewardItemId, "sound_dragging");
    ASSERT_EQ(photo->steps.size(), 1u);
    EXPECT_EQ(photo->steps[0].id, "photograph_changed_portrait");
    EXPECT_EQ(photo->steps[0].action, basement::PuzzleActionType::TakePhoto);
    EXPECT_STREQ(basement::to_string(photo->steps[0].action), "take_photo");
    EXPECT_EQ(photo->steps[0].key, "wall_photo_changed");
    EXPECT_TRUE(photo->steps[0].prerequisites.empty());

    EXPECT_NE(std::find(config.taskRequiredAnomalies.begin(),
                        config.taskRequiredAnomalies.end(), "photo_changed"),
              config.taskRequiredAnomalies.end());

    const basement::AnomalyDefinition* vent = nullptr;
    for (const auto& anomaly : config.anomalies)
        if (anomaly.id == "vent_scream")
            vent = &anomaly;
    ASSERT_NE(vent, nullptr);
    EXPECT_NE(std::find(vent->trigger.requiredCompleted.begin(),
                        vent->trigger.requiredCompleted.end(), "photo_changed"),
              vent->trigger.requiredCompleted.end());

    const exploration::ItemCatalog catalogView(catalog.items);
    const exploration::ItemDefinition* reward = catalogView.find(photo->rewardItemId);
    ASSERT_NE(reward, nullptr);
    EXPECT_EQ(reward->category, ItemCategory::MemoryClue);
    EXPECT_EQ(reward->chapter, Chapter::Sealed);
    EXPECT_FALSE(reward->audioCue.empty());
}

TEST(PhotoChain, PhotoChangedResolvesOnlyWithMatchingTakePhotoAndRewardsOnce)
{
    ExplorationConfig catalog = loadRealCatalog();
    exploration::ExplorationService service(catalog);
    basement::BasementAnomalySystem system(loadRealAnomalies(), service);
    system.enterBasement();
    system.drainEvents();

    ASSERT_NE(system.state("photo_changed"), nullptr);
    ASSERT_EQ(system.state("photo_changed")->status, basement::AnomalyStatus::Active);
    EXPECT_EQ(system.state("photo_changed")->failedAttempts, 0u);
    EXPECT_EQ(system.state("vent_scream")->status, basement::AnomalyStatus::Locked);

    const basement::ActionResult wrong = system.perform(
        {"photo_changed", basement::PuzzleActionType::TakePhoto, "wall_photo_wrong", 0.0});
    EXPECT_EQ(wrong.status, basement::ActionStatus::WrongAction);
    EXPECT_FALSE(wrong.progressed());
    EXPECT_EQ(system.state("photo_changed")->status, basement::AnomalyStatus::Active);
    EXPECT_EQ(system.state("photo_changed")->failedAttempts, 1u);
    EXPECT_TRUE(system.state("photo_changed")->completedSteps.empty());
    EXPECT_TRUE(service.inventory().entries().empty());
    EXPECT_TRUE(system.drainEvents().empty());

    const basement::ActionResult done = system.perform(
        {"photo_changed", basement::PuzzleActionType::TakePhoto, "wall_photo_changed", 0.0});
    EXPECT_EQ(done.status, basement::ActionStatus::AnomalyResolved);
    EXPECT_TRUE(done.resolved());
    EXPECT_EQ(done.anomalyId, "photo_changed");
    EXPECT_TRUE(done.stepId.empty()) << "resolution is reported by event stepId";
    EXPECT_EQ(system.state("photo_changed")->status, basement::AnomalyStatus::Resolved);

    EXPECT_TRUE(service.inventory().contains("sound_dragging"));
    EXPECT_EQ(service.inventory().size(), 1u);
    const exploration::ProgressSummary progress = service.progress();
    EXPECT_EQ(progress.clueCollected, 1u);
    EXPECT_EQ(progress.growthCollected, 0u);
    EXPECT_EQ(progress.categoryCollected[categoryIndex(ItemCategory::MemoryClue)], 1u);

    const auto events = system.drainEvents();
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].type, basement::BasementEventType::StepCompleted);
    EXPECT_EQ(events[0].anomalyId, "photo_changed");
    EXPECT_EQ(events[0].stepId, "photograph_changed_portrait");
    EXPECT_EQ(events[1].type, basement::BasementEventType::AnomalyResolved);
    EXPECT_EQ(events[1].anomalyId, "photo_changed");

    const basement::ActionResult again = system.perform(
        {"photo_changed", basement::PuzzleActionType::TakePhoto, "wall_photo_changed", 0.0});
    EXPECT_EQ(again.status, basement::ActionStatus::AlreadyResolved);
    EXPECT_EQ(service.inventory().size(), 1u);
    EXPECT_EQ(system.resolvedCount(), 1u);
    EXPECT_TRUE(system.drainEvents().empty());
    EXPECT_FALSE(system.taskComplete());
}

TEST(PhotoChain, PhotoChangedResolutionUnlocksVentScreamAfterBreaker)
{
    {
        ExplorationConfig catalog = loadRealCatalog();
        exploration::ExplorationService service(catalog);
        basement::BasementAnomalySystem system(loadRealAnomalies(), service);
        system.enterBasement();
        ASSERT_EQ(system.state("breaker")->status, basement::AnomalyStatus::Active);
        ASSERT_EQ(system.state("photo_changed")->status, basement::AnomalyStatus::Active);
        ASSERT_EQ(system.state("vent_scream")->status, basement::AnomalyStatus::Locked);

        resolveBreaker(system);
        EXPECT_EQ(system.state("breaker")->status, basement::AnomalyStatus::Resolved);
        EXPECT_EQ(system.state("vent_scream")->status, basement::AnomalyStatus::Locked);

        resolvePhotoChanged(system);
        EXPECT_EQ(system.state("photo_changed")->status, basement::AnomalyStatus::Resolved);
        EXPECT_EQ(system.state("vent_scream")->status, basement::AnomalyStatus::Active);
        EXPECT_EQ(system.state("confession_tape")->status, basement::AnomalyStatus::Locked);
        EXPECT_FALSE(system.taskComplete());
    }
    {
        ExplorationConfig catalog = loadRealCatalog();
        exploration::ExplorationService service(catalog);
        basement::BasementAnomalySystem system(loadRealAnomalies(), service);
        system.enterBasement();
        ASSERT_EQ(system.state("vent_scream")->status, basement::AnomalyStatus::Locked);

        resolvePhotoChanged(system);
        EXPECT_EQ(system.state("vent_scream")->status, basement::AnomalyStatus::Locked);

        resolveBreaker(system);
        EXPECT_EQ(system.state("breaker")->status, basement::AnomalyStatus::Resolved);
        EXPECT_EQ(system.state("vent_scream")->status, basement::AnomalyStatus::Active);
    }
}

TEST(PhotoChain, PhotoActionOnWrongAnomalyOrWrongActionIsRejected)
{
    ExplorationConfig catalog = loadRealCatalog();
    exploration::ExplorationService service(catalog);
    basement::BasementAnomalySystem system(loadRealAnomalies(), service);

    const basement::ActionResult early = system.perform(
        {"photo_changed", basement::PuzzleActionType::TakePhoto, "wall_photo_changed", 0.0});
    EXPECT_EQ(early.status, basement::ActionStatus::NotEntered);
    EXPECT_FALSE(early.progressed());

    system.enterBasement();
    system.drainEvents();

    const basement::ActionResult onBreaker = system.perform(
        {"breaker", basement::PuzzleActionType::TakePhoto, "wall_photo_changed", 0.0});
    EXPECT_EQ(onBreaker.status, basement::ActionStatus::WrongAction);
    EXPECT_EQ(onBreaker.anomalyId, "breaker");
    EXPECT_EQ(system.state("breaker")->status, basement::AnomalyStatus::Active);
    EXPECT_EQ(system.state("breaker")->failedAttempts, 1u);
    EXPECT_EQ(system.state("photo_changed")->status, basement::AnomalyStatus::Active);
    EXPECT_EQ(system.state("photo_changed")->failedAttempts, 0u);

    const basement::ActionResult wrongType = system.perform(
        {"photo_changed", basement::PuzzleActionType::DialNumber, "wall_photo_changed", 0.0});
    EXPECT_EQ(wrongType.status, basement::ActionStatus::WrongAction);
    EXPECT_FALSE(wrongType.progressed());
    EXPECT_TRUE(system.state("photo_changed")->completedSteps.empty());
    EXPECT_EQ(system.state("photo_changed")->failedAttempts, 1u);
}

TEST(PhotoChain, BLOCKED_RealCameraOnOffStateIsNotImplementedAtEventLayer)
{
    GTEST_SKIP() << "BLOCKED: camera on/off state is not implemented in gameplay/ai, "
                    "exploration or basement. It belongs to the engine/input path and "
                    "requires a GL/GLFW context; this suite does not fabricate it.";
}

TEST(PhotoChain, BLOCKED_CaptureBufferReadbackAfterPhoto)
{
    GTEST_SKIP() << "BLOCKED: no capture buffer or framebuffer readback is exposed at this "
                    "event layer. Verifying pixels after a photo needs the real engine "
                    "capture path and a GL context.";
}

TEST(PhotoChain, BLOCKED_ThirtySecondPhotoCountdown)
{
    GTEST_SKIP() << "BLOCKED: a real 30-second photo countdown is not implemented at this "
                    "layer. haunt wait/debounce times are unrelated and are not used as a "
                    "stand-in.";
}

TEST(PhotoChain, BLOCKED_CaptureCooldownAfterPhoto)
{
    GTEST_SKIP() << "BLOCKED: no capture cooldown is exposed by the photo event chain. The "
                    "haunt fixture cooldown is a different mechanic and is not treated as a "
                    "camera cooldown.";
}

TEST(PhotoChain, BLOCKED_RoomDistanceAngleCaptureGating)
{
    GTEST_SKIP() << "BLOCKED: capture-time room, distance and angle gating is not "
                    "implemented at this event layer. Exploration has pickup selection "
                    "logic, but that is not camera capture gating.";
}
