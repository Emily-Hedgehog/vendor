# 成员四 测试报告

- 测试负责人：成员四（地下室异常事件与解谜流程测试）
- 执行环境：Windows x64 / MSVC 14.51 / C++17 / CMake 4.3.1 / Node 24.19.0 / Edge 159
- 执行日期：2026-12-31
- 结论：**100 条用例，100 通过，0 阻塞跳过，0 失败**；有效测试代码 **2318 行**（不含空行、注释、第三方库、构建产物）。

## 模块与用例

| 模块 | 测试文件 | 用例 | 通过 | 阻塞 | 失败 | 有效行 |
|---|---|---:|---:|---:|---:|---:|
| 异常物品/事件 | `tests/basement/test_anomaly_events.cpp` | 20 | 20 | 0 | 0 | 331 |
| 修复机制 | `tests/basement/test_repair_flow.cpp` | 20 | 20 | 0 | 0 | 415 |
| 声音记忆 | `tests/basement/test_sound_memory.cpp` | 20 | 20 | 0 | 0 | 292 |
| 解谜依赖 | `tests/basement/test_puzzle_rules.cpp` | 20 | 20 | 0 | 0 | 564 |
| 线索编辑器配置校验 | `tests/basement/test_config_editor.cpp` | 20 | 20 | 0 | 0 | 716 |
| **合计** |  | **100** | **100** | **0** | **0** | **2318** |

## 实际执行

- CTest 套件：`ctest --test-dir build/windows -C Release -R "^qa_basement_tests$" --output-on-failure` → Passed。
- 可执行文件：`build/windows/tests/basement/Release/qa_basement_tests.exe`。
- 日志：`reports/member4/logs/gtest-member4.log`。

## 阻塞/待实现用例

无。

## 缺陷与风险

本套件没有失败用例。跨模块风险与待确认缺陷见 `reports/DEFECTS.md`。

## 使用边界

- 只通过生产代码的公开接口与依赖边界测试桩测试，没有修改引擎、领域模块或第三方库源码。
- `GTEST_SKIP` 表示当前代码没有可自动化入口，不代表功能已经验证通过。
- 本包是可在完整游戏仓库中运行的测试套件，不是独立的游戏发行包。
