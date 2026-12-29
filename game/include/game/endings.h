#pragma once
// ============================================================================
//  game/endings.h —— 结局与反转触发（接口）
//  对应《故事情节》大纲第五、六节：死亡、结局1（回魂）、虚假重生、天堂?地狱?。
// ============================================================================
#include "progress.h"

#include <string>
#include <vector>

namespace game {

// 结局类型
enum class EndingType {
    None,          // 尚未结局
    Death,         // 死亡：亡灵接触（距离=0），一滩血，灵魂抛弃主角离开
    EndingSoul,    // 结局1：亡灵是主角的灵魂（回魂）
    FalseRebirth,  // 虚假重生：测试完成但被困老宅，哀嚎
    HellReveal,    // 天堂？地狱？：画饼天堂实为地狱，"下一个就是你"
};

// 结局定义
struct EndingDef {
    EndingType type = EndingType::None;
    std::string title;
    std::string description;
};

// 虚假重生与最终反转的触发条件
struct TwistTriggers {
    bool requiresFullGrowth = true;    // 需集齐全部成长资料
    bool requiresFullVoice = true;     // 需集齐全部声音片段（杀人线索）
    bool requireEscapeBasement = true; // 虚假重生：需逃出地下室
    bool requireBreakStairs = true;    // 反转：需打通楼梯木板
};

// 结局管理接口
class EndingManager {
public:
    virtual ~EndingManager() = default;

    // 配置触发条件与结局文案
    virtual void configure(const TwistTriggers& triggers,
                           const std::vector<EndingDef>& defs) = 0;

    // 依据当前进度判定结局（触发后调用）
    virtual EndingType resolve(const ProgressState& progress) const = 0;

    // 触发类接口
    virtual void triggerDeath() = 0;         // 亡灵接触 -> 死亡
    virtual void triggerEndingSoul() = 0;    // 结局1（回魂）
    virtual void triggerFalseRebirth() = 0;  // 虚假重生
    virtual void triggerHellReveal() = 0;    // 天堂？地狱？（反转）

    virtual EndingType current() const = 0;
};

} // namespace game
