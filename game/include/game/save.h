#pragma once
// ============================================================================
//  game/save.h —— 存档/读档/章节状态恢复数据结构（接口）
//  对应《故事情节》大纲第八节。
// ============================================================================
#include "story.h"
#include "progress.h"
#include "endings.h"

#include <string>
#include <vector>

namespace game {

// 单章节状态快照
struct ChapterSnapshot {
    Chapter chapter = Chapter::Prologue;
    ChapterState state = ChapterState::Locked;
};

// 存档数据结构（纯数据，序列化格式由实现决定）
struct SaveData {
    int version = 1;
    Chapter currentChapter = Chapter::Prologue;
    std::vector<ChapterSnapshot> chapters;
    ProgressState progress;                       // 成长资料/声音片段/异常进度
    EndingType pendingEnding = EndingType::None;  // 已触发的结局
    bool rebirthTriggered = false;                // 是否已触发虚假重生
    bool twistTriggered = false;                  // 是否已触发最终反转

    // 亡灵与玩家状态
    float ghostDistance = 0.0f;       // 亡灵距离（0=接触）
    float cameraLightSeconds = 0.0f;  // 拍照手电筒剩余时间（30s）

    // 预留：玩家与场景状态（接口阶段占位，实现时填充）
    // float posX, posY, posZ; float yaw, pitch;
    // bool flashlightOn; std::vector<DoorState> doors;
};

// 存档/读档接口
class SaveManager {
public:
    virtual ~SaveManager() = default;

    virtual bool save(const SaveData& data, const std::string& path) = 0;
    virtual bool load(SaveData& out, const std::string& path) = 0;
    virtual bool exists(const std::string& path) const = 0;
    virtual void remove(const std::string& path) = 0;

    // 章节状态恢复：把存档内容恢复到运行时（章节状态 + 进度 + 亡灵状态）
    virtual void restore(const SaveData& data) = 0;
};

} // namespace game
