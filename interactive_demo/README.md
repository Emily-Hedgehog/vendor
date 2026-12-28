# 独立可视化演示（任务一 + 任务四）

不修改游戏引擎，用仓库已有 GLFW / OpenGL / Dear ImGui 做一个桌面交互窗口，直接驱动
`exploration::ExplorationService` 与 `basement::BasementAnomalySystem`。

## 运行

已编译版本：

```powershell
.\interactive_demo\bin\Release\interactive_demo.exe
```

或双击该 exe。需要 Windows 的 `C:/Windows/Fonts/msyh.ttc`（微软雅黑）。

## 可以操作什么

- 第一章：点击一楼旧物出现交互提示 → 确认拾取 → 进入背包 → 点击查看正文；顶部进度条与分类页签实时更新。也可以点“演示：自动拾取直到解锁地下室”。
- 第二章：解锁后点击“第二章 · 封存”进入地下室；左侧 11 个异常按未触发/异常中/已解决显示，右侧按提示操作对象并点击对应按钮/输入号码/拖动时钟或频率滑块。
- 解决异常会通过探索模块回收对应记忆声片，背包记忆线索页签出现新条目，`audioCue` 在界面用“模拟声波”展示（本演示未接实际音频文件）。
- 11 个异常全部解决会出现“逃出地下室”按钮，点击显示第三章提示。顶部“重置演示”可重新开始。

## 重新编译

```powershell
cmake -S interactive_demo -B build/interactive-demo -G "Visual Studio 18 2026" -A x64
cmake --build build/interactive-demo --config Release --parallel 1
```

依赖均为仓库自带源码，不链接 `gameEngine` / `loader` / `physic`。演示只做逻辑可视化和界面声波模拟，未接入真实场景模型、物理或声音播放。
