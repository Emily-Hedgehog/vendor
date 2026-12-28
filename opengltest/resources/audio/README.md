# 游戏音效

这些 WAV 由 `GameAudio`（`opengltest/src/game_audio.cpp`）映射到游戏事件：

| 文件 | 事件枚举 | 触发位置 |
| --- | --- | --- |
| `door_open.wav` | `GameAudioCue::DoorOpen` | 开门时，声源为准星命中的门面 |
| `door_close.wav` | `GameAudioCue::DoorClose` | 关门时，声源为准星命中的门面 |
| `wolf_howl.wav` | `GameAudioCue::WolfHowl` | G 异常触发时，声源在玩家身后约 6 米 |
| `light_switch.wav` | `GameAudioCue::LightSwitch` | E 手电筒（居中）或 Q 墙面开关（开关面板处） |

格式：未压缩整数 PCM WAV。

- `door_open.wav`：44.1 kHz、单声道、16-bit，来自用户提供的 MP3 转码；
- 其余三个：44.1 kHz、立体声、16-bit，程序合成，播放时由空间音频库下混为单声道后做 HRTF 渲染。

不要随意修改文件名；事件到文件名的映射在 `kCueBindings` 表中。
