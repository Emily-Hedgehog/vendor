#include "exploration/exploration_system.h"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace exploration;

namespace
{
int gChecks = 0;
int gFailures = 0;

void check(bool condition, const std::string& what)
{
    ++gChecks;
    if (!condition)
    {
        ++gFailures;
        std::cout << "[FAIL] " << what << std::endl;
    }
}

InteractionCandidate candidate(const std::string& instance, const std::string& item,
                               float x, float y, float z, int priority = 0)
{
    InteractionCandidate result;
    result.interactableId = instance;
    result.itemId = item;
    result.position = {x, y, z};
    result.priority = priority;
    return result;
}

bool has_event(const std::vector<ExplorationEvent>& events, ExplorationEventType type)
{
    for (const auto& event : events)
        if (event.type == type)
            return true;
    return false;
}

int count_events(const std::vector<ExplorationEvent>& events, ExplorationEventType type)
{
    int count = 0;
    for (const auto& event : events)
        if (event.type == type)
            ++count;
    return count;
}

class ThrowingRepository final : public IExplorationRepository
{
public:
    std::optional<ExplorationSnapshot> load() override { throw std::runtime_error("disk offline"); }
    bool save(const ExplorationSnapshot&) override { throw std::runtime_error("disk full"); }
};

void test_catalog(const std::string& configPath)
{
    const ExplorationConfig config = load_config_file(configPath);
    const ExplorationService service(config);
    check(service.catalog().size() == 23, "catalog loads 23 items");
    check(service.config().inventoryCapacity == 24, "inventory capacity parsed");

    const ProgressSummary initial = service.progress();
    check(initial.totalItems == 23, "progress total = 23");
    check(initial.collectedItems == 0, "new game starts empty");
    check(initial.growthTotal == 12, "12 growth materials");
    check(initial.clueTotal == 11, "11 story memory clues (10 sound fragments + stopped clock)");
    check(initial.categoryTotal[static_cast<std::size_t>(ItemCategory::Photo)] == 4, "4 photos");
    check(initial.categoryTotal[static_cast<std::size_t>(ItemCategory::Book)] == 4, "4 books");
    check(initial.categoryTotal[static_cast<std::size_t>(ItemCategory::Paper)] == 4, "4 papers");
    check(initial.categoryTotal[static_cast<std::size_t>(ItemCategory::MemoryClue)] == 11, "11 clues");
    check(!initial.basementUnlocked, "basement locked on new game");
    check(initial.growthStillNeeded == 10, "initial growth deficit = 10");
    check(initial.missingRequiredItems.size() == 3, "three mandatory growth items missing");
    check(initial.completionPercent == 0.0f, "initial percent = 0");

    const ItemDefinition* book = service.catalog().find("book_father_diary");
    check(book != nullptr && book->category == ItemCategory::Book &&
          book->chapter == Chapter::Memories && group_of(book->category) == ItemGroup::GrowthMaterial,
          "item definition fields and derived group");
    const ItemDefinition* tape = service.catalog().find("sound_confession_tape");
    check(tape != nullptr && tape->category == ItemCategory::MemoryClue &&
          tape->chapter == Chapter::Sealed && tape->audioCue == "confession_tape",
          "sound clue carries chapter and audioCue metadata");
    for (const auto& item : service.catalog().items())
    {
        if (item.category == ItemCategory::MemoryClue)
        {
            check(!item.audioCue.empty() && item.chapter == Chapter::Sealed,
                  "every memory clue is a sealed-chapter sound fragment: " + item.id);
        }
        else
        {
            check(item.audioCue.empty() && item.chapter == Chapter::Memories,
                  "growth material belongs to chapter 1 memories: " + item.id);
        }
    }
    check(group_of(ItemCategory::MemoryClue) == ItemGroup::MemoryClue, "clue group");
    check(std::string(to_string(ItemCategory::MemoryClue)) == "memory_clue", "category string");

    struct Invalid { const char* name; const char* json; };
    const Invalid invalidConfigs[] = {
        {"bad root", "[]"},
        {"unsupported schema", R"({"schemaVersion":2,"inventoryCapacity":4,"basementRule":{"minimumGrowthCollected":0,"requiredItemIds":[]},"items":[]})"},
        {"zero capacity", R"({"schemaVersion":1,"inventoryCapacity":0,"basementRule":{"minimumGrowthCollected":0,"requiredItemIds":[]},"items":[]})"},
        {"empty items", R"({"schemaVersion":1,"inventoryCapacity":4,"basementRule":{"minimumGrowthCollected":0,"requiredItemIds":[]},"items":[]})"},
        {"bad category", R"({"schemaVersion":1,"inventoryCapacity":4,"basementRule":{"minimumGrowthCollected":0,"requiredItemIds":[]},"items":[{"id":"x","name":"X","category":"video","chapter":"memories","viewText":"t"}]})"},
        {"duplicate id", R"({"schemaVersion":1,"inventoryCapacity":4,"basementRule":{"minimumGrowthCollected":0,"requiredItemIds":[]},"items":[{"id":"x","name":"X","category":"photo","chapter":"memories","viewText":"t"},{"id":"x","name":"Y","category":"book","chapter":"sealed","viewText":"t"}]})"},
        {"impossible threshold", R"({"schemaVersion":1,"inventoryCapacity":4,"basementRule":{"minimumGrowthCollected":2,"requiredItemIds":[]},"items":[{"id":"x","name":"X","category":"photo","chapter":"memories","viewText":"t"}]})"},
        {"unknown requirement", R"({"schemaVersion":1,"inventoryCapacity":4,"basementRule":{"minimumGrowthCollected":0,"requiredItemIds":["missing"]},"items":[{"id":"x","name":"X","category":"photo","chapter":"memories","viewText":"t"}]})"},
        {"missing view text", R"({"schemaVersion":1,"inventoryCapacity":4,"basementRule":{"minimumGrowthCollected":0,"requiredItemIds":[]},"items":[{"id":"x","name":"X","category":"photo","chapter":"memories"}]})"},
        {"sound clue without audioCue", R"({"schemaVersion":1,"inventoryCapacity":4,"basementRule":{"minimumGrowthCollected":0,"requiredItemIds":[]},"items":[{"id":"s","name":"S","category":"memory_clue","chapter":"sealed","viewText":"listen"}]})"},
    };
    for (const auto& item : invalidConfigs)
    {
        bool threw = false;
        try { (void)parse_config_text(item.json); }
        catch (const ExplorationConfigError&) { threw = true; }
        check(threw, std::string("invalid config rejected: ") + item.name);
    }
}

void test_selection_and_hints(const ExplorationConfig& config)
{
    ExplorationService service(config);
    const PlayerView view{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}};

    const auto empty = service.selectInteractable(
        view, {candidate("far", "photo_childhood", 0.0f, 0.0f, -2.5f)});
    check(!empty.has_value(), "object beyond max distance is ignored");

    const auto behind = service.selectInteractable(
        view, {candidate("behind", "photo_childhood", 0.0f, 0.0f, 1.0f)});
    check(!behind.has_value(), "object behind listener is ignored");

    auto disabled = candidate("disabled", "photo_childhood", 0.0f, 0.0f, -1.0f);
    disabled.enabled = false;
    auto hidden = candidate("hidden", "photo_school_gate", 0.0f, 0.0f, -1.0f);
    hidden.visible = false;
    check(!service.selectInteractable(view, {disabled, hidden}).has_value(),
          "disabled and invisible candidates are ignored");
    check(!service.selectInteractable(view, {candidate("unknown", "not_an_item", 0.0f, 0.0f, -1.0f)}).has_value(),
          "unknown item is ignored");
    check(!service.selectInteractable(PlayerView{{0, 0, 0}, {0, 0, 0}}, {candidate("x", "photo_childhood", 0, 0, -1)}).has_value(),
          "zero forward vector selects nothing");

    // 优先级 > 夹角 > 距离 > interactableId。
    const std::vector<InteractionCandidate> prioritySet = {
        candidate("center", "photo_childhood", 0.0f, 0.0f, -0.5f, 1),
        candidate("priority2", "photo_school_gate", 0.2f, 0.0f, -1.0f, 2),
    };
    const auto priority = service.selectInteractable(view, prioritySet);
    check(priority && priority->interactableId == "priority2", "higher priority wins over closer target");

    const auto angle = service.selectInteractable(view, {
        candidate("offaxis", "photo_childhood", 0.25f, 0.0f, -1.0f),
        candidate("center", "photo_school_gate", 0.0f, 0.0f, -1.0f),
    });
    check(angle && angle->interactableId == "center", "smaller angle wins at equal priority");

    const auto distance = service.selectInteractable(view, {
        candidate("far", "photo_childhood", 0.0f, 0.0f, -1.4f),
        candidate("near", "photo_school_gate", 0.0f, 0.0f, -0.8f),
    });
    check(distance && distance->interactableId == "near", "smaller distance wins when angles equal");

    const auto lexical = service.selectInteractable(view, {
        candidate("b", "photo_childhood", 0.0f, 0.0f, -1.0f),
        candidate("a", "photo_school_gate", 0.0f, 0.0f, -1.0f),
    });
    check(lexical && lexical->interactableId == "a", "interactableId makes ties deterministic");

    auto tight = candidate("tight", "photo_childhood", 0.3f, 0.0f, -1.0f);
    const auto normal = service.selectInteractable(view, {tight});
    check(normal.has_value(), "within default 18 degree cone");
    tight.maxAngleDegrees = 5.0f;
    check(!service.selectInteractable(view, {tight}).has_value(), "per-candidate angle limit respected");

    const InteractionCandidate photo = candidate("photo_instance", "photo_childhood", 0.0f, 0.0f, -1.0f);
    const InteractionHint hint = service.queryHint(photo);
    check(hint.code == InteractionHintCode::PickupAvailable && hint.interactable &&
          hint.text == "拾取「童年的合影」", "pickup hint comes from config");
    check(service.queryHint(candidate("x", "missing", 0, 0, -1)).code == InteractionHintCode::UnknownItem,
          "unknown hint");
    auto off = photo;
    off.enabled = false;
    check(service.queryHint(off).code == InteractionHintCode::Unavailable, "disabled hint");
}

void test_pickup_inventory_view(const ExplorationConfig& config)
{
    ExplorationService service(config);
    std::vector<ExplorationEvent> events = service.drainEvents();
    check(events.empty(), "no events initially");

    auto missing = service.pickUp(candidate("ghost", "not_an_item", 0, 0, -1));
    check(missing.status == PickupStatus::UnknownItem && !missing.succeeded(), "unknown pickup rejected");
    auto off = candidate("off", "photo_childhood", 0, 0, -1);
    off.enabled = false;
    check(service.pickUp(off).status == PickupStatus::Unavailable, "disabled pickup rejected");

    const auto photo = candidate("PROP_Photo_01", "photo_childhood", 0, 0, -1);
    const PickupResult first = service.pickUp(photo);
    check(first.succeeded() && first.progress.collectedItems == 1 &&
          first.progress.growthCollected == 1, "first pickup succeeds and updates progress");
    check(service.inventory().size() == 1 && service.inventory().contains("photo_childhood"),
          "inventory stores item by id");
    const InventoryEntry* entry = service.inventory().find("photo_childhood");
    check(entry && entry->category == ItemCategory::Photo &&
          entry->group == ItemGroup::GrowthMaterial && !entry->viewed &&
          entry->acquiredSequence == 0, "inventory entry metadata");
    check(std::abs(first.progress.completionPercent - 100.0f / 23.0f) < 0.001f,
          "completion percent = 1/23");
    events = service.drainEvents();
    check(count_events(events, ExplorationEventType::ItemCollected) == 1, "ItemCollected event emitted");
    check(count_events(events, ExplorationEventType::ProgressChanged) == 1, "ProgressChanged event emitted");
    check(!has_event(events, ExplorationEventType::BasementUnlocked), "no unlock yet");

    // 同一个 itemId 的另一个场景实例也不能重复拾取。
    const auto duplicate = service.pickUp(candidate("PROP_Photo_Copy", "photo_childhood", 0, 0, -1));
    check(duplicate.status == PickupStatus::AlreadyCollected, "duplicate instance rejected by itemId");
    check(service.inventory().size() == 1, "duplicate does not add inventory entry");
    check(service.drainEvents().empty(), "failed duplicate produces no events");
    check(service.queryHint(photo).code == InteractionHintCode::AlreadyCollected,
          "collected item hint says already collected");
    check(!service.selectInteractable(PlayerView{{0, 0, 0}, {0, 0, -1}}, {photo}).has_value(),
          "collected item is not selectable again");

    // 查看流程。
    check(service.openItem("not_an_item").status == ViewStatus::UnknownItem, "view unknown rejected");
    check(service.openItem("book_father_diary").status == ViewStatus::NotCollected,
          "view uncollected rejected");
    const ViewResult view1 = service.openItem("photo_childhood");
    check(view1.succeeded() && view1.view && view1.view->firstView &&
          view1.view->name == "童年的合影" && view1.view->text.find("老宅") != std::string::npos,
          "first view returns content");
    check(service.inventory().find("photo_childhood")->viewed, "first view marks viewed");
    events = service.drainEvents();
    check(events.size() == 1 && events[0].type == ExplorationEventType::ItemViewed &&
          events[0].firstTime, "ItemViewed firstTime event");
    const ViewResult view2 = service.openItem("photo_childhood");
    check(view2.succeeded() && view2.view && !view2.view->firstView, "repeat view allowed, firstView=false");
    check(service.inventory().size() == 1, "repeat view does not duplicate inventory entry");
    events = service.drainEvents();
    check(events.size() == 1 && events[0].type == ExplorationEventType::ItemViewed &&
          !events[0].firstTime, "repeat view event firstTime=false");

    // 分类管理与获得顺序。
    check(service.pickUp(candidate("p2", "photo_school_gate", 0, 0, -1)).succeeded(), "pick second photo");
    check(service.pickUp(candidate("c1", "clue_music_box", 0, 0, -1)).succeeded(), "pick memory clue");
    check(service.inventory().entries().size() == 3 &&
          service.inventory().entries()[0].itemId == "photo_childhood" &&
          service.inventory().entries()[2].itemId == "clue_music_box",
          "inventory keeps acquisition order");
    check(service.inventory().entries_of(ItemCategory::Photo).size() == 2, "filter photos");
    check(service.inventory().entries_of(ItemGroup::GrowthMaterial).size() == 2, "filter growth materials");
    check(service.inventory().entries_of(ItemGroup::MemoryClue).size() == 1, "filter clues");
    const ViewResult clueView = service.openItem("clue_music_box");
    check(clueView.succeeded() && clueView.view && clueView.view->audioCue == "clue_music_box" &&
          clueView.view->chapter == Chapter::Sealed && clueView.view->text.find("落锁") != std::string::npos,
          "sound clue view exposes audioCue and transcript");
    const ProgressSummary p = service.progress();
    check(p.growthCollected == 2 && p.clueCollected == 1 && p.categoryCollected[0] == 2 &&
          p.categoryCollected[3] == 1, "progress counts groups and categories");
    service.drainEvents();

    // 容量限制与提示。
    ExplorationConfig small = config;
    small.inventoryCapacity = 1;
    ExplorationService tiny(small);
    check(tiny.pickUp(candidate("p1", "photo_childhood", 0, 0, -1)).succeeded(), "fill one-slot inventory");
    const auto full = tiny.pickUp(candidate("p2", "photo_school_gate", 0, 0, -1));
    check(full.status == PickupStatus::InventoryFull && tiny.inventory().size() == 1,
          "full inventory rejects new pickup");
    const auto fullHint = tiny.queryHint(candidate("p2", "photo_school_gate", 0, 0, -1));
    check(fullHint.code == InteractionHintCode::InventoryFull && !fullHint.interactable &&
          fullHint.text == "背包已满", "full inventory hint");
}

void test_progress_and_unlock(const ExplorationConfig& config)
{
    ExplorationService service(config);
    int unlockEvents = 0;
    for (const auto& item : config.items)
    {
        const PickupResult result = service.pickUp(candidate(item.id, item.id, 0, 0, -1));
        check(result.succeeded(), "pickup " + item.id);
        const auto events = service.drainEvents();
        unlockEvents += count_events(events, ExplorationEventType::BasementUnlocked);
        if (item.id == "paper_report_card")
        {
            check(result.progress.growthCollected == 10, "ten growth materials collected");
            check(result.progress.growthStillNeeded == 0, "growth count requirement met");
            check(!result.progress.basementUnlocked &&
                  result.progress.missingRequiredItems.size() == 1 &&
                  result.progress.missingRequiredItems[0] == "paper_letter_home",
                  "still locked: mandatory growth letter missing");
        }
        if (item.id == "paper_movie_ticket")
        {
            check(result.progress.growthCollected == 12 && result.progress.clueCollected == 0,
                  "all 12 growth materials collected before basement sounds");
            check(result.progress.basementUnlocked, "chapter-1 materials unlock the basement");
            check(unlockEvents == 1, "unlock happens once at the final mandatory threshold");
        }
        if (item.id == "sound_unanswered_phone")
        {
            check(result.progress.clueCollected == 2 && result.progress.basementUnlocked,
                  "basement sound clues do not lock or re-trigger the entrance");
        }
    }
    const ProgressSummary done = service.progress();
    check(done.basementUnlocked, "basement stays unlocked");
    check(done.collectedItems == 23 && done.growthCollected == 12 && done.clueCollected == 11,
          "all items counted");
    check(done.growthStillNeeded == 0 && done.missingRequiredItems.empty(), "no missing requirements");
    check(done.completionPercent == 100.0f, "completion percent reaches 100");
    check(unlockEvents == 1, "BasementUnlocked emitted exactly once");

    // 不满足数量门槛：只收齐必需项仍然锁定。
    ExplorationService threshold(config);
    for (const char* id : {"photo_childhood", "book_father_diary", "paper_letter_home"})
    {
        const auto result = threshold.pickUp(candidate(id, id, 0, 0, -1));
        check(result.succeeded() && !result.progress.basementUnlocked,
              std::string("mandatory items alone do not unlock: ") + id);
    }
    const ProgressSummary partial = threshold.progress();
    check(!partial.basementUnlocked && partial.missingRequiredItems.empty() &&
          partial.growthStillNeeded == 7, "explicit report of remaining growth count");
    threshold.drainEvents();

    // 数量达标但缺一项必需资料：仍不解锁；补齐后立即解锁。
    ExplorationService countOnly(config);
    for (const auto& item : config.items)
    {
        if (item.category == ItemCategory::MemoryClue || item.id == "paper_letter_home")
            continue;
        if (item.id == "paper_movie_ticket")
            continue; // 只先收 10 件非必需资料中的 10 件
        countOnly.pickUp(candidate(item.id, item.id, 0, 0, -1));
    }
    const ProgressSummary ten = countOnly.progress();
    check(ten.growthCollected == 10 && !ten.basementUnlocked &&
          ten.missingRequiredItems.size() == 1 &&
          ten.missingRequiredItems[0] == "paper_letter_home",
          "ten growth items without mandatory letter stay locked");
    countOnly.drainEvents();
    const auto finalLetter = countOnly.pickUp(candidate("paper_letter_home", "paper_letter_home", 0, 0, -1));
    check(finalLetter.succeeded() && finalLetter.progress.basementUnlocked,
          "adding mandatory letter unlocks immediately");
    check(count_events(countOnly.drainEvents(), ExplorationEventType::BasementUnlocked) == 1,
          "unlock event fires when second condition becomes true");

    // 地下室声音线索是可选的真相收集，不影响第一章进入条件。
    ExplorationService entryOnly(config);
    const std::string growthIds[] = {
        "photo_childhood", "photo_school_gate", "photo_family_dinner", "photo_old_house",
        "book_picture_book", "book_textbook", "book_father_diary", "book_recipe",
        "paper_drawing", "paper_report_card", "paper_letter_home"
    };
    bool hasUnlockEvent = false;
    for (const auto& id : growthIds)
    {
        const auto r = entryOnly.pickUp(candidate(id, id, 0, 0, -1));
        for (const auto& e : entryOnly.drainEvents())
            if (e.type == ExplorationEventType::BasementUnlocked)
                hasUnlockEvent = true;
        check(r.succeeded(), "entry growth pickup " + id);
    }
    check(entryOnly.progress().basementUnlocked && entryOnly.progress().clueCollected == 0 &&
          hasUnlockEvent, "basement is enterable with zero sound clues collected");
}

void test_persistence(const ExplorationConfig& config)
{
    MemoryExplorationRepository repository;
    {
        ExplorationService service(config, &repository);
        check(service.restoreFromRepository() == RestoreStatus::NoSavedState, "empty repository -> no saved state");
        const auto p1 = service.pickUp(candidate("p1", "photo_childhood", 0, 0, -1));
        check(p1.succeeded(), "pick before save");
        check(service.openItem("photo_childhood").succeeded(), "view before save");
        const auto p2 = service.pickUp(candidate("b1", "book_picture_book", 0, 0, -1));
        check(p2.succeeded(), "second pick before save");
        service.drainEvents();

        const ExplorationSnapshot snap = service.snapshot();
        check(snap.schemaVersion == 1 && snap.entries.size() == 2 &&
              snap.entries[0].itemId == "photo_childhood" && snap.entries[0].viewed &&
              snap.entries[1].itemId == "book_picture_book" && !snap.entries[1].viewed,
              "snapshot stores stable IDs, order and viewed flags");

        // 保存失败：拾取与首次查看都必须回滚。
        repository.setFailSaves(true);
        const auto failedPick2 = service.pickUp(candidate("p3", "paper_drawing", 0, 0, -1));
        check(failedPick2.status == PickupStatus::PersistenceFailed &&
              !service.inventory().contains("paper_drawing") && service.inventory().size() == 2,
              "failed save rolls back pickup");
        check(service.drainEvents().empty(), "failed pickup emits no events");
        const auto failedView = service.openItem("book_picture_book");
        check(failedView.status == ViewStatus::PersistenceFailed &&
              !service.inventory().find("book_picture_book")->viewed,
              "failed save rolls back viewed flag");
        repository.setFailSaves(false);
    }

    ExplorationService restored(config, &repository);
    check(restored.restoreFromRepository() == RestoreStatus::Restored, "snapshot restore succeeds");
    check(restored.inventory().size() == 2 && restored.inventory().contains("photo_childhood") &&
          restored.inventory().find("photo_childhood")->viewed &&
          restored.inventory().find("book_picture_book")->viewed == false,
          "restored inventory matches saved state");
    check(restored.inventory().entries()[0].acquiredSequence == 0 &&
          restored.inventory().entries()[1].acquiredSequence == 1, "restore keeps acquisition order");
    check(restored.drainEvents().empty(), "restore does not replay historical events");
    const auto again = restored.pickUp(candidate("dup", "photo_childhood", 0, 0, -1));
    check(again.status == PickupStatus::AlreadyCollected, "restored items cannot be picked again");

    // 非法快照不能破坏当前内存状态。
    repository.clear();
    ExplorationSnapshot bad;
    bad.schemaVersion = 99;
    repository.save(bad);
    check(restored.restoreFromRepository() == RestoreStatus::InvalidSnapshot &&
          restored.inventory().size() == 2, "unsupported schema rejected without state loss");
    bad.schemaVersion = 1;
    bad.entries = {{"photo_childhood", false}, {"photo_childhood", true}};
    repository.save(bad);
    check(restored.restoreFromRepository() == RestoreStatus::InvalidSnapshot &&
          restored.inventory().size() == 2, "duplicate snapshot entry rejected");
    bad.entries = {{"unknown_item", false}};
    repository.save(bad);
    check(restored.restoreFromRepository() == RestoreStatus::InvalidSnapshot,
          "unknown snapshot item rejected");
    bad.entries.clear();
    for (int i = 0; i < 25; ++i)
        bad.entries.push_back({"photo_childhood", false});
    repository.save(bad);
    check(restored.restoreFromRepository() == RestoreStatus::InvalidSnapshot,
          "oversized snapshot rejected");

    restored.reset();
    check(restored.inventory().size() == 0 && restored.drainEvents().empty(), "reset clears runtime state");

    ThrowingRepository broken;
    ExplorationService offline(config, &broken);
    check(offline.restoreFromRepository() == RestoreStatus::StorageError, "repository load exception mapped");
    const auto failed = offline.pickUp(candidate("p", "photo_childhood", 0, 0, -1));
    check(failed.status == PickupStatus::PersistenceFailed && offline.inventory().size() == 0,
          "repository save exception mapped and rolled back");
    ExplorationService noRepository(config);
    check(noRepository.restoreFromRepository() == RestoreStatus::NoSavedState,
          "no repository -> no saved state");
    check(noRepository.pickUp(candidate("p", "photo_childhood", 0, 0, -1)).succeeded(),
          "no repository still works in memory");
}
} // namespace

int main(int argc, char** argv)
{
    try
    {
        if (argc < 2)
        {
            std::cerr << "usage: exploration_tests <collectibles.json>" << std::endl;
            return 2;
        }
        const ExplorationConfig config = load_config_file(argv[1]);
        test_catalog(argv[1]);
        test_selection_and_hints(config);
        test_pickup_inventory_view(config);
        test_progress_and_unlock(config);
        test_persistence(config);
    }
    catch (const std::exception& e)
    {
        std::cerr << "UNCAUGHT: " << e.what() << std::endl;
        return 2;
    }
    std::cout << "checks=" << gChecks << " failures=" << gFailures << std::endl;
    if (gFailures == 0)
        std::cout << "ALL_PASS" << std::endl;
    return gFailures == 0 ? 0 : 1;
}
