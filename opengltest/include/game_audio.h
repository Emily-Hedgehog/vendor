#pragma once

#include <glm/vec3.hpp>
#include <cstddef>
#include <memory>
#include <string>

class SpatialAudioController;

// 游戏可触发的音效事件。资源文件与事件的对应关系集中在 game_audio.cpp 的表里。
enum class GameAudioCue
{
    DoorOpen,
    DoorClose,
    WolfHowl,
    LightSwitch
};

// 游戏音频门面：
//   - 封装 OpenAL Soft HRTF 播放器与曲库路径；
//   - 把游戏的 3D 坐标转换到空间音频模块的听者局部水平面；
//   - 音频初始化/播放失败时静默降级，不阻塞渲染、不影响游戏运行。
class GameAudio final
{
public:
    explicit GameAudio(const std::string& assetDirectory = "resources/audio") noexcept;
    ~GameAudio();

    GameAudio(const GameAudio&) = delete;
    GameAudio& operator=(const GameAudio&) = delete;

    // 当前平台是否成功启用了音频输出（设备不可用时为 false）。
    bool available() const noexcept { return available_; }

    // 渲染线程每帧调用：发布听者位置、朝向与当前异常声源的世界坐标。
    // cameraYawDegrees 使用 playerCamera::Yaw（角度）。
    void update(const glm::vec3& listenerPosition, float cameraYawDegrees) noexcept;

    // 在 worldPosition 处触发一个音效；同一时刻只播放最新的一个事件。
    // 不会抛异常，失败时返回 false。
    bool play(GameAudioCue cue, const glm::vec3& worldPosition) noexcept;

    // 启动全程背景音乐：播放列表中的曲目按顺序循环播放。
    // 背景音乐使用独立于事件音效的播放器，不会与音效互相打断；失败时静默降级。
    void startMusic() noexcept;

    // 对应游戏的暂停/继续：暂停时保留当前音效与背景音乐的进度。
    void pause() noexcept;
    void resume() noexcept;

private:
    void playMusicTrack() noexcept;

    std::unique_ptr<SpatialAudioController> player_;
    std::unique_ptr<SpatialAudioController> music_;
    std::size_t musicIndex_ = 0;
    bool musicActive_ = false;
    bool musicAvailable_ = false;
    glm::vec3 destination_{0.0f};
    bool cueActive_ = false;
    bool available_ = false;
};
