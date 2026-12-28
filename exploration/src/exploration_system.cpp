#include "exploration/exploration_system.h"

#include "../../opengltest/include/json.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <set>
#include <sstream>
#include <utility>

namespace exploration
{
namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kEpsilon = 1.0e-6f;
constexpr std::uint32_t kSnapshotSchemaVersion = 1;

std::string default_pickup_prompt(const std::string& name)
{
    return "拾取「" + name + "」";
}

ItemCategory parse_category(const std::string& text)
{
    if (text == "photo") return ItemCategory::Photo;
    if (text == "book") return ItemCategory::Book;
    if (text == "paper") return ItemCategory::Paper;
    if (text == "memory_clue") return ItemCategory::MemoryClue;
    throw ExplorationConfigError("未知物品分类：" + text);
}

Chapter parse_chapter(const std::string& text)
{
    if (text == "memories") return Chapter::Memories;
    if (text == "sealed") return Chapter::Sealed;
    throw ExplorationConfigError("未知章节：" + text);
}

std::string require_string(const Json& object, const std::string& key,
                           const std::string& context)
{
    if (!object.contains(key) || !object[key].isString())
        throw ExplorationConfigError(context + " 缺少字符串字段：" + key);
    return object[key].string();
}

std::string optional_string(const Json& object, const std::string& key,
                            const std::string& fallback,
                            const std::string& context)
{
    if (!object.contains(key) || object[key].isNull())
        return fallback;
    if (!object[key].isString())
        throw ExplorationConfigError(context + " 字段应为字符串：" + key);
    return object[key].string();
}

std::size_t require_size(const Json& object, const std::string& key,
                         const std::string& context)
{
    if (!object.contains(key) || !object[key].isNumber())
        throw ExplorationConfigError(context + " 缺少数值字段：" + key);
    const double value = object[key].number();
    if (!std::isfinite(value) || value < 0.0 ||
        value > static_cast<double>(std::numeric_limits<std::size_t>::max()) ||
        std::floor(value) != value)
    {
        throw ExplorationConfigError(context + " 字段应为非负整数：" + key);
    }
    return static_cast<std::size_t>(value);
}

std::vector<ItemId> require_string_array(const Json& object, const std::string& key,
                                         const std::string& context)
{
    if (!object.contains(key) || !object[key].isArray())
        throw ExplorationConfigError(context + " 缺少数组字段：" + key);
    std::vector<ItemId> result;
    for (const Json& value : object[key].array())
    {
        if (!value.isString())
            throw ExplorationConfigError(context + " 数组元素应为字符串：" + key);
        result.push_back(value.string());
    }
    return result;
}

std::size_t category_index(ItemCategory category) noexcept
{
    return static_cast<std::size_t>(category);
}

Vec3 normalized_or_zero(const Vec3& value) noexcept
{
    const float length = std::sqrt(value.x * value.x + value.y * value.y + value.z * value.z);
    if (length <= kEpsilon)
        return {};
    return {value.x / length, value.y / length, value.z / length};
}
} // namespace

ItemGroup group_of(ItemCategory category) noexcept
{
    return category == ItemCategory::MemoryClue
        ? ItemGroup::MemoryClue
        : ItemGroup::GrowthMaterial;
}

const char* to_string(ItemCategory category) noexcept
{
    switch (category)
    {
    case ItemCategory::Photo: return "photo";
    case ItemCategory::Book: return "book";
    case ItemCategory::Paper: return "paper";
    case ItemCategory::MemoryClue: return "memory_clue";
    }
    return "unknown";
}

const char* to_string(ItemGroup group) noexcept
{
    switch (group)
    {
    case ItemGroup::GrowthMaterial: return "growth_material";
    case ItemGroup::MemoryClue: return "memory_clue";
    }
    return "unknown";
}

const char* to_string(Chapter chapter) noexcept
{
    switch (chapter)
    {
    case Chapter::Memories: return "memories";
    case Chapter::Sealed: return "sealed";
    }
    return "unknown";
}

ItemCatalog::ItemCatalog(std::vector<ItemDefinition> items)
    : items_(std::move(items))
{
    for (std::size_t i = 0; i < items_.size(); ++i)
    {
        const ItemId& id = items_[i].id;
        if (id.empty() || index_.find(id) != index_.end())
            throw ExplorationConfigError("物品 ID 为空或重复：" + id);
        index_.emplace(id, i);
    }
}

const ItemDefinition* ItemCatalog::find(const ItemId& id) const noexcept
{
    const auto it = index_.find(id);
    return it == index_.end() ? nullptr : &items_[it->second];
}

ExplorationConfig parse_config_text(const std::string& jsonText,
                                    const std::string& sourceName)
{
    try
    {
        const Json root = Json::parseText(jsonText, sourceName);
        if (!root.isObject())
            throw ExplorationConfigError("配置根节点必须是对象");

        const std::size_t version = require_size(root, "schemaVersion", "配置");
        if (version != 1)
            throw ExplorationConfigError("不支持的配置 schemaVersion");

        ExplorationConfig config;
        config.inventoryCapacity = require_size(root, "inventoryCapacity", "配置");

        if (!root.contains("basementRule") || !root["basementRule"].isObject())
            throw ExplorationConfigError("缺少 basementRule 对象");
        const Json& rule = root["basementRule"];
        config.basementRule.minimumGrowthCollected =
            require_size(rule, "minimumGrowthCollected", "basementRule");
        config.basementRule.requiredItemIds =
            require_string_array(rule, "requiredItemIds", "basementRule");

        if (!root.contains("items") || !root["items"].isArray())
            throw ExplorationConfigError("缺少 items 数组");

        std::size_t index = 0;
        for (const Json& entry : root["items"].array())
        {
            const std::string context = "items[" + std::to_string(index++) + "]";
            if (!entry.isObject())
                throw ExplorationConfigError(context + " 必须是对象");

            ItemDefinition item;
            item.id = require_string(entry, "id", context);
            item.name = require_string(entry, "name", context);
            item.category = parse_category(require_string(entry, "category", context));
            item.chapter = parse_chapter(require_string(entry, "chapter", context));
            item.viewText = require_string(entry, "viewText", context);
            item.pickupPrompt = optional_string(entry, "pickupPrompt", "", context);
            item.viewAsset = optional_string(entry, "viewAsset", "", context);
            item.audioCue = optional_string(entry, "audioCue", "", context);
            if (item.pickupPrompt.empty())
                item.pickupPrompt = default_pickup_prompt(item.name);
            config.items.push_back(std::move(item));
        }
        // 解析完成后立即做语义校验（重复 ID、不可达门槛、未知必需项等）。
        ExplorationService validator(config);
        (void)validator;
        return config;
    }
    catch (const ExplorationConfigError&)
    {
        throw;
    }
    catch (const std::exception& e)
    {
        throw ExplorationConfigError(std::string("解析配置失败（") + sourceName + "）：" + e.what());
    }
}

ExplorationConfig load_config_file(const std::string& path)
{
    try
    {
        std::ifstream input(std::filesystem::u8path(path), std::ios::binary);
        if (!input)
            throw ExplorationConfigError("无法打开配置文件：" + path);
        std::ostringstream buffer;
        buffer << input.rdbuf();
        return parse_config_text(buffer.str(), path);
    }
    catch (const ExplorationConfigError&)
    {
        throw;
    }
    catch (const std::exception& e)
    {
        throw ExplorationConfigError(std::string("读取配置文件失败（") + path + "）：" + e.what());
    }
}

Inventory::Inventory(std::size_t capacity)
    : capacity_(capacity)
{
}

InventoryAddResult Inventory::add(const ItemDefinition& definition)
{
    if (contains(definition.id))
        return InventoryAddResult::AlreadyPresent;
    if (entries_.size() >= capacity_)
        return InventoryAddResult::Full;

    InventoryEntry entry;
    entry.itemId = definition.id;
    entry.category = definition.category;
    entry.group = group_of(definition.category);
    entry.acquiredSequence = nextSequence_++;
    index_.emplace(entry.itemId, entries_.size());
    entries_.push_back(std::move(entry));
    return InventoryAddResult::Added;
}

bool Inventory::contains(const ItemId& itemId) const noexcept
{
    return index_.find(itemId) != index_.end();
}

const InventoryEntry* Inventory::find(const ItemId& itemId) const noexcept
{
    const auto it = index_.find(itemId);
    return it == index_.end() ? nullptr : &entries_[it->second];
}

bool Inventory::markViewed(const ItemId& itemId) noexcept
{
    const auto it = index_.find(itemId);
    if (it == index_.end())
        return false;
    entries_[it->second].viewed = true;
    return true;
}

std::vector<const InventoryEntry*> Inventory::entries_of(ItemGroup group) const
{
    std::vector<const InventoryEntry*> result;
    for (const auto& entry : entries_)
        if (entry.group == group)
            result.push_back(&entry);
    return result;
}

std::vector<const InventoryEntry*> Inventory::entries_of(ItemCategory category) const
{
    std::vector<const InventoryEntry*> result;
    for (const auto& entry : entries_)
        if (entry.category == category)
            result.push_back(&entry);
    return result;
}

bool MemoryExplorationRepository::save(const ExplorationSnapshot& snapshot)
{
    if (failSaves_)
        return false;
    saved_ = snapshot;
    return true;
}

ExplorationService::ExplorationService(ExplorationConfig config,
                                       IExplorationRepository* repository)
    : config_(std::move(config)),
      inventory_(config_.inventoryCapacity),
      repository_(repository)
{
    validate_config();
    catalog_ = ItemCatalog(config_.items);
}

void ExplorationService::validate_config() const
{
    if (config_.inventoryCapacity == 0)
        throw ExplorationConfigError("inventoryCapacity 必须大于 0");
    if (config_.items.empty())
        throw ExplorationConfigError("items 不能为空");

    std::set<ItemId> ids;
    std::size_t growthTotal = 0;
    for (const auto& item : config_.items)
    {
        if (item.id.empty())
            throw ExplorationConfigError("物品 ID 不能为空");
        if (item.name.empty())
            throw ExplorationConfigError("物品名称不能为空：" + item.id);
        if (item.viewText.empty())
            throw ExplorationConfigError("物品查看文本不能为空：" + item.id);
        if (item.category == ItemCategory::MemoryClue && item.audioCue.empty())
            throw ExplorationConfigError("记忆线索必须配置 audioCue：" + item.id);
        if (!ids.insert(item.id).second)
            throw ExplorationConfigError("物品 ID 重复：" + item.id);
        if (group_of(item.category) == ItemGroup::GrowthMaterial)
            ++growthTotal;
    }

    if (config_.basementRule.minimumGrowthCollected > growthTotal)
        throw ExplorationConfigError("minimumGrowthCollected 超过成长资料总数");

    std::set<ItemId> required;
    for (const auto& id : config_.basementRule.requiredItemIds)
    {
        if (ids.find(id) == ids.end())
            throw ExplorationConfigError("basementRule 引用了未知物品：" + id);
        if (!required.insert(id).second)
            throw ExplorationConfigError("basementRule.requiredItemIds 含重复项：" + id);
    }
}

std::optional<InteractionCandidate> ExplorationService::selectInteractable(
    const PlayerView& view,
    const std::vector<InteractionCandidate>& candidates) const
{
    if (policy.maxDistance <= 0.0f || policy.maxAngleDegrees <= 0.0f ||
        policy.maxAngleDegrees > 180.0f)
        return std::nullopt;

    const Vec3 forward = normalized_or_zero(view.forward);
    if (forward.x == 0.0f && forward.y == 0.0f && forward.z == 0.0f)
        return std::nullopt;

    struct Ranked
    {
        const InteractionCandidate* candidate = nullptr;
        float angle = 0.0f;
        float distance = 0.0f;
    };
    std::optional<Ranked> best;

    for (const InteractionCandidate& candidate : candidates)
    {
        if (!candidate.enabled || !candidate.visible)
            continue;
        const ItemDefinition* definition = catalog_.find(candidate.itemId);
        if (definition == nullptr || inventory_.contains(candidate.itemId))
            continue;

        const float dx = candidate.position.x - view.position.x;
        const float dy = candidate.position.y - view.position.y;
        const float dz = candidate.position.z - view.position.z;
        const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);

        float maxDistance = policy.maxDistance;
        if (candidate.maxDistance > 0.0f)
            maxDistance = std::min(maxDistance, candidate.maxDistance);
        if (distance > maxDistance)
            continue;

        float maxAngle = policy.maxAngleDegrees;
        if (candidate.maxAngleDegrees > 0.0f)
            maxAngle = std::min(maxAngle, candidate.maxAngleDegrees);

        float angle = 0.0f;
        if (distance > kEpsilon)
        {
            const float dot = forward.x * dx / distance +
                              forward.y * dy / distance +
                              forward.z * dz / distance;
            const float threshold = std::cos(maxAngle * kPi / 180.0f);
            if (dot + kEpsilon < threshold)
                continue;
            angle = std::acos(std::clamp(dot, -1.0f, 1.0f)) * 180.0f / kPi;
        }
        // 距离为 0（物体贴在镜头/脚下）时视为正对，交给 priority 决定。

        const Ranked ranked{&candidate, angle, distance};
        bool better = !best.has_value();
        if (!better)
        {
            const InteractionCandidate& current = *best->candidate;
            if (candidate.priority != current.priority)
                better = candidate.priority > current.priority;
            else if (std::abs(angle - best->angle) > kEpsilon)
                better = angle < best->angle;
            else if (std::abs(distance - best->distance) > kEpsilon)
                better = distance < best->distance;
            else
                better = candidate.interactableId < current.interactableId;
        }
        if (better)
            best = ranked;
    }

    if (!best.has_value())
        return std::nullopt;
    return *best->candidate;
}

InteractionHint ExplorationService::queryHint(const InteractionCandidate& candidate) const
{
    InteractionHint hint;
    hint.itemId = candidate.itemId;
    const ItemDefinition* definition = catalog_.find(candidate.itemId);

    if (!candidate.enabled)
    {
        hint.code = InteractionHintCode::Unavailable;
        return hint;
    }
    if (definition == nullptr)
    {
        hint.code = InteractionHintCode::UnknownItem;
        return hint;
    }
    if (inventory_.contains(candidate.itemId))
    {
        hint.code = InteractionHintCode::AlreadyCollected;
        hint.text = "已收集「" + definition->name + "」";
        return hint;
    }
    if (inventory_.full())
    {
        hint.code = InteractionHintCode::InventoryFull;
        hint.text = "背包已满";
        return hint;
    }

    hint.code = InteractionHintCode::PickupAvailable;
    hint.interactable = true;
    hint.text = definition->pickupPrompt.empty()
        ? default_pickup_prompt(definition->name)
        : definition->pickupPrompt;
    return hint;
}

bool ExplorationService::persist_snapshot()
{
    if (repository_ == nullptr)
        return true;
    try
    {
        return repository_->save(snapshot());
    }
    catch (...)
    {
        return false;
    }
}

PickupResult ExplorationService::pickUp(const InteractionCandidate& candidate)
{
    PickupResult result;
    result.itemId = candidate.itemId;
    result.progress = progress();

    const ItemDefinition* definition = catalog_.find(candidate.itemId);
    if (definition == nullptr)
    {
        result.status = PickupStatus::UnknownItem;
        result.message = "未知物品：" + candidate.itemId;
        return result;
    }
    if (!candidate.enabled)
    {
        result.status = PickupStatus::Unavailable;
        result.message = "该物品当前不可拾取";
        return result;
    }
    if (inventory_.contains(candidate.itemId))
    {
        result.status = PickupStatus::AlreadyCollected;
        result.message = "物品已收集，不能重复拾取";
        return result;
    }
    if (inventory_.full())
    {
        result.status = PickupStatus::InventoryFull;
        result.message = "背包已满，无法拾取";
        return result;
    }

    const ProgressSummary before = result.progress;
    const Inventory previousInventory = inventory_;
    const InventoryAddResult added = inventory_.add(*definition);
    if (added != InventoryAddResult::Added)
    {
        // 理论上不会发生：上面已检查重复和容量，保留防御性回滚。
        inventory_ = previousInventory;
        result.status = added == InventoryAddResult::AlreadyPresent
            ? PickupStatus::AlreadyCollected
            : PickupStatus::InventoryFull;
        result.message = added == InventoryAddResult::AlreadyPresent
            ? "物品已收集，不能重复拾取"
            : "背包已满，无法拾取";
        return result;
    }

    if (!persist_snapshot())
    {
        inventory_ = previousInventory;
        result.status = PickupStatus::PersistenceFailed;
        result.message = "保存进度失败，物品未拾取，请重试";
        result.progress = before;
        return result;
    }

    result.status = PickupStatus::Success;
    result.message = "已拾取「" + definition->name + "」";
    result.progress = progress();

    events_.push_back({ExplorationEventType::ItemCollected, definition->id, true, result.progress});
    events_.push_back({ExplorationEventType::ProgressChanged, definition->id, false, result.progress});
    if (!before.basementUnlocked && result.progress.basementUnlocked)
        events_.push_back({ExplorationEventType::BasementUnlocked, definition->id, false, result.progress});
    return result;
}

ViewResult ExplorationService::openItem(const ItemId& itemId)
{
    ViewResult result;
    const ItemDefinition* definition = catalog_.find(itemId);
    if (definition == nullptr)
    {
        result.status = ViewStatus::UnknownItem;
        result.message = "未知物品：" + itemId;
        return result;
    }
    const InventoryEntry* entry = inventory_.find(itemId);
    if (entry == nullptr)
    {
        result.status = ViewStatus::NotCollected;
        result.message = "尚未收集该物品，无法查看";
        return result;
    }

    const bool firstView = !entry->viewed;
    if (firstView)
    {
        const Inventory previousInventory = inventory_;
        inventory_.markViewed(itemId);
        if (!persist_snapshot())
        {
            inventory_ = previousInventory;
            result.status = ViewStatus::PersistenceFailed;
            result.message = "保存查看状态失败，请重试";
            return result;
        }
    }

    ItemView view;
    view.itemId = definition->id;
    view.name = definition->name;
    view.category = definition->category;
    view.group = group_of(definition->category);
    view.chapter = definition->chapter;
    view.text = definition->viewText;
    view.asset = definition->viewAsset;
    view.audioCue = definition->audioCue;
    view.firstView = firstView;

    result.status = ViewStatus::Success;
    result.message = "查看「" + definition->name + "」";
    result.view = std::move(view);
    events_.push_back({ExplorationEventType::ItemViewed, itemId, firstView, progress()});
    return result;
}

ProgressSummary ExplorationService::progress() const
{
    ProgressSummary summary;
    summary.totalItems = catalog_.size();
    summary.collectedItems = inventory_.size();
    summary.minimumGrowthForBasement = config_.basementRule.minimumGrowthCollected;

    for (const auto& item : config_.items)
    {
        const std::size_t index = category_index(item.category);
        ++summary.categoryTotal[index];
        if (group_of(item.category) == ItemGroup::GrowthMaterial)
            ++summary.growthTotal;
        else
            ++summary.clueTotal;
    }
    for (const auto& entry : inventory_.entries())
    {
        const std::size_t index = category_index(entry.category);
        ++summary.categoryCollected[index];
        if (entry.group == ItemGroup::GrowthMaterial)
            ++summary.growthCollected;
        else
            ++summary.clueCollected;
    }

    summary.completionPercent = summary.totalItems == 0
        ? 0.0f
        : static_cast<float>(summary.collectedItems) * 100.0f /
          static_cast<float>(summary.totalItems);
    summary.growthStillNeeded =
        summary.minimumGrowthForBasement > summary.growthCollected
            ? summary.minimumGrowthForBasement - summary.growthCollected
            : 0;
    for (const auto& id : config_.basementRule.requiredItemIds)
    {
        if (!inventory_.contains(id))
            summary.missingRequiredItems.push_back(id);
    }
    summary.basementUnlocked =
        summary.growthStillNeeded == 0 && summary.missingRequiredItems.empty();
    return summary;
}

ExplorationSnapshot ExplorationService::snapshot() const
{
    ExplorationSnapshot snapshot;
    snapshot.schemaVersion = kSnapshotSchemaVersion;
    for (const auto& entry : inventory_.entries())
        snapshot.entries.push_back({entry.itemId, entry.viewed});
    return snapshot;
}

RestoreStatus ExplorationService::restoreFromRepository()
{
    if (repository_ == nullptr)
        return RestoreStatus::NoSavedState;

    std::optional<ExplorationSnapshot> saved;
    try
    {
        saved = repository_->load();
    }
    catch (...)
    {
        return RestoreStatus::StorageError;
    }
    if (!saved.has_value())
        return RestoreStatus::NoSavedState;

    const ExplorationSnapshot& snapshot = *saved;
    if (snapshot.schemaVersion != kSnapshotSchemaVersion)
        return RestoreStatus::InvalidSnapshot;
    if (snapshot.entries.size() > config_.inventoryCapacity)
        return RestoreStatus::InvalidSnapshot;

    Inventory restored(config_.inventoryCapacity);
    std::set<ItemId> seen;
    for (const auto& state : snapshot.entries)
    {
        const ItemDefinition* definition = catalog_.find(state.itemId);
        if (definition == nullptr || !seen.insert(state.itemId).second)
            return RestoreStatus::InvalidSnapshot;
        if (restored.add(*definition) != InventoryAddResult::Added)
            return RestoreStatus::InvalidSnapshot;
        if (state.viewed)
            restored.markViewed(state.itemId);
    }

    inventory_ = std::move(restored);
    events_.clear();
    return RestoreStatus::Restored;
}

void ExplorationService::reset() noexcept
{
    inventory_ = Inventory(config_.inventoryCapacity);
    events_.clear();
}

std::vector<ExplorationEvent> ExplorationService::drainEvents()
{
    std::vector<ExplorationEvent> result;
    result.swap(events_);
    return result;
}
} // namespace exploration
