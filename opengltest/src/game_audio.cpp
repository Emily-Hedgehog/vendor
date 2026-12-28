#include "game_audio.h"

#include "spatial_audio_controller.h"

#include <exception>
#include <iostream>

namespace
{
struct CueBinding
{
    GameAudioCue cue;
    const char* clip;
};

constexpr CueBinding kCueBindings[] = {
    {GameAudioCue::DoorOpen, "door_open.wav"},
    {GameAudioCue::DoorClose, "door_close.wav"},
    {GameAudioCue::WolfHowl, "wolf_howl.wav"},
    {GameAudioCue::LightSwitch, "light_switch.wav"},
};

const char* clip_for(GameAudioCue cue) noexcept
{
    for (const auto& binding : kCueBindings)
    {
        if (binding.cue == cue)
            return binding.clip;
    }
    return nullptr;
}
} // namespace

GameAudio::GameAudio(const std::string& assetDirectory) noexcept
{
    try
    {
        player_ = std::make_unique<SpatialAudioController>(assetDirectory);
        available_ = true;
        if (!player_->hrtf_enabled())
        {
            std::cerr << "[audio] HRTF unavailable; using standard spatial panning." << std::endl;
        }
    }
    catch (const std::exception& e)
    {
        // 没有声卡、远程桌面或资源缺失时继续运行游戏，只是不输出声音。
        player_.reset();
        available_ = false;
        std::cerr << "[audio] disabled: " << e.what() << std::endl;
    }
}

GameAudio::~GameAudio() = default;

bool GameAudio::play(GameAudioCue cue, const glm::vec3& worldPosition) noexcept
{
    if (!available_ || !player_)
        return false;

    const char* clip = clip_for(cue);
    if (clip == nullptr)
        return false;

    try
    {
        player_->play(clip);
        destination_ = worldPosition;
        cueActive_ = true;
        return true;
    }
    catch (const std::exception& e)
    {
        cueActive_ = false;
        std::cerr << "[audio] cannot play " << clip << ": " << e.what() << std::endl;
        return false;
    }
}

void GameAudio::update(const glm::vec3& listenerPosition, float cameraYawDegrees) noexcept
{
    if (!available_ || !player_)
        return;

    // 当前音效已经自然结束时不再发送 active=true；下一次 play 会重新开始。
    if (cueActive_ && player_->is_finished())
        cueActive_ = false;

    // SpatialAudioController 使用二维坐标：x 向右、y 向前，camera_yaw=0 面向 +Y。
    // OpenGL 游戏世界是 x 向右、y 向上、z 向后（右手系），所以取
    //   controller.x = world.x
    //   controller.y = -world.z
    // 游戏 playerCamera 的 Yaw 在 0° 时面向 +X，对应 controller yaw = Yaw + 90°。
    constexpr float kDegreesToRadians = 0.017453292519943295f;
    player_->postPose(
        listenerPosition.x, -listenerPosition.z,
        destination_.x, -destination_.z,
        (cameraYawDegrees + 90.0f) * kDegreesToRadians,
        cueActive_);
}

void GameAudio::pause() noexcept
{
    if (available_ && player_)
        player_->pause();
}

void GameAudio::resume() noexcept
{
    if (available_ && player_)
        player_->resume();
}
