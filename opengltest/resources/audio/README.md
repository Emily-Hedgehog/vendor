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

## 背景音乐

整局游戏的背景音乐由 `GameAudio`（`opengltest/src/game_audio.cpp`）按顺序循环播放，与事件音效使用相互独立的播放器，不会互相打断：

| 顺序 | 文件 | 来源 |
| --- | --- | --- |
| 1 | `bgm_never_forgive.wav` | 山冈晃 (AKIRA YAMAOKA) - Never Forgive Me, Never Forget Me |
| 2 | `bgm_belladonna.wav` | Nox Arcana - Belladonna |

- 格式：44.1 kHz、单声道、16-bit PCM WAV（空间音频播放器会把立体声下混为单声道，这里直接提供单声道节省内存）。
- 响度：原曲统一压低 9 dB（RMS 约 −28 dBFS），保证背景音乐垫在事件音效之下；开头 0.8 s 淡入、结尾 1.5 s 淡出，减少切歌时的突变。
- 空间音频播放器的增益固定为 1.0，因此背景音乐音量通过素材本身控制；曲目播完后由 `GameAudio::update` 切到下一首，实现列表循环。
- 两首曲目的版权归原作者及发行方所有。若仓库中未包含这两个 WAV（版权原因不分发），请自备正版音频并按上表文件名放入本目录；文件缺失时游戏会自动跳过快进，只是没有背景音乐。
