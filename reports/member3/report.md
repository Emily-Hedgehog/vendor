# 成员三 测试报告

- 测试负责人：成员三（亡灵行为与 AI 智能对话系统测试（测试负责人））
- 执行环境：Windows x64 / MSVC 14.51 / C++17 / CMake 4.3.1 / Node 24.19.0 / Edge 159
- 执行日期：2026-12-31
- 结论：**100 条用例，100 通过，0 阻塞跳过，0 失败**；有效测试代码 **2213 行**（不含空行、注释、第三方库、构建产物）。

## 模块与用例

| 模块 | 测试文件 | 用例 | 通过 | 阻塞 | 失败 | 有效行 |
|---|---|---:|---:|---:|---:|---:|
| 亡灵状态机 | `tests/haunt_ai/test_ghost_state.cpp` | 20 | 20 | 0 | 0 | 564 |
| 亡灵寻路/路径 | `tests/haunt_ai/test_ghost_route.cpp` | 20 | 20 | 0 | 0 | 488 |
| 死亡判定 | `tests/haunt_ai/test_death_flow.cpp` | 20 | 20 | 0 | 0 | 530 |
| AI 动态独白 | `tests/haunt_ai/test_monologue.cpp` | 20 | 20 | 0 | 0 | 302 |
| 语言模块与降级 | `tests/haunt_ai/test_language_fallback.cpp` | 20 | 20 | 0 | 0 | 329 |
| **合计** |  | **100** | **100** | **0** | **0** | **2213** |

## 实际执行

- CTest 套件：`ctest --test-dir build/windows -C Release -R "^qa_haunt_ai_tests$" --output-on-failure` → Passed。
- 可执行文件：`build/windows/tests/haunt_ai/Release/qa_haunt_ai_tests.exe`。
- 日志：`reports/member3/logs/gtest-member3.log`。

## 阻塞/待实现用例

无。

## 缺陷与风险

本套件没有失败用例。跨模块风险与待确认缺陷见 `reports/DEFECTS.md`。

## 使用边界

- 只通过生产代码的公开接口与依赖边界测试桩测试，没有修改引擎、领域模块或第三方库源码。
- `GTEST_SKIP` 表示当前代码没有可自动化入口，不代表功能已经验证通过。
- 本包是可在完整游戏仓库中运行的测试套件，不是独立的游戏发行包。
