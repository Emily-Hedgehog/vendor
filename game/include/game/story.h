#pragma once
// ============================================================================
//  game/story.h —— 章节与剧情流程（接口）
//  对应《故事情节》大纲：引子 + 回忆/封存/重生/天堂?地狱? 四章。
//  当前阶段只保留接口，不实现、不接入引擎。
// ============================================================================
#include <string>
#include <vector>

namespace game {

// 章节
enum class Chapter : int {
    Prologue = 0,  // 引子
    Memory,        // 第一章 · 回忆（一楼）
    Sealed,        // 第二章 · 封存（地下室）
    Rebirth,       // 第三章 · 重生
    HeavenOrHell,  // 第四章 · 天堂？地狱？
    Count
};

// 章节状态
enum class ChapterState { Locked, Active, Completed, Failed };

// 条件类型：章节进入/完成/失败条件的原子项
enum class ConditionType {
    CollectGrowthMaterials,  // 已收集成长资料数量 >= value
    CollectVoiceFragments,   // 已收集声音片段数量 >= value
    SolveAnomaly,            // 已处理异常数量 >= value
    ReachTrigger,            // 到达触发点（进入地下室/逃出/打通木板）
    OpenDoor,                // 打开指定门（target = 门 id）
    GhostContact,            // 亡灵接触（距离=0，失败条件）
    AllConditions,           // 逻辑与：所有子条件满足
    AnyCondition,            // 逻辑或：任一子条件满足
};

// 单个条件（可嵌套组合）
struct Condition {
    ConditionType type = ConditionType::AllConditions;
    int value = 0;                 // 数量阈值（收集/处理类）
    std::string target;            // 目标 id（触发点/门）
    std::vector<Condition> sub;    // 组合子条件（All/Any 时使用）
};

// 章节定义：标题、简介、进入/完成/失败条件
struct ChapterDef {
    Chapter id = Chapter::Prologue;
    std::string title;               // 章节标题
    std::string brief;               // 剧情简介
    std::vector<Condition> enter;    // 进入条件
    std::vector<Condition> complete; // 完成条件
    std::vector<Condition> fail;     // 失败条件（通常含 GhostContact）
};

// 剧情流程管理器接口
class StoryManager {
public:
    virtual ~StoryManager() = default;

    // 装载章节定义（一次性，游戏初始化时调用）
    virtual void load(const std::vector<ChapterDef>& defs) = 0;

    virtual Chapter currentChapter() const = 0;
    virtual ChapterState state(Chapter c) const = 0;

    // 尝试进入章节：校验 enter 条件，成功则把章节置为 Active
    virtual bool tryEnter(Chapter c) = 0;

    // 每帧推进：检查当前章节的 complete / fail 条件
    virtual void update() = 0;

    // 上报游戏事件，驱动条件判定（拾取/处理异常/到达/亡灵接触等）
    virtual void onEvent(ConditionType type, const std::string& target, int value = 1) = 0;
};

} // namespace game
