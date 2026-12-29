#pragma once
// ============================================================================
//  game/ui.h —— 主菜单/暂停菜单/任务提示/结局界面（接口）
//  对应设计文档第六节。
// ============================================================================
#include "endings.h"

#include <string>

namespace game {

// 屏幕状态
enum class Screen { None, MainMenu, Game, Pause, TaskHint, Ending };

// 任务提示
struct TaskHint {
    std::string title;
    std::string text;
};

// UI 管理接口
class UiManager {
public:
    virtual ~UiManager() = default;

    virtual void showMainMenu() = 0;
    virtual void showPause() = 0;
    virtual void resume() = 0;
    virtual void showTaskHint(const TaskHint& hint) = 0;
    virtual void hideTaskHint() = 0;
    virtual void showEnding(EndingType type, const std::string& title,
                            const std::string& text) = 0;
    virtual Screen current() const = 0;
};

} // namespace game
