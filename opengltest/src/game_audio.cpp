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

// 整局游戏循环播放的背景音乐，按表中顺序依次播放后回到第一首。
constexpr const char* kMusicPlaylist[] = {
    "bgm_never_forgive.wav",
    "bgm_belladonna.wav",
};
constexpr std::size_t kMusicCount = sizeof(kMusicPlaylist) / sizeof(kMusicPlaylist[0]);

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

    // 背景音乐使用独立的播放器：事件音效替换声源时不会把音乐切掉。
    try
    {
        music_ = std::make_unique<SpatialAudioController>(assetDirectory);
        musicAvailable_ = true;
    }
    catch (const std::exception& e)
    {
        music_.reset();
        musicAvailable_ = false;
        std::cerr << "[audio] music disabled: " << e.what() << std::endl;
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
    // SpatialAudioController 使用二维坐标：x 向右、y 向前，camera_yaw=0 面向 +Y。
    // OpenGL 游戏世界是 x 向右、y 向上、z 向后（右手系），所以取
    //   controller.x = world.x
    //   controller.y = -world.z
    // 游戏 playerCamera 的 Yaw 在 0° 时面向 +X，对应 controller yaw = Yaw + 90°。
    constexpr float kDegreesToRadians = 0.017453292519943295f;
    const float controllerYaw = (cameraYawDegrees + 90.0f) * kDegreesToRadians;
    const float listenerX = listenerPosition.x;
    const float listenerY = -listenerPosition.z;

    if (available_ && player_)
    {
        // 当前音效已经自然结束时不再发送 active=true；下一次 play 会重新开始。
        if (cueActive_ && player_->is_finished())
            cueActive_ = false;

        player_->postPose(
            listenerX, listenerY,
            destination_.x, -destination_.z,
            controllerYaw,
            cueActive_);
    }

    if (musicAvailable_ && music_ && musicActive_)
    {
        // 底层播放器不会自动循环：当前曲目自然播完后切到播放列表的下一首。
        if (music_->is_finished())
        {
            musicIndex_ = (musicIndex_ + 1) % kMusicCount;
            playMusicTrack();
        }

        if (musicActive_)
        {
            // 背景音乐不做方位偏移：声源与听者重合，始终居中播放。
            music_->postPose(
                listenerX, listenerY,
                listenerX, listenerY,
                controllerYaw,
                true);
        }
    }
}

void GameAudio::startMusic() noexcept
{
    if (!musicAvailable_ || !music_ || musicActive_)
        return;
    musicIndex_ = 0;
    playMusicTrack();
}

void GameAudio::playMusicTrack() noexcept
{
    if (!musicAvailable_ || !music_)
        return;

    // 单首缺失时跳到下一首；全部不可用时安静关闭背景音乐。
    for (std::size_t attempt = 0; attempt < kMusicCount; ++attempt)
    {
        const char* clip = kMusicPlaylist[musicIndex_];
        try
        {
            music_->play(clip);
            musicActive_ = true;
            return;
        }
        catch (const std::exception& e)
        {
            std::cerr << "[audio] cannot play music " << clip << ": " << e.what() << std::endl;
            musicIndex_ = (musicIndex_ + 1) % kMusicCount;
        }
    }
    musicActive_ = false;
}

void GameAudio::pause() noexcept
{
    if (available_ && player_)
        player_->pause();
    if (musicAvailable_ && music_)
        music_->pause();
}

void GameAudio::resume() noexcept
{
    if (available_ && player_)
        player_->resume();
    if (musicAvailable_ && music_)
        music_->resume();
}
