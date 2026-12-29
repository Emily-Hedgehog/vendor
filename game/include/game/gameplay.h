#pragma once
// ============================================================================
//  game/gameplay.h —— 玩法门面（聚合各子系统，仅接口）
//  未来接入引擎时，由 ge::Engine 的事件回调驱动本门面。
//  当前阶段不实现、不接入。
// ============================================================================
#include "story.h"
#include "progress.h"
#include "ghost.h"
#include "endings.h"
#include "ui.h"
#include "save.h"

namespace game {

// 玩法门面接口：把剧情/进度/亡灵/结局/UI/存档聚合到一起
class Gameplay {
public:
    virtual ~Gameplay() = default;

    virtual StoryManager& story() = 0;
    virtual ProgressManager& progress() = 0;
    virtual GhostManager& ghost() = 0;
    virtual EndingManager& endings() = 0;
    virtual UiManager& ui() = 0;
    virtual SaveManager& save() = 0;
};

} // namespace game
