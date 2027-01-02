#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "qa_support.h"

namespace
{
using exploration::Chapter;
using exploration::Inventory;
using exploration::InventoryAddResult;
using exploration::InventoryEntry;
using exploration::ItemCatalog;
using exploration::ItemCategory;
using exploration::ItemDefinition;
using exploration::ItemGroup;

ItemDefinition makeClue(std::string id)
{
    ItemDefinition definition = qa::item(std::move(id), ItemCategory::MemoryClue);
    definition.audioCue = "audio:" + definition.id;
    return definition;
}
} // namespace

TEST(InventoryTest, DefaultInventoryHasZeroCapacityAndIsAlreadyFull)
{
    Inventory inventory;

    EXPECT_EQ(inventory.capacity(), 0u);
    EXPECT_EQ(inventory.size(), 0u);
    EXPECT_TRUE(inventory.full());
    EXPECT_TRUE(inventory.entries().empty());
    EXPECT_FALSE(inventory.contains("photo"));
    EXPECT_EQ(inventory.find("photo"), nullptr);
    EXPECT_TRUE(inventory.entries_of(ItemGroup::GrowthMaterial).empty());
    EXPECT_TRUE(inventory.entries_of(ItemGroup::MemoryClue).empty());
    EXPECT_TRUE(inventory.entries_of(ItemCategory::Photo).empty());
    EXPECT_FALSE(inventory.markViewed("photo"));
}

TEST(InventoryTest, ZeroCapacityRejectsAddsWithoutThrowing)
{
    Inventory inventory(0);

    const InventoryAddResult result = inventory.add(qa::item("photo"));

    EXPECT_EQ(result, InventoryAddResult::Full);
    EXPECT_EQ(inventory.size(), 0u);
    EXPECT_EQ(inventory.capacity(), 0u);
    EXPECT_FALSE(inventory.contains("photo"));
    EXPECT_TRUE(inventory.entries().empty());
    EXPECT_TRUE(inventory.full());
}

TEST(InventoryTest, CapacityOneAcceptsOnlyFirstDistinctItem)
{
    Inventory inventory(1);
    const InventoryAddResult first = inventory.add(qa::item("photo"));
    const InventoryAddResult second = inventory.add(qa::item("book", ItemCategory::Book));

    EXPECT_EQ(first, InventoryAddResult::Added);
    EXPECT_EQ(second, InventoryAddResult::Full);
    EXPECT_EQ(inventory.size(), 1u);
    EXPECT_EQ(inventory.capacity(), 1u);
    EXPECT_TRUE(inventory.full());
    EXPECT_TRUE(inventory.contains("photo"));
    EXPECT_FALSE(inventory.contains("book"));
    const InventoryEntry* entry = inventory.find("photo");
    ASSERT_NE(entry, nullptr);
    EXPECT_EQ(entry->acquiredSequence, 0u);
}

TEST(InventoryTest, DuplicateAddReturnsAlreadyPresentEvenWhenFull)
{
    Inventory inventory(1);
    ASSERT_EQ(inventory.add(qa::item("photo")), InventoryAddResult::Added);

    const InventoryAddResult duplicate = inventory.add(qa::item("photo", ItemCategory::Book));

    EXPECT_EQ(duplicate, InventoryAddResult::AlreadyPresent);
    EXPECT_EQ(inventory.size(), 1u);
    const InventoryEntry* entry = inventory.find("photo");
    ASSERT_NE(entry, nullptr);
    EXPECT_EQ(entry->category, ItemCategory::Photo);
    EXPECT_EQ(entry->group, ItemGroup::GrowthMaterial);
    EXPECT_EQ(entry->acquiredSequence, 0u);
}

TEST(InventoryTest, EntriesFollowAcquisitionOrderAndSequenceNumbers)
{
    Inventory inventory(4);
    const ItemDefinition photo = qa::item("photo");
    const ItemDefinition book = qa::item("book", ItemCategory::Book);
    const ItemDefinition clue = makeClue("clue");
    ASSERT_EQ(inventory.add(photo), InventoryAddResult::Added);
    ASSERT_EQ(inventory.add(book), InventoryAddResult::Added);
    ASSERT_EQ(inventory.add(clue), InventoryAddResult::Added);

    const std::vector<InventoryEntry>& entries = inventory.entries();

    ASSERT_EQ(entries.size(), 3u);
    EXPECT_EQ(entries[0].itemId, "photo");
    EXPECT_EQ(entries[0].acquiredSequence, 0u);
    EXPECT_EQ(entries[1].itemId, "book");
    EXPECT_EQ(entries[1].acquiredSequence, 1u);
    EXPECT_EQ(entries[2].itemId, "clue");
    EXPECT_EQ(entries[2].acquiredSequence, 2u);
    EXPECT_EQ(inventory.find("book")->acquiredSequence, 1u);
    EXPECT_EQ(inventory.add(photo), InventoryAddResult::AlreadyPresent);
    EXPECT_EQ(inventory.size(), 3u);
    EXPECT_EQ(inventory.entries().back().acquiredSequence, 2u);
}

TEST(InventoryTest, FailedAddsLeaveEntriesUnchanged)
{
    Inventory inventory(2);
    ASSERT_EQ(inventory.add(qa::item("photo")), InventoryAddResult::Added);
    ASSERT_EQ(inventory.add(qa::item("book", ItemCategory::Book)), InventoryAddResult::Added);
    ASSERT_TRUE(inventory.markViewed("photo"));
    const std::vector<InventoryEntry> before = inventory.entries();

    EXPECT_EQ(inventory.add(qa::item("paper", ItemCategory::Paper)), InventoryAddResult::Full);
    EXPECT_EQ(inventory.add(qa::item("photo")), InventoryAddResult::AlreadyPresent);

    ASSERT_EQ(inventory.entries().size(), before.size());
    for (std::size_t i = 0; i < before.size(); ++i)
    {
        EXPECT_EQ(inventory.entries()[i].itemId, before[i].itemId);
        EXPECT_EQ(inventory.entries()[i].acquiredSequence, before[i].acquiredSequence);
        EXPECT_EQ(inventory.entries()[i].viewed, before[i].viewed);
        EXPECT_EQ(inventory.entries()[i].category, before[i].category);
        EXPECT_EQ(inventory.entries()[i].group, before[i].group);
    }
    EXPECT_TRUE(inventory.contains("photo"));
    EXPECT_FALSE(inventory.contains("paper"));
}

TEST(InventoryTest, ContainsAndFindReturnStoredEntryData)
{
    Inventory inventory(3);
    ASSERT_EQ(inventory.add(qa::item("photo")), InventoryAddResult::Added);
    ASSERT_EQ(inventory.add(qa::item("clue", ItemCategory::MemoryClue)), InventoryAddResult::Added);

    EXPECT_TRUE(inventory.contains("photo"));
    EXPECT_TRUE(inventory.contains("clue"));
    EXPECT_FALSE(inventory.contains("missing"));
    const InventoryEntry* photo = inventory.find("photo");
    ASSERT_NE(photo, nullptr);
    EXPECT_EQ(photo->itemId, "photo");
    EXPECT_EQ(photo->category, ItemCategory::Photo);
    EXPECT_EQ(photo->group, ItemGroup::GrowthMaterial);
    EXPECT_EQ(photo->acquiredSequence, 0u);
    EXPECT_FALSE(photo->viewed);
    const InventoryEntry* clue = inventory.find("clue");
    ASSERT_NE(clue, nullptr);
    EXPECT_EQ(clue->category, ItemCategory::MemoryClue);
    EXPECT_EQ(clue->group, ItemGroup::MemoryClue);
    EXPECT_EQ(clue->acquiredSequence, 1u);
    EXPECT_EQ(inventory.find("missing"), nullptr);
}

TEST(InventoryTest, MarkViewedSetsFlagAndRejectsUnknownIds)
{
    Inventory inventory(3);
    ASSERT_EQ(inventory.add(qa::item("photo")), InventoryAddResult::Added);

    EXPECT_TRUE(inventory.markViewed("photo"));
    ASSERT_NE(inventory.find("photo"), nullptr);
    EXPECT_TRUE(inventory.find("photo")->viewed);
    EXPECT_TRUE(inventory.markViewed("photo"));
    EXPECT_TRUE(inventory.find("photo")->viewed);
    EXPECT_FALSE(inventory.markViewed("missing"));
    EXPECT_EQ(inventory.find("missing"), nullptr);
    EXPECT_EQ(inventory.size(), 1u);
}

TEST(InventoryTest, MarkViewedLeavesOrderSequencesAndOtherEntriesUnchanged)
{
    Inventory inventory(4);
    ASSERT_EQ(inventory.add(qa::item("photo")), InventoryAddResult::Added);
    ASSERT_EQ(inventory.add(qa::item("book", ItemCategory::Book)), InventoryAddResult::Added);
    ASSERT_EQ(inventory.add(qa::item("clue", ItemCategory::MemoryClue)), InventoryAddResult::Added);

    ASSERT_TRUE(inventory.markViewed("book"));

    ASSERT_EQ(inventory.entries().size(), 3u);
    EXPECT_FALSE(inventory.find("photo")->viewed);
    EXPECT_TRUE(inventory.find("book")->viewed);
    EXPECT_FALSE(inventory.find("clue")->viewed);
    const ItemCategory expectedCategories[] = {
        ItemCategory::Photo, ItemCategory::Book, ItemCategory::MemoryClue};
    const std::uint64_t expectedSequences[] = {0u, 1u, 2u};
    for (std::size_t i = 0; i < inventory.entries().size(); ++i)
    {
        EXPECT_EQ(inventory.entries()[i].category, expectedCategories[i]);
        EXPECT_EQ(inventory.entries()[i].acquiredSequence, expectedSequences[i]);
    }
}

TEST(InventoryTest, EntriesOfGroupPartitionsGrowthMaterialsAndClues)
{
    Inventory inventory(6);
    ASSERT_EQ(inventory.add(qa::item("photo")), InventoryAddResult::Added);
    ASSERT_EQ(inventory.add(makeClue("sound-1")), InventoryAddResult::Added);
    ASSERT_EQ(inventory.add(qa::item("book", ItemCategory::Book)), InventoryAddResult::Added);
    ASSERT_EQ(inventory.add(qa::item("paper", ItemCategory::Paper)), InventoryAddResult::Added);
    ASSERT_EQ(inventory.add(makeClue("sound-2")), InventoryAddResult::Added);

    const std::vector<const InventoryEntry*> growth =
        inventory.entries_of(ItemGroup::GrowthMaterial);
    const std::vector<const InventoryEntry*> clues =
        inventory.entries_of(ItemGroup::MemoryClue);

    ASSERT_EQ(growth.size(), 3u);
    EXPECT_EQ(growth[0]->itemId, "photo");
    EXPECT_EQ(growth[1]->itemId, "book");
    EXPECT_EQ(growth[2]->itemId, "paper");
    for (const InventoryEntry* entry : growth)
        EXPECT_EQ(entry->group, ItemGroup::GrowthMaterial);
    ASSERT_EQ(clues.size(), 2u);
    EXPECT_EQ(clues[0]->itemId, "sound-1");
    EXPECT_EQ(clues[1]->itemId, "sound-2");
    for (const InventoryEntry* entry : clues)
        EXPECT_EQ(entry->group, ItemGroup::MemoryClue);
    EXPECT_EQ(growth.size() + clues.size(), inventory.size());
}

TEST(InventoryTest, EntriesOfCategoryFiltersEachCategory)
{
    Inventory inventory(6);
    ASSERT_EQ(inventory.add(qa::item("photo-1")), InventoryAddResult::Added);
    ASSERT_EQ(inventory.add(qa::item("book-1", ItemCategory::Book)), InventoryAddResult::Added);
    ASSERT_EQ(inventory.add(qa::item("paper-1", ItemCategory::Paper)), InventoryAddResult::Added);
    ASSERT_EQ(inventory.add(makeClue("clue-1")), InventoryAddResult::Added);
    ASSERT_EQ(inventory.add(qa::item("photo-2")), InventoryAddResult::Added);

    const std::vector<const InventoryEntry*> photos =
        inventory.entries_of(ItemCategory::Photo);
    const std::vector<const InventoryEntry*> books =
        inventory.entries_of(ItemCategory::Book);
    const std::vector<const InventoryEntry*> papers =
        inventory.entries_of(ItemCategory::Paper);
    const std::vector<const InventoryEntry*> clues =
        inventory.entries_of(ItemCategory::MemoryClue);

    ASSERT_EQ(photos.size(), 2u);
    EXPECT_EQ(photos[0]->itemId, "photo-1");
    EXPECT_EQ(photos[1]->itemId, "photo-2");
    ASSERT_EQ(books.size(), 1u);
    EXPECT_EQ(books[0]->itemId, "book-1");
    ASSERT_EQ(papers.size(), 1u);
    EXPECT_EQ(papers[0]->itemId, "paper-1");
    ASSERT_EQ(clues.size(), 1u);
    EXPECT_EQ(clues[0]->itemId, "clue-1");
    EXPECT_EQ(photos.size() + books.size() + papers.size() + clues.size(), inventory.size());
}

TEST(InventoryTest, FilterPointersReferenceStoredEntries)
{
    Inventory inventory(3);
    ASSERT_EQ(inventory.add(qa::item("photo")), InventoryAddResult::Added);
    ASSERT_EQ(inventory.add(qa::item("book", ItemCategory::Book)), InventoryAddResult::Added);
    ASSERT_EQ(inventory.add(makeClue("clue")), InventoryAddResult::Added);

    const std::vector<const InventoryEntry*> growth =
        inventory.entries_of(ItemGroup::GrowthMaterial);
    const std::vector<const InventoryEntry*> photos =
        inventory.entries_of(ItemCategory::Photo);

    ASSERT_EQ(growth.size(), 2u);
    EXPECT_EQ(growth[0], &inventory.entries()[0]);
    EXPECT_EQ(growth[1], &inventory.entries()[1]);
    ASSERT_EQ(photos.size(), 1u);
    EXPECT_EQ(photos[0], &inventory.entries()[0]);
    EXPECT_EQ(photos[0]->itemId, "photo");
}

TEST(InventoryTest, FullBecomesTrueExactlyWhenCapacityIsReached)
{
    Inventory inventory(3);

    EXPECT_FALSE(inventory.full());
    ASSERT_EQ(inventory.add(qa::item("photo")), InventoryAddResult::Added);
    EXPECT_FALSE(inventory.full());
    ASSERT_EQ(inventory.add(qa::item("book", ItemCategory::Book)), InventoryAddResult::Added);
    EXPECT_FALSE(inventory.full());
    ASSERT_EQ(inventory.add(qa::item("paper", ItemCategory::Paper)), InventoryAddResult::Added);

    EXPECT_TRUE(inventory.full());
    EXPECT_EQ(inventory.size(), 3u);
    EXPECT_EQ(inventory.capacity(), 3u);
    EXPECT_EQ(inventory.add(makeClue("clue")), InventoryAddResult::Full);
    EXPECT_EQ(inventory.size(), 3u);
}

TEST(InventoryTest, AddedEntryCopiesCategoryAndDerivesGroup)
{
    Inventory inventory(4);
    const ItemCategory categories[] = {
        ItemCategory::Photo, ItemCategory::Book, ItemCategory::Paper, ItemCategory::MemoryClue};

    for (std::size_t i = 0; i < 4; ++i)
    {
        const ItemDefinition definition =
            qa::item("item-" + std::to_string(i), categories[i]);

        ASSERT_EQ(inventory.add(definition), InventoryAddResult::Added);

        const InventoryEntry* entry = inventory.find(definition.id);
        ASSERT_NE(entry, nullptr);
        EXPECT_EQ(entry->itemId, definition.id);
        EXPECT_EQ(entry->category, categories[i]);
        EXPECT_EQ(entry->group, exploration::group_of(categories[i]));
        EXPECT_EQ(entry->acquiredSequence, i);
        EXPECT_FALSE(entry->viewed);
    }
}

TEST(InventoryTest, GroupOfMapsMemoryClueAwayFromGrowthMaterial)
{
    EXPECT_EQ(exploration::group_of(ItemCategory::Photo), ItemGroup::GrowthMaterial);
    EXPECT_EQ(exploration::group_of(ItemCategory::Book), ItemGroup::GrowthMaterial);
    EXPECT_EQ(exploration::group_of(ItemCategory::Paper), ItemGroup::GrowthMaterial);
    EXPECT_EQ(exploration::group_of(ItemCategory::MemoryClue), ItemGroup::MemoryClue);
}

TEST(InventoryTest, ToStringHelpersUseStableNames)
{
    EXPECT_STREQ(exploration::to_string(ItemCategory::Photo), "photo");
    EXPECT_STREQ(exploration::to_string(ItemCategory::Book), "book");
    EXPECT_STREQ(exploration::to_string(ItemCategory::Paper), "paper");
    EXPECT_STREQ(exploration::to_string(ItemCategory::MemoryClue), "memory_clue");
    EXPECT_STREQ(exploration::to_string(ItemGroup::GrowthMaterial), "growth_material");
    EXPECT_STREQ(exploration::to_string(ItemGroup::MemoryClue), "memory_clue");
    EXPECT_STREQ(exploration::to_string(Chapter::Memories), "memories");
    EXPECT_STREQ(exploration::to_string(Chapter::Sealed), "sealed");
    EXPECT_STREQ(exploration::to_string(static_cast<ItemCategory>(99)), "unknown");
    EXPECT_STREQ(exploration::to_string(static_cast<ItemGroup>(99)), "unknown");
    EXPECT_STREQ(exploration::to_string(static_cast<Chapter>(99)), "unknown");
}

TEST(InventoryTest, DefaultItemDefinitionStartsAsPaperInMemories)
{
    const ItemDefinition definition;

    EXPECT_TRUE(definition.id.empty());
    EXPECT_TRUE(definition.name.empty());
    EXPECT_EQ(definition.category, ItemCategory::Paper);
    EXPECT_EQ(definition.chapter, Chapter::Memories);
    EXPECT_TRUE(definition.viewText.empty());
    EXPECT_TRUE(definition.pickupPrompt.empty());
    EXPECT_TRUE(definition.viewAsset.empty());
    EXPECT_TRUE(definition.audioCue.empty());
    EXPECT_EQ(exploration::group_of(definition.category), ItemGroup::GrowthMaterial);
}

TEST(InventoryTest, CatalogIndexesDefinitionsAndFindsById)
{
    ItemDefinition photo = qa::item("photo");
    photo.viewAsset = "asset/photo.png";
    photo.audioCue = "audio/photo";
    ItemDefinition clue = makeClue("clue");
    clue.chapter = Chapter::Sealed;
    const ItemCatalog catalog(std::vector<ItemDefinition>{photo, clue});

    EXPECT_EQ(catalog.size(), 2u);
    ASSERT_EQ(catalog.items().size(), 2u);
    EXPECT_EQ(catalog.items()[0].id, "photo");
    EXPECT_EQ(catalog.items()[1].id, "clue");
    const ItemDefinition* found = catalog.find("photo");
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->id, "photo");
    EXPECT_EQ(found->name, "QA photo");
    EXPECT_EQ(found->category, ItemCategory::Photo);
    EXPECT_EQ(found->chapter, Chapter::Memories);
    EXPECT_EQ(found->viewText, "text:photo");
    EXPECT_EQ(found->pickupPrompt, "pick:photo");
    EXPECT_EQ(found->viewAsset, "asset/photo.png");
    EXPECT_EQ(found->audioCue, "audio/photo");
    const ItemDefinition* foundClue = catalog.find("clue");
    ASSERT_NE(foundClue, nullptr);
    EXPECT_EQ(foundClue->category, ItemCategory::MemoryClue);
    EXPECT_EQ(foundClue->chapter, Chapter::Sealed);
    EXPECT_EQ(foundClue->audioCue, "audio:clue");
    EXPECT_EQ(catalog.find("missing"), nullptr);
}

TEST(InventoryTest, CatalogRejectsEmptyAndDuplicateIds)
{
    const std::vector<ItemDefinition> emptyId = {qa::item("")};
    const std::vector<ItemDefinition> duplicateIds = {qa::item("photo"), qa::item("photo")};

    EXPECT_THROW(ItemCatalog{emptyId}, exploration::ExplorationConfigError);
    EXPECT_THROW(ItemCatalog{duplicateIds}, exploration::ExplorationConfigError);
    const ItemCatalog empty{std::vector<ItemDefinition>{}};
    EXPECT_EQ(empty.size(), 0u);
    EXPECT_TRUE(empty.items().empty());
    EXPECT_EQ(empty.find("photo"), nullptr);
}

TEST(InventoryTest, InventoryCopyIsIndependentAndPreservesOrder)
{
    Inventory original(3);
    ASSERT_EQ(original.add(qa::item("photo")), InventoryAddResult::Added);
    ASSERT_EQ(original.add(qa::item("book", ItemCategory::Book)), InventoryAddResult::Added);
    ASSERT_TRUE(original.markViewed("photo"));
    Inventory copy = original;

    EXPECT_EQ(copy.capacity(), 3u);
    ASSERT_EQ(copy.entries().size(), 2u);
    EXPECT_EQ(copy.entries()[0].itemId, "photo");
    EXPECT_EQ(copy.entries()[1].itemId, "book");
    EXPECT_EQ(copy.entries()[1].acquiredSequence, 1u);
    EXPECT_TRUE(copy.markViewed("book"));
    EXPECT_TRUE(copy.find("book")->viewed);
    EXPECT_FALSE(original.find("book")->viewed);
    EXPECT_TRUE(original.find("photo")->viewed);
    EXPECT_EQ(original.size(), 2u);
    ASSERT_EQ(copy.add(qa::item("paper", ItemCategory::Paper)), InventoryAddResult::Added);
    EXPECT_EQ(copy.size(), 3u);
    EXPECT_EQ(original.size(), 2u);
    EXPECT_FALSE(original.contains("paper"));
}
