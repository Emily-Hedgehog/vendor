#pragma once

#include <chrono>
#include <memory>
#include <string>
#include <vector>

// 基于 OpenAL Soft HRTF 的 2D 场景空间音频播放器。
//
// 线程模型：
//   渲染线程      -> postPose(...)      只做无锁发布，每帧一次，立即返回
//   中间控制线程  -> 本类内部自动创建    读取最新位姿、平滑方向并更新 OpenAL 声源
//   OpenAL 音频线程 -> 后台混音并做 HRTF 双耳渲染
//
// 坐标约定：
//   世界坐标 x 向右、y 向前（摄像机默认朝向 +Y）。
//   如果摄像机有旋转，可调用 6 参数版 postPose 传入 yaw（弧度，绕竖直轴，
//   从 +Y 向 +X 方向为正），控制器会把世界方向转到听者坐标系。
//   二维场景中的所有声源都在水平面内；若只需要“左/右/前/后”环绕，这就够了。
//
// 支持的音频：与 high_level_player 相同的未压缩整数 PCM WAV。
// 为了得到稳定的点声源定位，立体声/多声道文件会在加载时下混为单声道。
class SpatialAudioController
{
public:
    // music_directory：曲库目录，不存在会自动创建。
    // device_name：OpenAL Soft 输出设备名；为空则使用系统默认设备。
    explicit SpatialAudioController(std::string music_directory,
                                    const std::string& device_name = {});
    ~SpatialAudioController();

    SpatialAudioController(const SpatialAudioController&) = delete;
    SpatialAudioController& operator=(const SpatialAudioController&) = delete;
    SpatialAudioController(SpatialAudioController&&) = delete;
    SpatialAudioController& operator=(SpatialAudioController&&) = delete;

    // 列出 OpenAL Soft 可用的输出设备名，可直接传给构造函数。
    static std::vector<std::string> output_devices();

    // 是否成功启用了 HRTF（失败时仍可播放，但只是普通立体声/声像）。
    bool hrtf_enabled() const noexcept;

    // 加载并从头播放 name（可以带或不带 .wav 扩展名）。
    // 仅在非渲染线程调用；会替换当前正在播放的歌曲。
    // 找不到歌曲、WAV 不支持或 OpenAL 出错时抛出 std::runtime_error。
    void play(const std::string& name);

    // 暂停/继续当前歌曲（可选的手动控制；active 布尔量也能控制出声与否）。
    void pause() noexcept;
    void resume() noexcept;

    // 当前歌曲是否已经自然播放结束。
    bool is_finished() const noexcept;

    // ===== 渲染心跳看门狗（默认启用，超时 500ms）=====
    //
    // 每次 postPose 都算一次心跳。如果渲染线程超过 timeout 没有发布新位姿
    // （例如渲染线程卡死、死循环或长时间阻塞），中间控制线程会自动暂停当前歌曲
    // 并保留播放进度；之后只要渲染线程恢复调用 postPose 且 active=true，
    // 音乐就会从原位置继续。
    // 传 <=0 可关闭看门狗；也可以调大阈值来容忍加载或着色器编译造成的长帧。
    void set_watchdog_timeout(std::chrono::milliseconds timeout) noexcept;

    // 当前是否因为渲染线程心跳超时而被自动暂停。
    bool is_render_stalled() const noexcept;

    // ===== 渲染线程唯一需要调用的接口，wait-free，无锁、不分配内存 =====
    //
    // camera_x / camera_y：摄像机（听者）世界坐标。
    // destination_x / destination_y：发声点世界坐标。
    // active：true 表示声源发声；false 表示暂停出声（保留进度）。
    //
    // 只需保存“最新一帧”，旧位姿会被自动覆盖，渲染线程不会等待音频线程。
    // 注意：最后一个参数是 active 状态而不是“有新数据”的提示。
    void postPose(float camera_x, float camera_y,
                  float destination_x, float destination_y,
                  bool active) noexcept;

    // 摄像机可旋转时使用：camera_yaw_radians 为当前朝向角（弧度）。
    void postPose(float camera_x, float camera_y,
                  float destination_x, float destination_y,
                  float camera_yaw_radians, bool active) noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
