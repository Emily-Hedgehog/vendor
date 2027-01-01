# Vendor · 公寓场景引擎与物体调试器

[![Windows 构建](https://github.com/Emily-Hedgehog/vendor/actions/workflows/windows.yml/badge.svg)](https://github.com/Emily-Hedgehog/vendor/actions/workflows/windows.yml)

Windows x64 下的 C++17 / OpenGL 3.3 项目。用引擎体验场景交互，用调试器定位物体、调整变换并导出矩阵。两者可以独立运行。

## 第一次运行

安装 Git 和 Visual Studio 2022 或 2026（也可用 Build Tools）。在安装器中勾选“使用 C++ 的桌面开发”，包含 MSVC x64、Windows SDK 和 C++ CMake 工具。需要支持 OpenGL 3.3 的显卡驱动，调试器还需要 Windows 微软雅黑字体。剧情界面需要 Microsoft Edge WebView2 运行时。首次配置会从 NuGet 获取并校验 WebView2 SDK，之后本机可离线启动。

获得仓库权限后，在 PowerShell 中运行以下命令。

```powershell
git clone https://github.com/Emily-Hedgehog/vendor.git
cd vendor
.\build.cmd release test
.\启动引擎.cmd
```

仓库只跟踪源码和运行资源。首次双击启动脚本也会自动编译。修改 C++ 后请退出正在运行的程序，执行 `.\build.cmd release` 再重启。脚本优先选择最新的可用工具链。

## 操作

**旧宅** 双击 `启动引擎.cmd` 打开主菜单。点“开始游戏”并接受邀请后进入 3D 老宅。前两章在场景里游玩，完成地下室任务并按 T 离开后切换到第三、四章剧情界面。使用 `启动引擎.cmd --direct` 可以跳过剧情直接进入场景。

3D 场景按 P 打开暂停菜单，可查看物品、保存、读档或返回主菜单。读档从入口恢复收集和修复进度，场景中已收集的模型可能再次可见，不会重复计数。自动和手动槽存放在本机 WebView2 用户目录，支持导入导出 JSON。单独打开 gameplay/story/index.html 仍可体验网页原型，存档独立。

**场景** 启动时面向入口。按 **F**，等门打开后按 **W** 进入。按 **Esc** 退出并释放鼠标。

| 按键 | 操作 |
| --- | --- |
| WASD、鼠标、滚轮 | 走路、转向、调节视野 |
| 左或右 Shift + WASD | 按住 Shift 跑步，松开恢复走路 |
| 空格 | 在地面上按一次跳跃，可配合走路或跑步。落地后再次按下可再跳 |
| P | 打开暂停菜单，再按一次继续 |
| F | 开关准星对准的门 |
| E | 开关手电筒 |
| I → Q | 对准每件线索，先按 I 查看，再按 Q 拾取。有异常图时闪现 1.5 秒 |
| B / I | 按 B 切换并按住查看物品，按住 I 查看眼前线索 |
| T | 按提示修复异常物品，完成后在地下室离开 |
| V | 定位当前目标 |
| G | 切换红色显示并触发场景中的移动逻辑 |

**物体调试器** 双击 `启动调试器.cmd`，默认选中客厅电视。按 **F1** 进入移动模式，瞄准家具或道具，再按 **F1** 切回面板。拖动滑块即可预览平移、旋转和缩放。点“保存模型矩阵”会将数据追加到本地 `jelt_test/result.txt`，不会直接改动引擎场景。按 **Esc** 退出。

## 从哪里开始修改

| 任务 | 入口 |
| --- | --- |
| 输入、交互或游戏逻辑 | [ExampleGame](opengltest/src/main.cpp)、[gameEngine](opengltest/include/gameEngine.h) |
| 增加可交互物体、门、灯光 | [scene.json](opengltest/scene.json)、[doors.json](opengltest/doors.json)、[lights.json](opengltest/lights.json) |
| 渲染、碰撞、着色器 | [引擎头文件](opengltest/include/)、[GLSL](opengltest/glsl/) |
| 调试面板、物体选择 | [调试器入口](jelt_test/src/main.cpp)、[调试器 Loader](jelt_test/include/loader.h) |
| 两个程序的窗口、资源定位与自检 | [common](common/) |
| 编译目标与依赖 | [CMakeLists.txt](CMakeLists.txt)、[依赖清单](third_party/SOURCES.md) |

## 编译与验证

- `.\build.cmd debug` 构建带调试符号的版本。解决方案在 `build/windows/`（VS 2026）或 `build/windows-2022/`（VS 2022）。在 Visual Studio 中选择 opengltest 或 jelt_test 作为启动项目。
- `python tools/check_assets.py` 用 Python 3 检查资源和场景节点，不需要显卡。GitHub Actions 在主分支和针对主分支的 PR 上执行该检查，并编译两个程序。
- `.\build.cmd release test` 在本地运行两个隐藏窗口测试，覆盖渲染、开门行走、选中物体和修改矩阵。无图形环境时只执行 `.\build.cmd release`。
- 若更换电脑或移动目录，请重新克隆或仅清理生成的根目录 `build/` 后重新构建，保留 `third_party/Jolt/Build/`。

## 小组协作

从 [Issues](https://github.com/Emily-Hedgehog/vendor/issues) 认领任务，创建功能分支，通过 Pull Request 合入 `main`。详见 [贡献指南](CONTRIBUTING.md) 和 [资源署名](THIRD_PARTY_NOTICES.md)。
