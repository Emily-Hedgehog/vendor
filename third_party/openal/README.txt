OpenAL Soft 1.23.1 (Windows x64 runtime)
=========================================

本目录是从 NuGet 包 OpenAL.Soft 1.23.1 提取的官方 Windows 运行时文件：

  include/AL/*.h                  头文件
  lib/Win64/OpenAL32.lib          MSVC 导入库（MinGW g++ 也可直接链接）
  bin/Win64/OpenAL32.dll          Release 运行库
  COPYING                         许可证文本（GNU LGPL v2）

OpenAL Soft 项目主页：https://github.com/kcat/openal-soft
NuGet 包来源：https://www.nuget.org/packages/OpenAL.Soft/1.23.1

本项目的空间音频代码通过 OpenAL Soft 提供的 ALC_SOFT_HRTF 扩展做双耳渲染。
如果发布自己的程序，请将 bin/Win64/OpenAL32.dll 与可执行文件放在同一目录
（CMake 构建时会自动复制），并遵守 COPYING 中的 LGPL 条款。
