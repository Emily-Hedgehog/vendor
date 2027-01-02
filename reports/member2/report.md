# 成员二 测试报告

- 测试负责人：成员二（拍照显灵与动态照明系统测试）
- 执行环境：Windows x64 / MSVC 14.51 / C++17 / CMake 4.3.1 / Node 24.19.0 / Edge 159
- 执行日期：2026-12-31
- 结论：**100 条用例，86 通过，14 阻塞跳过，0 失败**；有效测试代码 **2377 行**（不含空行、注释、第三方库、构建产物）。

## 模块与用例

| 模块 | 测试文件 | 用例 | 通过 | 阻塞 | 失败 | 有效行 |
|---|---|---:|---:|---:|---:|---:|
| 拍照事件链 | `tests/rendering/test_photo_chain.cpp` | 20 | 15 | 5 | 0 | 607 |
| 亡灵显隐逻辑 | `tests/rendering/test_ghost_visibility.cpp` | 20 | 17 | 3 | 0 | 505 |
| 动态照明 | `tests/rendering/test_dynamic_light.cpp` | 20 | 17 | 3 | 0 | 553 |
| 渲染资源 | `tests/rendering/test_render_resources.cpp` | 20 | 17 | 3 | 0 | 401 |
| 相机系统 | `tests/rendering/test_camera.cpp` | 20 | 20 | 0 | 0 | 311 |
| **合计** |  | **100** | **86** | **14** | **0** | **2377** |

## 实际执行

- CTest 套件：`ctest --test-dir build/windows -C Release -R "^qa_rendering_tests$" --output-on-failure` → Passed。
- 可执行文件：`build/windows/tests/rendering/Release/qa_rendering_tests.exe`。
- 日志：`reports/member2/logs/gtest-member2.log`。

## 阻塞/待实现用例

以下用例以 `GTEST_SKIP` 标记，未计入“通过”：

- `DynamicLight.BLOCKED_FinalBlackoutTransitionIsNotExposed`
- `DynamicLight.BLOCKED_RealLampVisualStateAndShadowCadence`
- `DynamicLight.BLOCKED_ThirtySecondLightCountdownIsNotExposed`
- `GhostVisibility.BLOCKED_ActualNormalVersusPhotoGhostAppearance`
- `GhostVisibility.BLOCKED_GpuSpriteAlphaBlendingVisibility`
- `GhostVisibility.BLOCKED_SceneOcclusionOfGhostSprite`
- `PhotoChain.BLOCKED_CaptureBufferReadbackAfterPhoto`
- `PhotoChain.BLOCKED_CaptureCooldownAfterPhoto`
- `PhotoChain.BLOCKED_RealCameraOnOffStateIsNotImplementedAtEventLayer`
- `PhotoChain.BLOCKED_RoomDistanceAngleCaptureGating`
- `PhotoChain.BLOCKED_ThirtySecondPhotoCountdown`
- `RenderResources.BLOCKED_FramebufferRenderPassRequiresGlContext`
- `RenderResources.BLOCKED_ModelUploadAndVaoBindingRequiresGlContext`
- `RenderResources.BLOCKED_RealShaderCompilationRequiresGlContext`

## 缺陷与风险

本套件没有失败用例。跨模块风险与待确认缺陷见 `reports/DEFECTS.md`。

## 使用边界

- 只通过生产代码的公开接口与依赖边界测试桩测试，没有修改引擎、领域模块或第三方库源码。
- `GTEST_SKIP` 表示当前代码没有可自动化入口，不代表功能已经验证通过。
- 本包是可在完整游戏仓库中运行的测试套件，不是独立的游戏发行包。
