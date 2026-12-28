# 探索与物品交互模块（任务一）

这是仓库中的独立功能分支 `feat/exploration-interaction`。模块只新增 `exploration/`
目录，不修改 `gameEngine`、`loader`、`physic`、`json` 等底层文件，也不修改根 CMake。
宿主底层可以完全不同，只需实现/转换成头文件里的少量 DTO 和回调接口。

## 目录

| 路径 | 内容 |
|---|---|
| `include/exploration/exploration_system.h` | 全部对外类型与接口（唯一入口头文件） |
| `src/exploration_system.cpp` | 交互筛选、背包、查看、进度解锁、存档快照、事件 |
| `config/collectibles.json` | 12 件成长资料 + 11 条记忆线索（10 段声音 + 任务四新增挂钟，共 23 件）与地下室解锁规则 |
| `docs/详细设计.md` | 流程图、数据结构、配置表、接口、异常处理、接入步骤 |
| `docs/声音线索补充设计.md` | 依据《故事情节》补充的声景、声音异常与 10 段可收集记忆声片 |
| `tests/exploration_tests.cpp` | 无第三方依赖的单元测试 |
| `CMakeLists.txt` | 模块自己的独立构建脚本 |

## 快速验证

```powershell
cd exploration
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
ctest --test-dir build --output-on-failure
```

不使用 CMake 时（g++）：

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -I include `
    tests/exploration_tests.cpp src/exploration_system.cpp `
    -o exploration_tests.exe
.\exploration_tests.exe config\collectibles.json
```

预期：`checks=175 failures=0`，`ALL_PASS`。

## 最小接入示意（伪代码，位于游戏逻辑层即可）

```cpp
#include <exploration/exploration_system.h>

exploration::MemoryExplorationRepository repo; // 或换成你的文件/数据库实现
exploration::ExplorationService exploration(
    exploration::load_config_file("../../exploration/config/collectibles.json"), &repo);
exploration.restoreFromRepository();

// 每帧：底层负责射线/碰撞，给出候选；本模块只做游戏规则筛选。
std::vector<exploration::InteractionCandidate> candidates = myWorld->nearbyItems(playerPos);
auto target = exploration.selectInteractable({playerPos, cameraForward}, candidates);
if (target)
{
    auto hint = exploration.queryHint(*target); // 显示 hint.text
    if (interactPressed && hint.interactable)
    {
        auto result = exploration.pickUp(*target);
        // 根据 result.status 显示提示；成功时物品已进背包且进度已保存。
    }
}

for (const auto& event : exploration.drainEvents())
    dispatchToUiAudioAndDoor(event); // ItemCollected / ProgressChanged / BasementUnlocked ...
```

更完整的字段、流程图与异常说明见 [详细设计](docs/详细设计.md)。
