#pragma once
// ============================================================================
//  game/ghost.h —— 亡灵与拍照机制（接口）
//  对应《故事情节》大纲第四节：亡灵不可见、仅拍照可见；会说话/开关灯/开关门；
//  玩家停下时亡灵靠近，距离=0 死亡。
// ============================================================================
#include <string>

namespace game {

// 亡灵状态
struct GhostState {
    float distance = 0.0f; // 与玩家距离；0 = 接触（死亡）
    bool visible = false;  // 仅拍照时可见
};

// 亡灵管理接口
class GhostManager {
public:
    virtual ~GhostManager() = default;

    // 拍照：手电筒照亮 30s，并短暂揭示亡灵位置
    virtual void photo() = 0;

    virtual float distance() const = 0;
    virtual void setDistance(float d) = 0;
    virtual bool visible() const = 0;

    // 每帧更新：玩家停下（playerMoving=false）时亡灵靠近（距离递减）
    virtual void update(bool playerMoving, float dt) = 0;

    // AI 交互
    virtual void talk(const std::string& line) = 0;          // AI 介入聊天
    virtual void toggleLight() = 0;                          // 开灯/关灯
    virtual void toggleDoor(const std::string& doorId) = 0;  // 开门/关门
};

} // namespace game
