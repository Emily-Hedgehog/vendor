#include "spatial_audio_controller.h"

#include <AL/al.h>
#include <AL/alc.h>
#include <AL/alext.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace
{
namespace fs = std::filesystem;

constexpr float kPi = 3.14159265358979323846f;
constexpr std::uint16_t kWaveFormatPcm = 0x0001;
constexpr std::uint16_t kWaveFormatExtensible = 0xfffe;
constexpr auto kControlPeriod = std::chrono::milliseconds(5);
constexpr float kSmoothingSeconds = 0.045f;

fs::path prepare_music_directory(const std::string& path)
{
    if (path.empty())
        throw std::invalid_argument("曲库目录不能为空");

    std::error_code ec;
    fs::path directory = fs::absolute(fs::u8path(path), ec);
    if (ec)
        directory = fs::u8path(path);

    ec.clear();
    if (!fs::exists(directory, ec))
    {
        ec.clear();
        fs::create_directories(directory, ec);
        if (ec)
            throw std::runtime_error("无法创建曲库目录：" + directory.u8string());
    }
    ec.clear();
    if (!fs::is_directory(directory, ec) || ec)
        throw std::runtime_error("曲库路径不是目录：" + directory.u8string());
    return directory;
}

std::string lowercase(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return text;
}

bool supported_extension(const fs::path& file)
{
    const std::string ext = lowercase(file.extension().u8string());
    return ext == ".wav" || ext == ".wave";
}

fs::path find_music_file(const fs::path& root, const std::string& name)
{
    if (name.empty())
        return {};

    fs::path relative;
    try
    {
        relative = fs::u8path(name);
    }
    catch (...)
    {
        return {};
    }

    // 与 high_level_player 一样只接受纯文件名，避免目录穿越。
    if (relative.empty() || relative.has_root_name() || relative.has_root_directory() ||
        relative.has_parent_path() || relative.filename() != relative)
        return {};
    const std::string filename = relative.filename().u8string();
    if (filename == "." || filename == "..")
        return {};

    std::error_code ec;
    const fs::path exact = root / relative;
    if (supported_extension(relative) && fs::is_regular_file(exact, ec) && !ec)
        return exact;

    for (const char* ext : {".wav", ".wave"})
    {
        ec.clear();
        const fs::path candidate = root / fs::u8path(filename + ext);
        if (fs::is_regular_file(candidate, ec) && !ec)
            return candidate;
    }
    return {};
}

std::uint16_t read_u16(const std::uint8_t* data)
{
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(data[0]) |
        (static_cast<std::uint16_t>(data[1]) << 8));
}

std::uint32_t read_u32(const std::uint8_t* data)
{
    return static_cast<std::uint32_t>(data[0]) |
           (static_cast<std::uint32_t>(data[1]) << 8) |
           (static_cast<std::uint32_t>(data[2]) << 16) |
           (static_cast<std::uint32_t>(data[3]) << 24);
}

struct MonoAudio
{
    std::vector<std::int16_t> samples;
    std::uint32_t sample_rate = 0;
};

std::vector<std::uint8_t> read_binary_file(const fs::path& file)
{
    std::ifstream input(file, std::ios::binary | std::ios::ate);
    if (!input)
        throw std::runtime_error("无法打开音频文件：" + file.u8string());

    const std::streampos end = input.tellg();
    if (end < 0)
        throw std::runtime_error("无法读取音频文件大小：" + file.u8string());
    const auto size = static_cast<std::uint64_t>(end);
    if (size > static_cast<std::uint64_t>(std::numeric_limits<std::uint32_t>::max()))
        throw std::runtime_error("音频文件过大：" + file.u8string());

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    input.seekg(0, std::ios::beg);
    if (!bytes.empty() &&
        !input.read(reinterpret_cast<char*>(bytes.data()),
                    static_cast<std::streamsize>(bytes.size())))
        throw std::runtime_error("读取音频文件失败：" + file.u8string());
    return bytes;
}

// 读取整数 PCM WAV，并下混成单声道 signed 16-bit。
// 单声道点声源送入 OpenAL 后，HRTF 才能给出稳定的前后/左右方向感。
MonoAudio load_wav_as_mono16(const fs::path& file)
{
    const std::vector<std::uint8_t> bytes = read_binary_file(file);
    const std::string display = file.u8string();
    if (bytes.size() < 12 || std::memcmp(bytes.data(), "RIFF", 4) != 0 ||
        std::memcmp(bytes.data() + 8, "WAVE", 4) != 0)
        throw std::runtime_error("不是有效的 WAV 文件（缺少 RIFF/WAVE 头）：" + display);

    bool have_format = false;
    bool have_data = false;
    std::uint16_t format_tag = 0;
    std::uint16_t channels = 0;
    std::uint32_t sample_rate = 0;
    std::uint16_t block_align = 0;
    std::uint16_t bits_per_sample = 0;
    std::vector<std::uint8_t> raw;

    std::size_t pos = 12;
    while (pos + 8 <= bytes.size())
    {
        const std::uint8_t* chunk = bytes.data() + pos;
        const std::uint32_t chunk_size = read_u32(chunk + 4);
        const std::size_t body = pos + 8;
        const std::size_t available = bytes.size() - body;

        if (std::memcmp(chunk, "fmt ", 4) == 0)
        {
            if (chunk_size < 16 || available < 16 ||
                static_cast<std::uint64_t>(chunk_size) > available)
                throw std::runtime_error("WAV 的 fmt 块不完整：" + display);

            const std::uint8_t* fmt = bytes.data() + body;
            format_tag = read_u16(fmt);
            channels = read_u16(fmt + 2);
            sample_rate = read_u32(fmt + 4);
            block_align = read_u16(fmt + 12);
            bits_per_sample = read_u16(fmt + 14);

            std::uint16_t effective_tag = format_tag;
            if (format_tag == kWaveFormatExtensible)
            {
                if (chunk_size < 40 || available < 40 || read_u16(fmt + 16) < 22)
                    throw std::runtime_error("WAV 的扩展 fmt 块无效：" + display);
                effective_tag = read_u16(fmt + 24);
            }
            if (effective_tag != kWaveFormatPcm)
                throw std::runtime_error(
                    "不支持的 WAV 编码（空间音频仅支持未压缩整数 PCM）：" + display);
            if (channels < 1 || channels > 8)
                throw std::runtime_error("不支持的声道数：" + display);
            if (bits_per_sample != 8 && bits_per_sample != 16 &&
                bits_per_sample != 24 && bits_per_sample != 32)
                throw std::runtime_error("不支持的采样位数：" + display);
            if (sample_rate == 0)
                throw std::runtime_error("WAV 采样率无效：" + display);
            const std::uint16_t expected_align =
                static_cast<std::uint16_t>(channels * (bits_per_sample / 8));
            if (block_align == 0 || block_align != expected_align)
                throw std::runtime_error("WAV 块对齐参数无效：" + display);
            have_format = true;
        }
        else if (std::memcmp(chunk, "data", 4) == 0 && !have_data)
        {
            if (static_cast<std::uint64_t>(chunk_size) > available)
                throw std::runtime_error("WAV 的 data 块被截断：" + display);
            raw.assign(bytes.begin() + static_cast<std::ptrdiff_t>(body),
                       bytes.begin() + static_cast<std::ptrdiff_t>(body + chunk_size));
            have_data = true;
        }

        const std::uint64_t next =
            static_cast<std::uint64_t>(body) + chunk_size + (chunk_size & 1U);
        if (next > bytes.size())
            break;
        pos = static_cast<std::size_t>(next);
    }

    if (!have_format || !have_data)
        throw std::runtime_error("WAV 文件缺少 fmt 或 data 块：" + display);
    if (raw.empty() || raw.size() % block_align != 0)
        throw std::runtime_error("WAV 音频数据为空或长度无效：" + display);

    const std::size_t frames = raw.size() / block_align;
    if (frames > static_cast<std::size_t>(std::numeric_limits<ALsizei>::max()) / sizeof(std::int16_t))
        throw std::runtime_error("音频过长，无法一次载入内存：" + display);

    MonoAudio result;
    result.sample_rate = sample_rate;
    result.samples.resize(frames);

    const std::size_t bytes_per_sample = bits_per_sample / 8;
    const std::uint8_t* frame = raw.data();
    for (std::size_t i = 0; i < frames; ++i)
    {
        std::int32_t sum = 0;
        for (std::uint16_t ch = 0; ch < channels; ++ch)
        {
            const std::uint8_t* p = frame + static_cast<std::size_t>(ch) * bytes_per_sample;
            std::int32_t sample = 0;
            switch (bits_per_sample)
            {
            case 8:
                sample = (static_cast<std::int32_t>(p[0]) - 128) * 256;
                break;
            case 16:
                sample = static_cast<std::int16_t>(read_u16(p));
                break;
            case 24:
            {
                std::int32_t value = static_cast<std::int32_t>(
                    static_cast<std::uint32_t>(p[0]) |
                    (static_cast<std::uint32_t>(p[1]) << 8) |
                    (static_cast<std::uint32_t>(p[2]) << 16));
                if (value & 0x800000)
                    value |= ~0xFFFFFF;
                sample = value / 256;
                break;
            }
            case 32:
                sample = static_cast<std::int32_t>(read_u32(p)) / 65536;
                break;
            default:
                break;
            }
            sum += sample;
        }
        // 多声道直接平均下混为单声道。
        result.samples[i] = static_cast<std::int16_t>(sum / channels);
        frame += block_align;
    }
    return result;
}

std::string al_error_text(ALenum error)
{
    const ALchar* text = alGetString(error);
    if (text != nullptr)
        return std::string(text);
    char code[16];
    std::snprintf(code, sizeof(code), "0x%04X", static_cast<unsigned int>(error));
    return std::string("OpenAL error ") + code;
}

void clear_al_errors() noexcept
{
    while (alGetError() != AL_NO_ERROR)
    {
    }
}

[[noreturn]] void throw_al_error(const char* action, ALenum error)
{
    throw std::runtime_error(std::string(action) + "：" + al_error_text(error));
}

// 保证 OpenAL 上下文只在一个线程中处于 current 状态。
class CurrentContext
{
public:
    explicit CurrentContext(ALCcontext* context)
    {
        if (alcMakeContextCurrent(context) != ALC_TRUE)
            throw std::runtime_error("无法激活 OpenAL 上下文");
    }
    ~CurrentContext()
    {
        alcMakeContextCurrent(nullptr);
    }
    CurrentContext(const CurrentContext&) = delete;
    CurrentContext& operator=(const CurrentContext&) = delete;
};

float wrap_angle(float angle) noexcept
{
    while (angle > kPi)
        angle -= 2.0f * kPi;
    while (angle < -kPi)
        angle += 2.0f * kPi;
    return angle;
}
} // namespace

struct SpatialAudioController::Impl
{
    struct Frame
    {
        float camera_x = 0.0f;
        float camera_y = 0.0f;
        float destination_x = 0.0f;
        float destination_y = 0.0f;
        float camera_yaw = 0.0f;
        bool active = false;
        std::uint32_t sequence = 0;
    };

    // 单写者（渲染线程）/单读者（控制线程）的无锁快照。
    // 每个字段用 relaxed 原子操作读写，再用 seq 的 release/acquire 验证一致性；
    // 写者永远不会等待或重试。
    class PoseMailbox
    {
    public:
        void publish(float camera_x, float camera_y,
                     float destination_x, float destination_y,
                     float camera_yaw, bool active) noexcept
        {
            std::uint32_t seq = sequence_.load(std::memory_order_relaxed);
            sequence_.store(seq + 1, std::memory_order_relaxed);
            camera_x_.store(camera_x, std::memory_order_relaxed);
            camera_y_.store(camera_y, std::memory_order_relaxed);
            destination_x_.store(destination_x, std::memory_order_relaxed);
            destination_y_.store(destination_y, std::memory_order_relaxed);
            camera_yaw_.store(camera_yaw, std::memory_order_relaxed);
            active_.store(active, std::memory_order_relaxed);
            sequence_.store(seq + 2, std::memory_order_release);
        }

        bool try_read(Frame& out) const noexcept
        {
            for (int attempt = 0; attempt < 4; ++attempt)
            {
                const std::uint32_t before = sequence_.load(std::memory_order_acquire);
                if (before & 1U)
                    continue;
                Frame frame;
                frame.camera_x = camera_x_.load(std::memory_order_relaxed);
                frame.camera_y = camera_y_.load(std::memory_order_relaxed);
                frame.destination_x = destination_x_.load(std::memory_order_relaxed);
                frame.destination_y = destination_y_.load(std::memory_order_relaxed);
                frame.camera_yaw = camera_yaw_.load(std::memory_order_relaxed);
                frame.active = active_.load(std::memory_order_relaxed);
                std::atomic_thread_fence(std::memory_order_acquire);
                const std::uint32_t after = sequence_.load(std::memory_order_relaxed);
                if (before == after)
                {
                    frame.sequence = before;
                    out = frame;
                    return true;
                }
            }
            return false;
        }

    private:
        std::atomic<std::uint32_t> sequence_{0};
        std::atomic<float> camera_x_{0.0f};
        std::atomic<float> camera_y_{0.0f};
        std::atomic<float> destination_x_{0.0f};
        std::atomic<float> destination_y_{0.0f};
        std::atomic<float> camera_yaw_{0.0f};
        std::atomic<bool> active_{false};
    };

    fs::path music_directory;
    ALCdevice* device = nullptr;
    ALCcontext* context = nullptr;

    ALuint source = 0;
    ALuint buffer = 0;

    std::atomic<bool> hrtf_enabled{false};
    std::atomic<bool> running{false};
    std::atomic<bool> finished{true};
    std::atomic<bool> render_stalled{false};
    std::atomic<std::int64_t> watchdog_timeout_ns{500'000'000LL};
    std::thread controller_thread;

    // alcMakeContextCurrent 修改整个进程的当前上下文。音乐与音效必须共用锁，
    // 从绑定到解绑全程互斥，避免另一个控制器在播放或上传期间切走上下文。
    inline static std::mutex audio_mutex;
    bool manual_paused = false;
    bool render_active = true;
    bool watchdog_paused = false;
    bool have_pose = false;
    std::uint32_t last_pose_sequence = 0;
    std::chrono::steady_clock::time_point last_pose_time{
        std::chrono::steady_clock::now()};
    bool has_direction = false;
    float target_azimuth = 0.0f;
    float smoothed_azimuth = 0.0f;
    PoseMailbox mailbox;

    ~Impl()
    {
        shutdown();
    }

    void initialize(std::string directory, const std::string& device_name)
    {
        music_directory = prepare_music_directory(directory);
        try
        {
            device = alcOpenDevice(device_name.empty() ? nullptr : device_name.c_str());
            if (device == nullptr)
                throw std::runtime_error("无法打开 OpenAL Soft 输出设备");

            const bool has_hrtf =
                alcIsExtensionPresent(device, "ALC_SOFT_HRTF") == ALC_TRUE;
            const ALCint attributes[] = {
                ALC_HRTF_SOFT, ALC_TRUE,
                0
            };
            context = alcCreateContext(device, has_hrtf ? attributes : nullptr);
            if (context == nullptr && has_hrtf)
                context = alcCreateContext(device, nullptr);
            if (context == nullptr)
                throw std::runtime_error("无法创建 OpenAL 上下文");

            {
                std::lock_guard<std::mutex> lock(audio_mutex);
                CurrentContext current(context);
                if (has_hrtf)
                {
                    ALCint enabled = ALC_FALSE;
                    alcGetIntegerv(device, ALC_HRTF_SOFT, 1, &enabled);
                    hrtf_enabled.store(enabled == ALC_TRUE, std::memory_order_relaxed);
                }
                // 只做方向定位，不做随距离衰减；半径固定为 1。
                alDistanceModel(AL_NONE);
                const ALenum error = alGetError();
                if (error != AL_NO_ERROR)
                    throw_al_error("初始化 OpenAL 失败", error);
            }

            running.store(true, std::memory_order_release);
            controller_thread = std::thread(&Impl::controller_loop, this);
        }
        catch (...)
        {
            running.store(false, std::memory_order_release);
            throw;
        }
    }

    void destroy_track_locked() noexcept
    {
        if (source != 0)
        {
            alSourceStop(source);
            alDeleteSources(1, &source);
            source = 0;
        }
        if (buffer != 0)
        {
            alDeleteBuffers(1, &buffer);
            buffer = 0;
        }
    }

    void shutdown() noexcept
    {
        running.store(false, std::memory_order_release);
        if (controller_thread.joinable())
            controller_thread.join();

        std::lock_guard<std::mutex> lock(audio_mutex);
        if (context != nullptr)
        {
            if (alcMakeContextCurrent(context) == ALC_TRUE)
            {
                destroy_track_locked();
                alcMakeContextCurrent(nullptr);
            }
            alcDestroyContext(context);
            context = nullptr;
        }
        if (device != nullptr)
        {
            alcCloseDevice(device);
            device = nullptr;
        }
    }

    void play(const std::string& name)
    {
        const fs::path file = find_music_file(music_directory, name);
        if (file.empty())
            throw std::runtime_error("曲库未收录或格式不受支持：" + name);

        // 文件读取、格式解析、下混都在锁外完成，不阻塞控制线程。
        MonoAudio audio = load_wav_as_mono16(file);

        std::lock_guard<std::mutex> lock(audio_mutex);
        if (context == nullptr)
            throw std::runtime_error("空间音频控制器已经关闭");
        CurrentContext current(context);
        clear_al_errors();

        ALuint new_buffer = 0;
        ALuint new_source = 0;
        bool committed = false;
        try
        {
            alGenBuffers(1, &new_buffer);
            ALenum error = alGetError();
            if (error != AL_NO_ERROR || new_buffer == 0)
                throw_al_error("创建 OpenAL 缓冲区失败", error);

            alGenSources(1, &new_source);
            error = alGetError();
            if (error != AL_NO_ERROR || new_source == 0)
                throw_al_error("创建 OpenAL 声源失败", error);

            alBufferData(new_buffer, AL_FORMAT_MONO16, audio.samples.data(),
                         static_cast<ALsizei>(audio.samples.size() * sizeof(std::int16_t)),
                         static_cast<ALsizei>(audio.sample_rate));
            error = alGetError();
            if (error != AL_NO_ERROR)
                throw_al_error("上传 OpenAL 音频数据失败", error);

            alSourcei(new_source, AL_BUFFER, static_cast<ALint>(new_buffer));
            alSourcei(new_source, AL_LOOPING, AL_FALSE);
            alSourcef(new_source, AL_GAIN, 1.0f);
            alSourcef(new_source, AL_PITCH, 1.0f);
            alSource3f(new_source, AL_POSITION, 0.0f, 0.0f, -1.0f);
            if (alIsExtensionPresent("AL_SOFT_source_spatialize") == AL_TRUE)
                alSourcei(new_source, AL_SOURCE_SPATIALIZE_SOFT, AL_TRUE);
            error = alGetError();
            if (error != AL_NO_ERROR)
                throw_al_error("配置 OpenAL 声源失败", error);

            alSourcePlay(new_source);
            error = alGetError();
            if (error != AL_NO_ERROR)
                throw_al_error("启动 OpenAL 播放失败", error);

            destroy_track_locked();
            source = new_source;
            buffer = new_buffer;
            committed = true;

            finished.store(false, std::memory_order_release);
            manual_paused = false;
            render_active = true;
            // 新歌从调用 play 的时刻重新开始计算心跳宽限期；
            // 如果渲染线程确实已经卡死，超过阈值后仍会被看门狗暂停。
            watchdog_paused = false;
            render_stalled.store(false, std::memory_order_release);
            have_pose = true;
            last_pose_sequence = 0;
            last_pose_time = std::chrono::steady_clock::now();
            has_direction = false;
            target_azimuth = 0.0f;
            smoothed_azimuth = 0.0f;
        }
        catch (...)
        {
            if (!committed)
            {
                if (new_source != 0)
                {
                    alSourceStop(new_source);
                    alDeleteSources(1, &new_source);
                }
                if (new_buffer != 0)
                    alDeleteBuffers(1, &new_buffer);
            }
            throw;
        }
    }

    void controller_loop()
    {
        auto previous_time = std::chrono::steady_clock::now();
        while (running.load(std::memory_order_acquire))
        {
            Frame frame;
            const bool has_frame = mailbox.try_read(frame);
            const auto now = std::chrono::steady_clock::now();
            float dt = std::chrono::duration<float>(now - previous_time).count();
            previous_time = now;
            dt = std::clamp(dt, 0.0f, 0.05f);

            {
                std::lock_guard<std::mutex> lock(audio_mutex);
                if (source != 0 && context != nullptr)
                {
                    // 只在持锁的这一小段内让上下文在当前线程生效，
                    // 休眠期间释放，play() 等控制函数才能在别的线程调用 OpenAL。
                    CurrentContext current(context);

                    // 只有 sequence 变化才代表渲染线程发布了新的一帧。
                    // 重复读到同一帧不算心跳，因此渲染线程停摆能够被检测出来。
                    const bool new_frame =
                        has_frame && (!have_pose || frame.sequence != last_pose_sequence);
                    if (new_frame)
                    {
                        have_pose = true;
                        last_pose_sequence = frame.sequence;
                        last_pose_time = now;
                        if (watchdog_paused)
                        {
                            watchdog_paused = false;
                            render_stalled.store(false, std::memory_order_release);
                        }
                    }

                    const std::int64_t timeout_ns =
                        watchdog_timeout_ns.load(std::memory_order_relaxed);
                    bool resume_after_disable = false;

                    if (new_frame)
                    {
                        render_active = frame.active;
                        const float dx = frame.destination_x - frame.camera_x;
                        const float dy = frame.destination_y - frame.camera_y;
                        const float distance = std::hypot(dx, dy);
                        if (distance > 1.0e-5f)
                        {
                            // yaw=0：面向 +Y，右方向为 +X。
                            // 正 yaw 从 +Y 转向 +X；以下两式把世界向量投影到听者局部坐标。
                            const float c = std::cos(frame.camera_yaw);
                            const float s = std::sin(frame.camera_yaw);
                            const float right = dx * c - dy * s;
                            const float forward = dx * s + dy * c;
                            target_azimuth = std::atan2(right, forward);
                            has_direction = true;
                        }
                    }
                    else if (watchdog_paused)
                    {
                        // 运行时把阈值设为 <=0 等于关闭看门狗：
                        // 如果之前已经被看门狗暂停，应立即恢复。
                        if (timeout_ns <= 0)
                        {
                            watchdog_paused = false;
                            render_stalled.store(false, std::memory_order_release);
                            resume_after_disable = render_active;
                        }
                    }
                    else if (timeout_ns > 0)
                    {
                        const std::int64_t silent_ns =
                            std::chrono::duration_cast<std::chrono::nanoseconds>(
                                now - last_pose_time).count();
                        if (silent_ns > timeout_ns)
                        {
                            // 渲染线程超过阈值没有发布新位姿：
                            // 仅暂停声源并保留进度，不把歌曲标记为播放结束。
                            ALint state_before = AL_STOPPED;
                            alGetSourcei(source, AL_SOURCE_STATE, &state_before);
                            if (state_before == AL_PLAYING)
                                alSourcePause(source);
                            watchdog_paused = true;
                            render_stalled.store(true, std::memory_order_release);
                        }
                    }

                    if (has_direction)
                    {
                        const float alpha = 1.0f - std::exp(-dt / kSmoothingSeconds);
                        smoothed_azimuth = wrap_angle(
                            smoothed_azimuth +
                            wrap_angle(target_azimuth - smoothed_azimuth) * alpha);
                        // OpenAL 听者朝 -Z、右为 +X。方位角 0 在正前方，+pi/2 在右侧。
                        alSource3f(source, AL_POSITION,
                                   std::sin(smoothed_azimuth), 0.0f,
                                   -std::cos(smoothed_azimuth));
                    }

                    ALint state = AL_STOPPED;
                    alGetSourcei(source, AL_SOURCE_STATE, &state);
                    const bool should_sound = new_frame ? frame.active : resume_after_disable;
                    if (should_sound && !manual_paused && !watchdog_paused &&
                        state == AL_PAUSED)
                    {
                        alSourcePlay(source);
                        state = AL_PLAYING;
                    }
                    else if (new_frame && !frame.active && state == AL_PLAYING)
                    {
                        alSourcePause(source);
                        state = AL_PAUSED;
                    }

                    if (state == AL_STOPPED)
                    {
                        // 自然播放结束；暂停状态是 AL_PAUSED，不会走到这里。
                        finished.store(true, std::memory_order_release);
                    }
                }
            }

            std::this_thread::sleep_for(kControlPeriod);
        }
    }
};

std::vector<std::string> SpatialAudioController::output_devices()
{
    std::vector<std::string> result;
    const bool can_enumerate =
        alcIsExtensionPresent(nullptr, "ALC_ENUMERATE_ALL_EXT") == ALC_TRUE;
    const ALCchar* names = alcGetString(
        nullptr, can_enumerate ? ALC_ALL_DEVICES_SPECIFIER : ALC_DEVICE_SPECIFIER);
    if (names == nullptr)
        return result;

    while (*names != '\0')
    {
        const std::string name(names);
        result.push_back(name);
        names += name.size() + 1;
    }
    return result;
}

SpatialAudioController::SpatialAudioController(std::string music_directory,
                                               const std::string& device_name)
    : impl_(std::make_unique<Impl>())
{
    impl_->initialize(std::move(music_directory), device_name);
}

SpatialAudioController::~SpatialAudioController() = default;

bool SpatialAudioController::hrtf_enabled() const noexcept
{
    return impl_->hrtf_enabled.load(std::memory_order_relaxed);
}

void SpatialAudioController::play(const std::string& name)
{
    impl_->play(name);
}

void SpatialAudioController::pause() noexcept
{
    std::lock_guard<std::mutex> lock(Impl::audio_mutex);
    impl_->manual_paused = true;
    if (impl_->source != 0 && impl_->context != nullptr &&
        alcMakeContextCurrent(impl_->context) == ALC_TRUE)
    {
        ALint state = AL_STOPPED;
        alGetSourcei(impl_->source, AL_SOURCE_STATE, &state);
        if (state == AL_PLAYING)
            alSourcePause(impl_->source);
        alcMakeContextCurrent(nullptr);
    }
}

void SpatialAudioController::resume() noexcept
{
    std::lock_guard<std::mutex> lock(Impl::audio_mutex);
    impl_->manual_paused = false;
    if (impl_->source != 0 && impl_->context != nullptr && impl_->render_active &&
        !impl_->watchdog_paused &&
        alcMakeContextCurrent(impl_->context) == ALC_TRUE)
    {
        ALint state = AL_STOPPED;
        alGetSourcei(impl_->source, AL_SOURCE_STATE, &state);
        if (state == AL_PAUSED)
            alSourcePlay(impl_->source);
        alcMakeContextCurrent(nullptr);
    }
}

bool SpatialAudioController::is_finished() const noexcept
{
    return impl_->finished.load(std::memory_order_acquire);
}

void SpatialAudioController::set_watchdog_timeout(std::chrono::milliseconds timeout) noexcept
{
    std::int64_t nanoseconds =
        std::chrono::duration_cast<std::chrono::nanoseconds>(timeout).count();
    if (nanoseconds < 0)
        nanoseconds = 0;
    impl_->watchdog_timeout_ns.store(nanoseconds, std::memory_order_release);
}

bool SpatialAudioController::is_render_stalled() const noexcept
{
    return impl_->render_stalled.load(std::memory_order_acquire);
}

void SpatialAudioController::postPose(float camera_x, float camera_y,
                                      float destination_x, float destination_y,
                                      bool active) noexcept
{
    impl_->mailbox.publish(camera_x, camera_y, destination_x, destination_y,
                           0.0f, active);
}

void SpatialAudioController::postPose(float camera_x, float camera_y,
                                      float destination_x, float destination_y,
                                      float camera_yaw_radians, bool active) noexcept
{
    impl_->mailbox.publish(camera_x, camera_y, destination_x, destination_y,
                           camera_yaw_radians, active);
}
