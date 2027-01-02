# 旧宅项目测试阶段总报告

## 结论

五名成员共完成 **500 条自动化用例**，实测 **11336 行有效测试代码**（另有公共测试工具 52 行，合计 11388 行）。实际执行结果：**466 通过、34 阻塞跳过、0 失败**；CTest 注册的 7 个测试入口全部通过。

有效行统计排除空行、注释、`third_party/googletest`、其他第三方库、`node_modules` 与构建产物；统计脚本为 `tools/qa_metrics.py`，原始结果见 `reports/qa_metrics.json`。

## 规模与结果

| 成员 | 任务 | 用例 | 通过 | 阻塞 | 失败 | 有效行 |
|---|---|---:|---:|---:|---:|---:|
| 成员一 | 玩家操作与物品交互功能测试 | 100 | 91 | 9 | 0 | 1916 |
| 成员二 | 拍照显灵与动态照明系统测试 | 100 | 86 | 14 | 0 | 2377 |
| 成员三 | 亡灵行为与 AI 智能对话系统测试（测试负责人） | 100 | 100 | 0 | 0 | 2213 |
| 成员四 | 地下室异常事件与解谜流程测试 | 100 | 100 | 0 | 0 | 2318 |
| 成员五 | 游戏整体流程、系统集成与性能测试（组长） | 100 | 89 | 11 | 0 | 2512 |
| **合计** |  | **500** | **466** | **34** | **0** | **11336** |

## 执行与复核

构建：
```powershell
cmake --preset windows -DCMAKE_SUPPRESS_REGENERATION=ON
cmake --build build/windows --config Release --target qa_player_tests qa_rendering_tests qa_haunt_ai_tests qa_basement_tests qa_integration_tests
```

测试：
```powershell
ctest --test-dir build/windows -C Release -R "^qa_" --output-on-failure
```

CTest 结果：`qa_player_tests`、`qa_rendering_tests`、`qa_haunt_ai_tests`、`qa_basement_tests`、`qa_integration_tests`、`qa_story_flow`、`qa_ui_playwright` 全部 Passed（7/7，总耗时约 25 秒）。

## 覆盖说明

- **成员一**：`playerCamera` 移动/视角/房间分类、交互距离与角度、拾取、背包装备/筛选、地下层解锁进度与探索快照。物理碰撞、跳跃、冲刺和真实开关门仅有阻塞用例。
- **成员二**：拍照事件链（非像素抓拍）、亡灵显隐逻辑、灯光/门状态效果、相机、材质与纹理缓存。真实 30 秒照明、图像捕获、GPU 遮挡与着色器/模型/帧缓冲渲染未验证。
- **成员三**：亡灵状态机、路径与门约束、死亡/重试/结局条件、AI 独白时序/去重/剧透限制、Ollama/远程模型配置和异常降级。全部 100 条可执行并通过；未连接真实 Ollama 服务。
- **成员四**：11 个异常的事件/触发/奖励、真实修复控制器、声音记忆播放、解谜规则与配置校验。全部 100 条可执行并通过。
- **成员五**：Web 原型 20 条 Edge/Playwright UI、25 条 Node 剧情状态机、探索快照持久化、组件性能/压力、跨模块完整流程。完整游戏的存读档、帧率/CPU/内存、30 分钟稳定性属于阻塞项。

## 验收对照

| 要求 | 结果 |
|---|---|
| 每人约 100 条自动化用例 | 每人 100 条，共 500 条 |
| 合计不少于 85 条 | 500 条 |
| 测试净代码约 10,000 行 | 实测 11,336 行（不含公共工具） |
| 使用 GoogleTest / CTest | 5 个 GoogleTest 可执行文件，7 个 CTest 入口 |
| 使用 Playwright 测网页 UI | Edge 159 + Playwright Core 1.55.0，20 条 |
| 不修改底层，仅公开接口/模拟对象 | 产品源码零修改；只修改根 CMake 接线并新增测试 |
| 未实现功能不得虚构通过 | 34 条明确 `GTEST_SKIP` 并以 BLOCKED 命名 |
| 发现严重缺陷有明确处理结果 | 无失败用例；2 项 P2 风险/待确认项见缺陷报告 |

## 阻塞与缺陷

- 阻塞用例共 34 条：成员一 9、成员二 14、成员三 0、成员四 0、成员五 11。逐条名称见各成员报告；阻塞原因均为真实引擎/硬件/长时运行入口不可用或未实现。
- 缺陷/风险：见 `reports/DEFECTS.md`。
- 测试代码与报告已分五个压缩包交付，路径在 `dist/`。
