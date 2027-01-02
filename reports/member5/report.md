# 成员五 测试报告

- 测试负责人：成员五（游戏整体流程、系统集成与性能测试（组长））
- 执行环境：Windows x64 / MSVC 14.51 / C++17 / CMake 4.3.1 / Node 24.19.0 / Edge 159
- 执行日期：2026-12-31
- 结论：**100 条用例，89 通过，11 阻塞跳过，0 失败**；有效测试代码 **2512 行**（不含空行、注释、第三方库、构建产物）。

## 模块与用例

| 模块 | 测试文件 | 用例 | 通过 | 阻塞 | 失败 | 有效行 |
|---|---|---:|---:|---:|---:|---:|
| 网页 UI（Playwright） | `tests/integration/ui/ui.spec.cjs` | 20 | 20 | 0 | 0 | 818 |
| 剧情流程（Node） | `tests/integration/ui/story.spec.cjs` | 25 | 25 | 0 | 0 | 742 |
| 存档系统 | `tests/integration/test_save_restore.cpp` | 20 | 15 | 5 | 0 | 275 |
| 组件性能 | `tests/integration/test_performance.cpp` | 20 | 14 | 6 | 0 | 329 |
| 系统集成 | `tests/integration/test_system_integration.cpp` | 15 | 15 | 0 | 0 | 348 |
| **合计** |  | **100** | **89** | **11** | **0** | **2512** |

## 实际执行

- CTest 套件：`ctest --test-dir build/windows -C Release -R "^qa_integration_tests$" --output-on-failure` → Passed。
- 可执行文件：`build/windows/tests/integration/Release/qa_integration_tests.exe`。
- 日志：`reports/member5/logs/gtest-member5.log`。
- 另执行 `qa_story_flow`（25/25）与 `qa_ui_playwright`（20/20），日志在本报告 `logs` 目录。
- Test 06/07/18 的初始失败来自测试对可选资料数量、八音盒步骤数和章节标题的误判，已按真实 UI 与 catalog 修正；未修改产品代码。

## 阻塞/待实现用例

以下用例以 `GTEST_SKIP` 标记，未计入“通过”：

- `Performance.BLOCKEDContinuousInputRestartAndLongPlayStability`
- `Performance.BLOCKEDInGameFpsAtTargetResolutions`
- `Performance.BLOCKEDLiveOllamaLatencyAndFallbackTiming`
- `Performance.BLOCKEDResolutionWindowAndHardwareCompatibility`
- `Performance.BLOCKEDThirtyMinuteCpuUsage`
- `Performance.BLOCKEDThirtyMinuteMemorySoak`
- `SaveRestore.BLOCKEDAutosaveManualSlotsAndChapterRestore`
- `SaveRestore.BLOCKEDCorruptFullSaveRecovery`
- `SaveRestore.BLOCKEDFullGameSaveManagerHasNoImplementation`
- `SaveRestore.BLOCKEDFullSaveFileRoundTrip`
- `SaveRestore.BLOCKEDFullSaveVersionCompatibility`

## 缺陷与风险

本套件没有失败用例。跨模块风险与待确认缺陷见 `reports/DEFECTS.md`。

## 使用边界

- 只通过生产代码的公开接口与依赖边界测试桩测试，没有修改引擎、领域模块或第三方库源码。
- `GTEST_SKIP` 表示当前代码没有可自动化入口，不代表功能已经验证通过。
- 本包是可在完整游戏仓库中运行的测试套件，不是独立的游戏发行包。
