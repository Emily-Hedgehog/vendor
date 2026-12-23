# vendor · Windows x64

## 运行

双击 **启动引擎.cmd**。场景加载后，准星对着公寓入口。按一次 **F**，等门打开，再按 **W** 进入。引擎会捕获鼠标，按 **Esc** 退出。

| 按键 | 引擎操作 |
| --- | --- |
| WASD、鼠标、滚轮 | 移动、转向、调节视野 |
| F | 开关准星对准的门 |
| E | 开关手电筒 |
| Q | 与支持拾取的物件交互 |
| G | 切换红色显示并触发场景中的移动逻辑 |

## 调试场景

双击 **启动调试器.cmd**。左侧是预览，右侧是物体调试器，初始选中客厅电视。调试器独立运行，无需先启动引擎。

1. 按 **F1** 进入移动模式，用 WASD 和鼠标将准星对准家具或道具。
2. 再按 **F1** 切回面板，拖动平移、旋转、缩放滑块，观察预览变化。
3. 点击 **保存模型矩阵**，数据会追加到 **jelt_test/result.txt**。该按钮不会改写引擎场景。按 **Esc** 或关闭任一窗口即可退出。

## 源码与构建

两个程序共用 third_party 下的依赖源码。opengltest 与 jelt_test 各自保留模型、着色器和配置。请保留可执行文件旁的资源，移动时复制整个项目。构建缓存包含绝对路径，迁移到新目录时请排除 build 文件夹。

- 在本机直接运行已编译的 Release 版即可。需要重新编译时，先退出两个程序，双击 **build.cmd**。脚本使用本机的 Visual Studio 2026 Build Tools、MSVC x64 和随附的 CMake，构建时无需 Conan 或联网。
- 在本目录执行 PowerShell 命令 `.\build.cmd release test` 可重新构建并测试。生成的解决方案位于 build/windows/vendor.slnx。
- 在本目录执行 `.\启动引擎.cmd --smoke-test` 或 `.\启动调试器.cmd --smoke-test` 可单独自检。测试在隐藏窗口检查渲染结果，模拟开门行走或修改选中物体，不写入 result.txt。
- 引擎使用 resources/fonts 中的 Lato。调试面板读取本机 C:/Windows/Fonts/msyh.ttc。依赖信息见 third_party/SOURCES.md。
