# 成员一 测试报告

- 测试负责人：成员一（玩家操作与物品交互功能测试）
- 执行环境：Windows x64 / MSVC 14.51 / C++17 / CMake 4.3.1 / Node 24.19.0 / Edge 159
- 执行日期：2026-12-31
- 结论：**100 条用例，91 通过，9 阻塞跳过，0 失败**；有效测试代码 **1916 行**（不含空行、注释、第三方库、构建产物）。

## 模块与用例

| 模块 | 测试文件 | 用例 | 通过 | 阻塞 | 失败 | 有效行 |
|---|---|---:|---:|---:|---:|---:|
| 玩家移动 | `tests/player/test_player_controls.cpp` | 20 | 18 | 2 | 0 | 319 |
| 碰撞检测（交互边界） | `tests/player/test_interaction_bounds.cpp` | 20 | 16 | 4 | 0 | 342 |
| 物品拾取 | `tests/player/test_pickup.cpp` | 20 | 20 | 0 | 0 | 403 |
| 背包管理 | `tests/player/test_inventory.cpp` | 20 | 20 | 0 | 0 | 375 |
| 门禁/解锁进度 | `tests/player/test_access_progress.cpp` | 20 | 17 | 3 | 0 | 477 |
| **合计** |  | **100** | **91** | **9** | **0** | **1916** |

## 实际执行

- CTest 套件：`ctest --test-dir build/windows -C Release -R "^qa_player_tests$" --output-on-failure` → Passed。
- 可执行文件：`build/windows/tests/player/Release/qa_player_tests.exe`。
- 日志：`reports/member1/logs/gtest-member1.log`。

## 阻塞/待实现用例

以下用例以 `GTEST_SKIP` 标记，未计入“通过”：

- `AccessProgressTest.BLOCKED_DoorClosingIsEngineOnlyAndNotExercised`
- `AccessProgressTest.BLOCKED_DoorOpeningIsEngineOnlyAndNotExercised`
- `AccessProgressTest.BLOCKED_RestrictedDoorToggleIsEngineOnlyAndNotExercised`
- `InteractionBoundsTest.BLOCKED_FastMovementTunnelingIsNotExposedByInteractionTargeting`
- `InteractionBoundsTest.BLOCKED_FurnitureCollisionIsNotExposedByInteractionTargeting`
- `InteractionBoundsTest.BLOCKED_StairTraversalIsNotExposedByInteractionTargeting`
- `InteractionBoundsTest.BLOCKED_WallCollisionIsNotExposedByInteractionTargeting`
- `PlayerControlsTest.BLOCKED_JumpRequestedButNoJumpApiExists`
- `PlayerControlsTest.BLOCKED_SprintRequestedButNoSprintApiExists`

## 缺陷与风险

本套件没有失败用例。跨模块风险与待确认缺陷见 `reports/DEFECTS.md`。

## 使用边界

- 只通过生产代码的公开接口与依赖边界测试桩测试，没有修改引擎、领域模块或第三方库源码。
- `GTEST_SKIP` 表示当前代码没有可自动化入口，不代表功能已经验证通过。
- 本包是可在完整游戏仓库中运行的测试套件，不是独立的游戏发行包。
