#pragma once

#include "exploration/exploration_system.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// 任务四：地下室异常事件与解谜系统。
//
// 本模块位于独立分支 feat/basement-anomaly-puzzle，只新增 basement/ 目录；
// 不修改渲染、物理、交互等底层引擎。它通过 exploration::ExplorationService
// 回收记忆线索，通过纯数据 Action 接收宿主对异常物体的操作结果。
namespace basement
{
using AnomalyId = std::string;
using StepId = std::string;

enum class AnomalyCategory
{
    Electrical,         // 电闸/电路
    ObjectDisplacement, // 家具/物体位移
    Communication,      // 电话/通信
    AccessLock,         // 门锁/密码
    MediaPlayback,      // 收音机/录音机/八音盒
    PhotoEvidence,      // 照片变化/拍照
    Timepiece,          // 时钟/时间
    Environmental       // 管道/环境异响
};

const char* to_string(AnomalyCategory category) noexcept;

// 宿主适配层把具体交互归一化为这些动作。模块只验证规则，不直接操作场景物体。
enum class PuzzleActionType
{
    CollectPart,     // 找到/拾取部件，key=部件ID
    InstallPart,     // 安装/使用部件，key=部件ID
    PlaceObject,     // 将某个家具/物体放到正确位置，key=物体ID
    DialNumber,      // 拨号，key=数字串（比较时忽略空格和连字符）
    CollectFragment, // 收集密码碎片，key=碎片ID
    UnlockCode,      // 提交密码，key=数字串
    TuneFrequency,   // 调收音机频率，value=MHz，tolerance=容差，key=设备ID
    TakePhoto,       // 对指定异常物体拍照，key=目标ID
    SetClock,        // 把钟拨到指定时刻，value=从00:00起分钟数，key=时钟ID
    WindCrank,       // 用发条钥匙上弦，key=部件ID
    CaptureSound,    // 在声源处封存声音，key=声源ID
    InsertTape       // 放入磁带，key=磁带ID
};

const char* to_string(PuzzleActionType type) noexcept;

struct PuzzleStepDefinition
{
    StepId id;
    PuzzleActionType action = PuzzleActionType::CollectPart;
    std::string key;          // 字符串载荷；数值动作时表示操作对象
    double value = 0.0;       // TuneFrequency / SetClock 的目标值
    double tolerance = 0.0;   // 数值比较容差；非数值动作忽略
    std::vector<StepId> prerequisites; // 同一异常内必须先完成的步骤
    std::string hint;         // 该步骤可执行时的引导提示
};

struct TriggerRule
{
    // 需要先解决的其他异常；空表示没有前置异常。
    std::vector<AnomalyId> requiredCompleted;
    // 额外要求：任意已解决异常数量达到该值。与 requiredCompleted 是 AND。
    std::size_t minimumResolvedAnomalies = 0;
};

struct AnomalyDefinition
{
    AnomalyId id;
    std::string name;
    AnomalyCategory category = AnomalyCategory::Environmental;
    std::string description;   // 异常见到/听到的表现
    TriggerRule trigger;
    std::vector<PuzzleStepDefinition> steps;
    exploration::ItemId rewardItemId; // 完成后由探索模块回收的记忆线索 ID
};

struct BasementConfig
{
    std::uint32_t schemaVersion = 1;
    std::vector<AnomalyDefinition> anomalies;
    // 地下室任务完成需要解决的全部异常；逃离以任务完成为前提。
    std::vector<AnomalyId> taskRequiredAnomalies;
};

class BasementConfigError : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

BasementConfig load_basement_config_file(const std::string& path);
BasementConfig parse_basement_config_text(const std::string& jsonText,
                                           const std::string& sourceName = "basement-config");

enum class AnomalyStatus
{
    Locked,   // 前置条件未满足，尚未成为可处理异常
    Active,   // 已触发，等待解谜
    Resolved  // 已完成且记忆线索已成功回收，永不重复触发
};

const char* to_string(AnomalyStatus status) noexcept;

struct AnomalyRuntimeState
{
    AnomalyId id;
    AnomalyStatus status = AnomalyStatus::Locked;
    std::vector<StepId> completedSteps; // 按完成顺序
    std::size_t failedAttempts = 0;     // 仅用于统计/调试，不限制重试次数
};

struct PuzzleAction
{
    AnomalyId anomalyId;
    PuzzleActionType type = PuzzleActionType::CollectPart;
    std::string key;
    double value = 0.0;
};

enum class ActionStatus
{
    StepCompleted,
    AnomalyResolved,
    WrongAction,
    PrerequisiteMissing,
    AlreadyCompletedStep,
    AlreadyResolved,
    UnknownAnomaly,
    NotActive,
    NotEntered,
    RewardInventoryFull,
    RewardPersistenceFailed
};

struct ActionResult
{
    ActionStatus status = ActionStatus::NotEntered;
    AnomalyId anomalyId;
    StepId stepId;
    std::string message;
    std::string nextHint;

    bool progressed() const noexcept
    {
        return status == ActionStatus::StepCompleted ||
               status == ActionStatus::AnomalyResolved;
    }
    bool resolved() const noexcept { return status == ActionStatus::AnomalyResolved; }
};

enum class BasementEventType
{
    Entered,
    AnomalyActivated,
    StepCompleted,
    AnomalyResolved,
    TaskCompleted,
    EscapeUnlocked,
    Escaped
};

struct BasementEvent
{
    BasementEventType type = BasementEventType::Entered;
    AnomalyId anomalyId;
    StepId stepId;
    std::string message;
};

enum class EscapeStatus
{
    Success,
    AlreadyEscaped,
    NotEntered,
    TaskIncomplete,
    NotAtExitZone
};

struct EscapeOutcome
{
    EscapeStatus status = EscapeStatus::NotEntered;
    std::string message;
    bool succeeded() const noexcept { return status == EscapeStatus::Success; }
};

class BasementAnomalySystem
{
public:
    BasementAnomalySystem(BasementConfig config,
                          exploration::ExplorationService& exploration);

    const BasementConfig& config() const noexcept { return config_; }
    const AnomalyDefinition* definition(const AnomalyId& id) const noexcept;
    const AnomalyRuntimeState* state(const AnomalyId& id) const noexcept;

    // 进入地下室：激活所有无前置依赖的初始异常；重复调用幂等。
    void enterBasement();
    bool entered() const noexcept { return entered_; }

    // 归一化谜题动作：校验状态、动作匹配、步骤前置条件，并在完成时回收奖励。
    ActionResult perform(const PuzzleAction& action);

    // 如果谜题已完成但上次存档失败/背包满导致奖励未领取，可再次尝试回收。
    ActionResult retryReward(const AnomalyId& anomalyId);

    // 当前异常可执行步骤的提示；已解决/未触发也有对应说明。
    std::string currentHint(const AnomalyId& anomalyId) const;

    std::vector<AnomalyId> activeAnomalies() const;
    std::vector<AnomalyRuntimeState> states() const;
    std::size_t resolvedCount() const noexcept;
    bool taskComplete() const noexcept;
    bool escapeUnlocked() const noexcept { return taskComplete() && entered_; }
    bool escaped() const noexcept { return escaped_; }

    // 任务完成后到达出口区域调用；不满足条件时给出明确原因，不破坏进度。
    EscapeOutcome attemptEscape(bool atExitZone);

    std::vector<BasementEvent> drainEvents();
    void reset() noexcept;

private:
    void validate_config() const;
    void activateEligible();
    ActionResult finishReward(const AnomalyDefinition& definition, AnomalyRuntimeState& state);
    bool allStepsCompleted(const AnomalyDefinition& definition,
                           const AnomalyRuntimeState& state) const noexcept;
    std::string hintFor(const AnomalyDefinition& definition,
                        const AnomalyRuntimeState& state) const;
    bool stepCompleted(const AnomalyRuntimeState& state, const StepId& id) const noexcept;

    BasementConfig config_;
    exploration::ExplorationService* exploration_ = nullptr;
    std::vector<AnomalyDefinition> definitions_;
    std::vector<AnomalyRuntimeState> states_;
    std::unordered_map<AnomalyId, std::size_t> index_;
    std::unordered_set<std::string> usedRewards_;
    std::vector<BasementEvent> events_;
    bool entered_ = false;
    bool escaped_ = false;
};
} // namespace basement
