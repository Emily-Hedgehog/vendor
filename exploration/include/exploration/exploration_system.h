#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

// 玩家探索与物品交互系统 —— 独立于渲染/物理引擎的领域模块。
//
// 设计约束：
//   * 不依赖 OpenGL、GLFW、Assimp、Jolt 或 gameEngine；
//   * 底层只需要提供“候选交互物”（世界坐标、是否可见/可用）即可接入；
//   * 本模块的方法不是线程安全的，默认由游戏逻辑线程独占调用。
namespace exploration
{
using ItemId = std::string;
using InteractableId = std::string;

struct Vec3
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

enum class ItemCategory
{
    Photo,       // 照片：成长资料
    Book,        // 书籍：成长资料
    Paper,       // 纸张：成长资料
    MemoryClue   // 记忆线索
};

enum class ItemGroup
{
    GrowthMaterial, // 成长资料（Photo / Book / Paper）
    MemoryClue      // 记忆线索
};

enum class Chapter
{
    Memories, // 第一章《回忆》
    Sealed    // 第二章《封存》
};

ItemGroup group_of(ItemCategory category) noexcept;
const char* to_string(ItemCategory category) noexcept;
const char* to_string(ItemGroup group) noexcept;
const char* to_string(Chapter chapter) noexcept;

struct ItemDefinition
{
    ItemId id;
    std::string name;
    ItemCategory category = ItemCategory::Paper;
    Chapter chapter = Chapter::Memories;
    std::string viewText;      // 查看物品时显示的正文/旁白
    std::string pickupPrompt;  // 可交互时显示的提示，例如“拾取「童年的合影」”
    std::string viewAsset;     // 可选的图片/模型资源键，由 UI 适配层解释
    std::string audioCue;      // 可选的声音线索资源键；记忆声片必填，由音频适配层播放
};

struct BasementRule
{
    std::size_t minimumGrowthCollected = 0;
    std::vector<ItemId> requiredItemIds;
};

struct ExplorationConfig
{
    std::size_t inventoryCapacity = 24;
    BasementRule basementRule;
    std::vector<ItemDefinition> items;
};

class ItemCatalog
{
public:
    ItemCatalog() = default;
    explicit ItemCatalog(std::vector<ItemDefinition> items);

    const ItemDefinition* find(const ItemId& id) const noexcept;
    const std::vector<ItemDefinition>& items() const noexcept { return items_; }
    std::size_t size() const noexcept { return items_.size(); }

private:
    std::vector<ItemDefinition> items_;
    std::unordered_map<ItemId, std::size_t> index_;
};

// 配置/存档校验失败时抛出；继承 std::runtime_error 方便宿主统一捕获。
class ExplorationConfigError : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

// 从 JSON 文件读取并校验 collectibles.json。失败抛出 ExplorationConfigError。
ExplorationConfig load_config_file(const std::string& path);
ExplorationConfig parse_config_text(const std::string& jsonText,
                                    const std::string& sourceName = "config");

// ===== 交互候选与判定 =====

struct PlayerView
{
    Vec3 position{};
    Vec3 forward{0.0f, 0.0f, -1.0f}; // 视图朝向；长度可以不为 1
};

// 由场景适配层（Loader / 物理射线 / 自研系统）提供的候选交互物。
// interactableId 标识场景中的物体，itemId 标识它对应哪个可收集物品：
// 多个场景实例可以指向同一个 itemId，但同一个 itemId 全局只能收集一次。
struct InteractionCandidate
{
    InteractableId interactableId;
    ItemId itemId;
    Vec3 position{};
    float maxDistance = 0.0f;     // <=0 使用全局策略
    float maxAngleDegrees = 0.0f; // <=0 使用全局策略
    int priority = 0;             // 数值越大越优先
    bool enabled = true;          // 宿主层判定：物体当前是否可交互
    bool visible = true;          // 宿主层判定：是否在视野内/未被遮挡
};

struct InteractionPolicy
{
    float maxDistance = 2.2f;
    float maxAngleDegrees = 18.0f;
};

enum class InteractionHintCode
{
    None,
    PickupAvailable,
    AlreadyCollected,
    InventoryFull,
    UnknownItem,
    Unavailable
};

struct InteractionHint
{
    InteractionHintCode code = InteractionHintCode::None;
    ItemId itemId;
    bool interactable = false;
    std::string text;
};

// ===== 背包 =====

struct InventoryEntry
{
    ItemId itemId;
    ItemCategory category = ItemCategory::Paper;
    ItemGroup group = ItemGroup::GrowthMaterial;
    std::uint64_t acquiredSequence = 0;
    bool viewed = false;
};

enum class InventoryAddResult
{
    Added,
    AlreadyPresent,
    Full
};

// 唯一收集品背包：每个 itemId 最多一件，按获得顺序保存，可按分类筛选。
class Inventory
{
public:
    explicit Inventory(std::size_t capacity = 0);

    InventoryAddResult add(const ItemDefinition& definition);
    bool contains(const ItemId& itemId) const noexcept;
    const InventoryEntry* find(const ItemId& itemId) const noexcept;
    bool markViewed(const ItemId& itemId) noexcept;

    const std::vector<InventoryEntry>& entries() const noexcept { return entries_; }
    std::vector<const InventoryEntry*> entries_of(ItemGroup group) const;
    std::vector<const InventoryEntry*> entries_of(ItemCategory category) const;
    std::size_t size() const noexcept { return entries_.size(); }
    std::size_t capacity() const noexcept { return capacity_; }
    bool full() const noexcept { return entries_.size() >= capacity_; }

private:
    std::size_t capacity_ = 0;
    std::vector<InventoryEntry> entries_;
    std::unordered_map<ItemId, std::size_t> index_;
    std::uint64_t nextSequence_ = 0;
};

// ===== 进度与持久化 =====

struct ProgressSummary
{
    std::size_t totalItems = 0;
    std::size_t collectedItems = 0;
    std::size_t growthTotal = 0;
    std::size_t growthCollected = 0;
    std::size_t clueTotal = 0;
    std::size_t clueCollected = 0;
    std::array<std::size_t, 4> categoryTotal{};
    std::array<std::size_t, 4> categoryCollected{};
    float completionPercent = 0.0f;

    std::size_t minimumGrowthForBasement = 0;
    std::size_t growthStillNeeded = 0;
    std::vector<ItemId> missingRequiredItems;
    bool basementUnlocked = false;
};

struct InventoryItemState
{
    ItemId itemId;
    bool viewed = false;
};

// 只保存稳定 ID 与查看状态；不保存模型/贴图/音频等资源内容。
struct ExplorationSnapshot
{
    std::uint32_t schemaVersion = 1;
    std::vector<InventoryItemState> entries; // 数组顺序即获得顺序
};

class IExplorationRepository
{
public:
    virtual ~IExplorationRepository() = default;
    virtual std::optional<ExplorationSnapshot> load() = 0;
    virtual bool save(const ExplorationSnapshot& snapshot) = 0;
};

// 默认的内存仓库，宿主可替换为文件/数据库/平台存档实现。
class MemoryExplorationRepository final : public IExplorationRepository
{
public:
    std::optional<ExplorationSnapshot> load() override { return saved_; }
    bool save(const ExplorationSnapshot& snapshot) override;

    void setFailSaves(bool fail) noexcept { failSaves_ = fail; }
    void clear() { saved_.reset(); }

private:
    std::optional<ExplorationSnapshot> saved_;
    bool failSaves_ = false;
};

// ===== 游戏逻辑侧接口 =====

enum class PickupStatus
{
    Success,
    AlreadyCollected,
    UnknownItem,
    Unavailable,
    InventoryFull,
    PersistenceFailed
};

struct PickupResult
{
    PickupStatus status = PickupStatus::UnknownItem;
    ItemId itemId;
    std::string message;
    ProgressSummary progress;
    bool succeeded() const noexcept { return status == PickupStatus::Success; }
};

enum class ViewStatus
{
    Success,
    UnknownItem,
    NotCollected,
    PersistenceFailed
};

struct ItemView
{
    ItemId itemId;
    std::string name;
    ItemCategory category = ItemCategory::Paper;
    ItemGroup group = ItemGroup::GrowthMaterial;
    Chapter chapter = Chapter::Memories;
    std::string text;
    std::string asset;
    std::string audioCue;
    bool firstView = false;
};

struct ViewResult
{
    ViewStatus status = ViewStatus::UnknownItem;
    std::string message;
    std::optional<ItemView> view;
    bool succeeded() const noexcept { return status == ViewStatus::Success; }
};

enum class RestoreStatus
{
    Restored,
    NoSavedState,
    InvalidSnapshot,
    StorageError
};

enum class ExplorationEventType
{
    ItemCollected,
    ItemViewed,
    ProgressChanged,
    BasementUnlocked
};

struct ExplorationEvent
{
    ExplorationEventType type = ExplorationEventType::ProgressChanged;
    ItemId itemId;
    bool firstTime = false;
    ProgressSummary progress;
};

class ExplorationService
{
public:
    explicit ExplorationService(ExplorationConfig config,
                                IExplorationRepository* repository = nullptr);

    const ExplorationConfig& config() const noexcept { return config_; }
    const ItemCatalog& catalog() const noexcept { return catalog_; }
    const Inventory& inventory() const noexcept { return inventory_; }
    InteractionPolicy policy;

    // 交互判定：从宿主提供的候选中过滤失效/已收集/不在距离和视角内的对象，
    // 按 priority 降序、夹角升序、距离升序、interactableId 字典序选择唯一目标。
    std::optional<InteractionCandidate> selectInteractable(
        const PlayerView& view,
        const std::vector<InteractionCandidate>& candidates) const;

    // 查询交互提示（包括已收集、背包已满等状态），不修改任何数据。
    InteractionHint queryHint(const InteractionCandidate& candidate) const;

    // 拾取一个候选物品。成功时原子地更新背包、进度、仓库并产生事件。
    PickupResult pickUp(const InteractionCandidate& candidate);

    // 查看已收集物品；首次查看会标记 viewed，重复查看不重复收集。
    ViewResult openItem(const ItemId& itemId);

    // 当前进度、解锁条件与缺失项；由背包和配置实时推导。
    ProgressSummary progress() const;

    // 存档：导出快照 / 从仓库恢复 / 重置。恢复失败不会破坏当前内存状态。
    ExplorationSnapshot snapshot() const;
    RestoreStatus restoreFromRepository();
    void reset() noexcept;

    // 事件队列：宿主每帧取走并分发给 UI、音频、门锁等系统。
    std::vector<ExplorationEvent> drainEvents();

private:
    void validate_config() const;
    bool persist_snapshot();

    ExplorationConfig config_;
    ItemCatalog catalog_;
    Inventory inventory_;
    IExplorationRepository* repository_ = nullptr;
    std::vector<ExplorationEvent> events_;
};
} // namespace exploration
