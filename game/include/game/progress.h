#pragma once
// ============================================================================
//  game/progress.h —— 成长资料 / 声音片段 / 异常 进度（接口）
//  对应《故事情节》大纲第三节：一楼成长资料、地下室声音片段（杀人线索）与异常。
// ============================================================================
#include <string>
#include <vector>

namespace game {

// 成长资料：一楼的小时候生活痕迹，提交给游戏测试
struct GrowthMaterial {
    std::string id;         // 唯一 id
    std::string name;       // 名称（照片/涂鸦/玩具…）
    std::string chapterId;  // 归属章节（一楼）
    bool collected = false;
};

// 声音片段：地下室异常里储存的声音，承载杀人线索
struct VoiceFragment {
    std::string id;
    std::string name;       // 惨叫 / 没人接的电话 …
    std::string anomalyId;  // 归属异常
    bool collected = false;
};

// 异常：地下室待处理事件
struct Anomaly {
    std::string id;
    std::string name;       // 东西位移 / 电闸损坏 / 门打不开 …
    bool resolved = false;
};

// 进度状态（纯数据，可直接写入存档）
struct ProgressState {
    std::vector<GrowthMaterial> growthMaterials;
    std::vector<VoiceFragment> voiceFragments;
    std::vector<Anomaly> anomalies;
};

// 进度管理接口
class ProgressManager {
public:
    virtual ~ProgressManager() = default;

    // 用初始清单初始化（定义全部成长资料/声音片段/异常）
    virtual void reset(const ProgressState& initial) = 0;

    // 收集/处理；返回是否为新（重复返回 false）
    virtual bool collectGrowth(const std::string& id) = 0;
    virtual bool collectVoiceFragment(const std::string& id) = 0;
    virtual bool resolveAnomaly(const std::string& id) = 0;

    virtual bool hasGrowth(const std::string& id) const = 0;
    virtual bool hasVoiceFragment(const std::string& id) const = 0;
    virtual bool isAnomalyResolved(const std::string& id) const = 0;

    // 已收集/处理 与 总数
    virtual int collectedGrowth() const = 0;
    virtual int totalGrowth() const = 0;
    virtual int collectedVoiceFragments() const = 0;
    virtual int totalVoiceFragments() const = 0;
    virtual int resolvedAnomalies() const = 0;
    virtual int totalAnomalies() const = 0;

    virtual const ProgressState& state() const = 0;
};

} // namespace game
