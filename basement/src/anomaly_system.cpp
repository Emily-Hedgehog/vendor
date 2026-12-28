#include "basement/anomaly_system.h"

#include "../../opengltest/include/json.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <set>
#include <sstream>
#include <utility>

namespace basement
{
namespace
{
constexpr std::uint32_t kSchemaVersion = 1;
constexpr double kValueEpsilon = 1.0e-9;

std::string require_string(const Json& object, const std::string& key,
                           const std::string& context)
{
    if (!object.contains(key) || !object[key].isString())
        throw BasementConfigError(context + " 缺少字符串字段：" + key);
    return object[key].string();
}

std::string optional_string(const Json& object, const std::string& key,
                            const std::string& fallback,
                            const std::string& context)
{
    if (!object.contains(key) || object[key].isNull())
        return fallback;
    if (!object[key].isString())
        throw BasementConfigError(context + " 字段应为字符串：" + key);
    return object[key].string();
}

std::size_t require_size(const Json& object, const std::string& key,
                         const std::string& context)
{
    if (!object.contains(key) || !object[key].isNumber())
        throw BasementConfigError(context + " 缺少数值字段：" + key);
    const double value = object[key].number();
    if (!std::isfinite(value) || value < 0.0 ||
        value > static_cast<double>(std::numeric_limits<std::size_t>::max()) ||
        std::floor(value) != value)
        throw BasementConfigError(context + " 字段应为非负整数：" + key);
    return static_cast<std::size_t>(value);
}

double optional_number(const Json& object, const std::string& key,
                       double fallback, const std::string& context)
{
    if (!object.contains(key) || object[key].isNull())
        return fallback;
    if (!object[key].isNumber())
        throw BasementConfigError(context + " 字段应为数值：" + key);
    const double value = object[key].number();
    if (!std::isfinite(value))
        throw BasementConfigError(context + " 数值必须有限：" + key);
    return value;
}

std::vector<std::string> optional_string_array(const Json& object, const std::string& key,
                                                const std::string& context)
{
    std::vector<std::string> result;
    if (!object.contains(key) || object[key].isNull())
        return result;
    if (!object[key].isArray())
        throw BasementConfigError(context + " 字段应为字符串数组：" + key);
    for (const Json& value : object[key].array())
    {
        if (!value.isString())
            throw BasementConfigError(context + " 数组元素应为字符串：" + key);
        result.push_back(value.string());
    }
    return result;
}

AnomalyCategory parse_category(const std::string& text)
{
    if (text == "electrical") return AnomalyCategory::Electrical;
    if (text == "object_displacement") return AnomalyCategory::ObjectDisplacement;
    if (text == "communication") return AnomalyCategory::Communication;
    if (text == "access_lock") return AnomalyCategory::AccessLock;
    if (text == "media_playback") return AnomalyCategory::MediaPlayback;
    if (text == "photo_evidence") return AnomalyCategory::PhotoEvidence;
    if (text == "timepiece") return AnomalyCategory::Timepiece;
    if (text == "environmental") return AnomalyCategory::Environmental;
    throw BasementConfigError("未知异常分类：" + text);
}

PuzzleActionType parse_action(const std::string& text)
{
    if (text == "collect_part") return PuzzleActionType::CollectPart;
    if (text == "install_part") return PuzzleActionType::InstallPart;
    if (text == "place_object") return PuzzleActionType::PlaceObject;
    if (text == "dial_number") return PuzzleActionType::DialNumber;
    if (text == "collect_fragment") return PuzzleActionType::CollectFragment;
    if (text == "unlock_code") return PuzzleActionType::UnlockCode;
    if (text == "tune_frequency") return PuzzleActionType::TuneFrequency;
    if (text == "take_photo") return PuzzleActionType::TakePhoto;
    if (text == "set_clock") return PuzzleActionType::SetClock;
    if (text == "wind_crank") return PuzzleActionType::WindCrank;
    if (text == "capture_sound") return PuzzleActionType::CaptureSound;
    if (text == "insert_tape") return PuzzleActionType::InsertTape;
    throw BasementConfigError("未知谜题动作：" + text);
}

bool is_numeric_action(PuzzleActionType type) noexcept
{
    return type == PuzzleActionType::TuneFrequency || type == PuzzleActionType::SetClock;
}

bool is_digit_code_action(PuzzleActionType type) noexcept
{
    return type == PuzzleActionType::DialNumber || type == PuzzleActionType::UnlockCode;
}

std::string digits_only(const std::string& text)
{
    std::string result;
    for (unsigned char ch : text)
        if (std::isdigit(ch))
            result.push_back(static_cast<char>(ch));
    return result;
}

bool payload_matches(const PuzzleStepDefinition& step, const PuzzleAction& action)
{
    if (step.action != action.type)
        return false;
    if (is_numeric_action(step.action))
    {
        if (!std::isfinite(action.value) || step.key != action.key)
            return false;
        return std::abs(action.value - step.value) <= step.tolerance + kValueEpsilon;
    }
    if (is_digit_code_action(step.action))
        return !step.key.empty() && digits_only(action.key) == digits_only(step.key);
    return !step.key.empty() && action.key == step.key;
}
} // namespace

const char* to_string(AnomalyCategory category) noexcept
{
    switch (category)
    {
    case AnomalyCategory::Electrical: return "electrical";
    case AnomalyCategory::ObjectDisplacement: return "object_displacement";
    case AnomalyCategory::Communication: return "communication";
    case AnomalyCategory::AccessLock: return "access_lock";
    case AnomalyCategory::MediaPlayback: return "media_playback";
    case AnomalyCategory::PhotoEvidence: return "photo_evidence";
    case AnomalyCategory::Timepiece: return "timepiece";
    case AnomalyCategory::Environmental: return "environmental";
    }
    return "unknown";
}

const char* to_string(PuzzleActionType type) noexcept
{
    switch (type)
    {
    case PuzzleActionType::CollectPart: return "collect_part";
    case PuzzleActionType::InstallPart: return "install_part";
    case PuzzleActionType::PlaceObject: return "place_object";
    case PuzzleActionType::DialNumber: return "dial_number";
    case PuzzleActionType::CollectFragment: return "collect_fragment";
    case PuzzleActionType::UnlockCode: return "unlock_code";
    case PuzzleActionType::TuneFrequency: return "tune_frequency";
    case PuzzleActionType::TakePhoto: return "take_photo";
    case PuzzleActionType::SetClock: return "set_clock";
    case PuzzleActionType::WindCrank: return "wind_crank";
    case PuzzleActionType::CaptureSound: return "capture_sound";
    case PuzzleActionType::InsertTape: return "insert_tape";
    }
    return "unknown";
}

const char* to_string(AnomalyStatus status) noexcept
{
    switch (status)
    {
    case AnomalyStatus::Locked: return "locked";
    case AnomalyStatus::Active: return "active";
    case AnomalyStatus::Resolved: return "resolved";
    }
    return "unknown";
}

BasementConfig parse_basement_config_text(const std::string& jsonText,
                                           const std::string& sourceName)
{
    try
    {
        const Json root = Json::parseText(jsonText, sourceName);
        if (!root.isObject())
            throw BasementConfigError("配置根节点必须是对象");
        BasementConfig config;
        config.schemaVersion = static_cast<std::uint32_t>(
            require_size(root, "schemaVersion", "配置"));
        if (config.schemaVersion != kSchemaVersion)
            throw BasementConfigError("不支持的 schemaVersion");
        if (!root.contains("anomalies") || !root["anomalies"].isArray())
            throw BasementConfigError("缺少 anomalies 数组");
        config.taskRequiredAnomalies =
            optional_string_array(root, "taskRequiredAnomalies", "配置");

        std::size_t index = 0;
        for (const Json& entry : root["anomalies"].array())
        {
            const std::string context = "anomalies[" + std::to_string(index++) + "]";
            if (!entry.isObject())
                throw BasementConfigError(context + " 必须是对象");
            AnomalyDefinition anomaly;
            anomaly.id = require_string(entry, "id", context);
            anomaly.name = require_string(entry, "name", context);
            anomaly.category = parse_category(require_string(entry, "category", context));
            anomaly.description = require_string(entry, "description", context);
            anomaly.rewardItemId = require_string(entry, "rewardItemId", context);

            if (entry.contains("trigger") && !entry["trigger"].isNull())
            {
                if (!entry["trigger"].isObject())
                    throw BasementConfigError(context + " trigger 必须是对象");
                const Json& trigger = entry["trigger"];
                anomaly.trigger.requiredCompleted =
                    optional_string_array(trigger, "requires", context + ".trigger");
                if (trigger.contains("minimumResolved"))
                    anomaly.trigger.minimumResolvedAnomalies =
                        require_size(trigger, "minimumResolved", context + ".trigger");
            }

            if (!entry.contains("steps") || !entry["steps"].isArray() ||
                entry["steps"].array().empty())
                throw BasementConfigError(context + " 至少需要一个解谜步骤");
            std::size_t stepIndex = 0;
            for (const Json& stepJson : entry["steps"].array())
            {
                const std::string stepContext =
                    context + ".steps[" + std::to_string(stepIndex++) + "]";
                if (!stepJson.isObject())
                    throw BasementConfigError(stepContext + " 必须是对象");
                PuzzleStepDefinition step;
                step.id = require_string(stepJson, "id", stepContext);
                step.action = parse_action(require_string(stepJson, "action", stepContext));
                step.key = optional_string(stepJson, "key", "", stepContext);
                step.value = optional_number(stepJson, "value", 0.0, stepContext);
                step.tolerance = optional_number(stepJson, "tolerance", 0.0, stepContext);
                step.prerequisites =
                    optional_string_array(stepJson, "requires", stepContext);
                step.hint = optional_string(stepJson, "hint", "", stepContext);
                anomaly.steps.push_back(std::move(step));
            }
            config.anomalies.push_back(std::move(anomaly));
        }
        return config;
    }
    catch (const BasementConfigError&)
    {
        throw;
    }
    catch (const std::exception& e)
    {
        throw BasementConfigError(std::string("解析地下室配置失败（") + sourceName + "）：" + e.what());
    }
}

BasementConfig load_basement_config_file(const std::string& path)
{
    try
    {
        std::ifstream input(std::filesystem::u8path(path), std::ios::binary);
        if (!input)
            throw BasementConfigError("无法打开地下室配置：" + path);
        std::ostringstream buffer;
        buffer << input.rdbuf();
        return parse_basement_config_text(buffer.str(), path);
    }
    catch (const BasementConfigError&)
    {
        throw;
    }
    catch (const std::exception& e)
    {
        throw BasementConfigError(std::string("读取地下室配置失败（") + path + "）：" + e.what());
    }
}

BasementAnomalySystem::BasementAnomalySystem(BasementConfig config,
                                             exploration::ExplorationService& exploration)
    : config_(std::move(config)), exploration_(&exploration)
{
    validate_config();
    definitions_ = config_.anomalies;
    for (std::size_t i = 0; i < definitions_.size(); ++i)
    {
        index_.emplace(definitions_[i].id, i);
        states_.push_back({definitions_[i].id, AnomalyStatus::Locked, {}, 0});
        usedRewards_.insert(definitions_[i].rewardItemId);
    }
}

void BasementAnomalySystem::validate_config() const
{
    if (config_.schemaVersion != kSchemaVersion)
        throw BasementConfigError("不支持的 schemaVersion");
    if (config_.anomalies.empty())
        throw BasementConfigError("anomalies 不能为空");
    if (exploration_ == nullptr)
        throw BasementConfigError("必须提供 ExplorationService 以回收记忆线索");

    std::set<AnomalyId> ids;
    std::set<exploration::ItemId> rewards;
    for (const auto& anomaly : config_.anomalies)
    {
        const std::string context = "异常 " + anomaly.id;
        if (anomaly.id.empty())
            throw BasementConfigError("异常 ID 不能为空");
        if (!ids.insert(anomaly.id).second)
            throw BasementConfigError("异常 ID 重复：" + anomaly.id);
        if (anomaly.name.empty() || anomaly.description.empty())
            throw BasementConfigError(context + " 的名称/描述不能为空");
        if (anomaly.rewardItemId.empty())
            throw BasementConfigError(context + " 缺少 rewardItemId");
        if (!rewards.insert(anomaly.rewardItemId).second)
            throw BasementConfigError("多个异常不能绑定同一奖励：" + anomaly.rewardItemId);

        const exploration::ItemDefinition* reward =
            exploration_->catalog().find(anomaly.rewardItemId);
        if (reward == nullptr)
            throw BasementConfigError(context + " 的奖励不在探索物品目录中：" + anomaly.rewardItemId);
        if (reward->category != exploration::ItemCategory::MemoryClue)
            throw BasementConfigError(context + " 的奖励必须是 MemoryClue：" + anomaly.rewardItemId);
        if (reward->audioCue.empty())
            throw BasementConfigError(context + " 的奖励缺少 audioCue");
        if (reward->chapter != exploration::Chapter::Sealed)
            throw BasementConfigError(context + " 的奖励必须属于第二章《封存》");

        std::set<StepId> stepIds;
        std::unordered_map<StepId, std::size_t> stepIndex;
        for (const auto& step : anomaly.steps)
        {
            if (step.id.empty() || !stepIds.insert(step.id).second)
                throw BasementConfigError(context + " 的步骤 ID 为空或重复");
            stepIndex.emplace(step.id, stepIndex.size());
            if (step.key.empty())
                throw BasementConfigError(context + " 步骤 " + step.id + " 缺少 key");
            if (step.hint.empty())
                throw BasementConfigError(context + " 步骤 " + step.id + " 缺少 hint");
            if (is_numeric_action(step.action))
            {
                if (!std::isfinite(step.value) || step.tolerance < 0.0 || !std::isfinite(step.tolerance))
                    throw BasementConfigError(context + " 步骤 " + step.id + " 的数值/容差无效");
                if (step.action == PuzzleActionType::SetClock &&
                    (step.value < 0.0 || step.value >= 1440.0 || std::floor(step.value) != step.value))
                    throw BasementConfigError(context + " 的 SetClock 目标必须是 0~1439 的分钟数");
                if (step.action == PuzzleActionType::TuneFrequency && step.value <= 0.0)
                    throw BasementConfigError(context + " 的 TuneFrequency 目标必须大于 0");
            }
            if (is_digit_code_action(step.action) && digits_only(step.key).empty())
                throw BasementConfigError(context + " 步骤 " + step.id + " 的密码必须包含数字");
        }
        // 同异常内步骤前置关系必须是 DAG。
        std::vector<int> indegree(anomaly.steps.size(), 0);
        std::vector<std::vector<std::size_t>> edges(anomaly.steps.size());
        for (std::size_t i = 0; i < anomaly.steps.size(); ++i)
        {
            for (const auto& prerequisite : anomaly.steps[i].prerequisites)
            {
                const auto found = stepIndex.find(prerequisite);
                if (found == stepIndex.end() || prerequisite == anomaly.steps[i].id)
                    throw BasementConfigError(context + " 步骤 " + anomaly.steps[i].id +
                                              " 引用了无效前置步骤：" + prerequisite);
                edges[found->second].push_back(i);
                ++indegree[i];
            }
        }
        std::size_t visited = 0;
        std::vector<std::size_t> queue;
        for (std::size_t i = 0; i < indegree.size(); ++i)
            if (indegree[i] == 0) queue.push_back(i);
        for (std::size_t head = 0; head < queue.size(); ++head)
        {
            ++visited;
            for (std::size_t next : edges[queue[head]])
                if (--indegree[next] == 0) queue.push_back(next);
        }
        if (visited != anomaly.steps.size())
            throw BasementConfigError(context + " 的解谜步骤存在循环依赖");
    }

    // 异常之间的依赖边必须是 DAG，且至少有一个无前置的根异常。
    std::unordered_map<AnomalyId, std::vector<AnomalyId>> edges;
    std::size_t roots = 0;
    const std::size_t total = config_.anomalies.size();
    for (const auto& anomaly : config_.anomalies)
    {
        if (anomaly.trigger.minimumResolvedAnomalies > total - 1)
            throw BasementConfigError("异常 " + anomaly.id + " 的 minimumResolved 无法达到");
        if (anomaly.trigger.requiredCompleted.empty() &&
            anomaly.trigger.minimumResolvedAnomalies == 0)
            ++roots;
        for (const auto& prerequisite : anomaly.trigger.requiredCompleted)
        {
            if (prerequisite == anomaly.id || ids.find(prerequisite) == ids.end())
                throw BasementConfigError("异常 " + anomaly.id + " 引用了无效前置异常：" + prerequisite);
            edges[prerequisite].push_back(anomaly.id);
        }
    }
    if (roots == 0)
        throw BasementConfigError("异常依赖图没有根节点，地下室将无法开始");

    std::unordered_map<AnomalyId, int> color;
    std::function<void(const AnomalyId&)> dfs = [&](const AnomalyId& id) {
        color[id] = 1;
        for (const auto& next : edges[id])
        {
            if (color[next] == 1)
                throw BasementConfigError("异常前置依赖存在循环：" + id + " -> " + next);
            if (color[next] == 0)
                dfs(next);
        }
        color[id] = 2;
    };
    for (const auto& anomaly : config_.anomalies)
        if (color[anomaly.id] == 0)
            dfs(anomaly.id);

    if (config_.taskRequiredAnomalies.empty())
        throw BasementConfigError("taskRequiredAnomalies 不能为空");
    std::set<AnomalyId> required;
    for (const auto& id : config_.taskRequiredAnomalies)
    {
        if (ids.find(id) == ids.end() || !required.insert(id).second)
            throw BasementConfigError("taskRequiredAnomalies 引用未知或重复异常：" + id);
    }
}

const AnomalyDefinition* BasementAnomalySystem::definition(const AnomalyId& id) const noexcept
{
    const auto it = index_.find(id);
    return it == index_.end() ? nullptr : &definitions_[it->second];
}

const AnomalyRuntimeState* BasementAnomalySystem::state(const AnomalyId& id) const noexcept
{
    const auto it = index_.find(id);
    return it == index_.end() ? nullptr : &states_[it->second];
}

void BasementAnomalySystem::enterBasement()
{
    if (entered_)
        return;
    entered_ = true;
    events_.push_back({BasementEventType::Entered, "", "", "进入地下室，异常开始出现。"});
    activateEligible();
}

bool BasementAnomalySystem::stepCompleted(const AnomalyRuntimeState& state,
                                          const StepId& id) const noexcept
{
    return std::find(state.completedSteps.begin(), state.completedSteps.end(), id) !=
           state.completedSteps.end();
}

bool BasementAnomalySystem::allStepsCompleted(const AnomalyDefinition& definition,
                                              const AnomalyRuntimeState& state) const noexcept
{
    return state.completedSteps.size() == definition.steps.size();
}

void BasementAnomalySystem::activateEligible()
{
    if (!entered_)
        return;
    const std::size_t resolved = resolvedCount();
    for (std::size_t i = 0; i < definitions_.size(); ++i)
    {
        const AnomalyDefinition& definition = definitions_[i];
        AnomalyRuntimeState& state = states_[i];
        if (state.status != AnomalyStatus::Locked)
            continue;
        if (resolved < definition.trigger.minimumResolvedAnomalies)
            continue;
        bool ready = true;
        for (const auto& prerequisite : definition.trigger.requiredCompleted)
        {
            const auto found = index_.find(prerequisite);
            if (found == index_.end() || states_[found->second].status != AnomalyStatus::Resolved)
            {
                ready = false;
                break;
            }
        }
        if (!ready)
            continue;
        state.status = AnomalyStatus::Active;
        events_.push_back({BasementEventType::AnomalyActivated, definition.id, "",
                           "异常出现：" + definition.name});
    }
}

std::string BasementAnomalySystem::hintFor(const AnomalyDefinition& definition,
                                           const AnomalyRuntimeState& state) const
{
    switch (state.status)
    {
    case AnomalyStatus::Locked:
        return "异常尚未触发：请先解决其他异常。";
    case AnomalyStatus::Resolved:
        return "异常已解决：「" + definition.name + "」不会再次触发。";
    case AnomalyStatus::Active:
        break;
    }
    if (allStepsCompleted(definition, state))
        return "谜题已完成，等待回收记忆声片。";
    for (const auto& step : definition.steps)
    {
        if (stepCompleted(state, step.id))
            continue;
        bool ready = true;
        for (const auto& prerequisite : step.prerequisites)
        {
            if (!stepCompleted(state, prerequisite))
            {
                ready = false;
                break;
            }
        }
        if (ready)
            return step.hint;
    }
    return "请继续调查这个异常。";
}

std::string BasementAnomalySystem::currentHint(const AnomalyId& anomalyId) const
{
    const AnomalyDefinition* def = definition(anomalyId);
    const AnomalyRuntimeState* runtime = state(anomalyId);
    if (def == nullptr || runtime == nullptr)
        return "未知异常。";
    return hintFor(*def, *runtime);
}

ActionResult BasementAnomalySystem::finishReward(const AnomalyDefinition& definition,
                                                AnomalyRuntimeState& state)
{
    ActionResult result;
    result.anomalyId = definition.id;

    exploration::InteractionCandidate candidate;
    candidate.interactableId = "basement_reward:" + definition.id;
    candidate.itemId = definition.rewardItemId;
    candidate.enabled = true;
    candidate.visible = true;
    const exploration::PickupResult pickup = exploration_->pickUp(candidate);
    if (pickup.status == exploration::PickupStatus::InventoryFull)
    {
        result.status = ActionStatus::RewardInventoryFull;
        result.message = "谜题已完成，但背包已满，无法回收记忆声片；腾出空间后重试。";
        result.nextHint = hintFor(definition, state);
        return result;
    }
    if (pickup.status == exploration::PickupStatus::PersistenceFailed)
    {
        result.status = ActionStatus::RewardPersistenceFailed;
        result.message = "谜题已完成，但存档失败，记忆声片尚未回收；请重试。";
        result.nextHint = hintFor(definition, state);
        return result;
    }
    if (pickup.status != exploration::PickupStatus::Success &&
        pickup.status != exploration::PickupStatus::AlreadyCollected)
        throw std::logic_error("地下室奖励配置与探索模块不一致：" + definition.rewardItemId);

    const bool wasComplete = taskComplete();
    state.status = AnomalyStatus::Resolved;
    events_.push_back({BasementEventType::AnomalyResolved, definition.id, "",
                       "异常已解决：" + definition.name});
    result.status = ActionStatus::AnomalyResolved;
    const exploration::ItemDefinition* reward =
        exploration_->catalog().find(definition.rewardItemId);
    result.message = "已解决「" + definition.name + "」，回收记忆声片「" +
                     (reward == nullptr ? definition.rewardItemId : reward->name) + "」。";

    const bool complete = taskComplete();
    if (!wasComplete && complete)
    {
        events_.push_back({BasementEventType::TaskCompleted, definition.id, "",
                           "地下室所有异常已解决，最深的记忆已经找回。"});
        events_.push_back({BasementEventType::EscapeUnlocked, definition.id, "",
                           "地下室出口解锁，可以逃离。"});
    }
    activateEligible();
    return result;
}

ActionResult BasementAnomalySystem::perform(const PuzzleAction& action)
{
    ActionResult result;
    result.anomalyId = action.anomalyId;
    if (!entered_)
    {
        result.status = ActionStatus::NotEntered;
        result.message = "尚未进入地下室。";
        return result;
    }
    const AnomalyDefinition* def = definition(action.anomalyId);
    const AnomalyRuntimeState* runtime = state(action.anomalyId);
    if (def == nullptr || runtime == nullptr)
    {
        result.status = ActionStatus::UnknownAnomaly;
        result.message = "未知异常：" + action.anomalyId;
        return result;
    }
    AnomalyRuntimeState& state = states_[index_.at(action.anomalyId)];
    if (state.status == AnomalyStatus::Resolved)
    {
        result.status = ActionStatus::AlreadyResolved;
        result.message = "异常已解决，不会重复触发或重复发放奖励。";
        return result;
    }
    if (state.status == AnomalyStatus::Locked)
    {
        result.status = ActionStatus::NotActive;
        result.message = "异常尚未触发：前置条件未满足。";
        result.nextHint = hintFor(*def, state);
        return result;
    }
    // 上次步骤已完成但奖励未入库：任意针对该异常的再次操作先重试回收。
    if (allStepsCompleted(*def, state))
        return finishReward(*def, state);

    const PuzzleStepDefinition* matched = nullptr;
    bool matchedCompleted = false;
    bool prerequisiteMissing = false;
    for (const auto& step : def->steps)
    {
        if (!payload_matches(step, action))
            continue;
        if (stepCompleted(state, step.id))
        {
            matchedCompleted = true;
            continue;
        }
        bool ready = true;
        for (const auto& prerequisite : step.prerequisites)
        {
            if (!stepCompleted(state, prerequisite))
            {
                ready = false;
                break;
            }
        }
        if (!ready)
        {
            prerequisiteMissing = true;
            continue;
        }
        matched = &step;
        break;
    }
    if (matched == nullptr)
    {
        if (matchedCompleted && !prerequisiteMissing)
        {
            result.status = ActionStatus::AlreadyCompletedStep;
            result.message = "这一步已经完成，无需重复操作。";
        }
        else if (prerequisiteMissing)
        {
            result.status = ActionStatus::PrerequisiteMissing;
            result.message = "这一步的前置操作尚未完成。";
        }
        else
        {
            ++state.failedAttempts;
            result.status = ActionStatus::WrongAction;
            result.message = "操作无效：线索或数值不匹配，可以继续尝试。";
        }
        result.nextHint = hintFor(*def, state);
        return result;
    }

    state.completedSteps.push_back(matched->id);
    result.stepId = matched->id;
    events_.push_back({BasementEventType::StepCompleted, def->id, matched->id,
                       "异常步骤完成：" + matched->id});
    if (allStepsCompleted(*def, state))
        return finishReward(*def, state);

    result.status = ActionStatus::StepCompleted;
    result.message = "已完成「" + def->name + "」的一步，继续处理剩余机关。";
    result.nextHint = hintFor(*def, state);
    return result;
}

ActionResult BasementAnomalySystem::retryReward(const AnomalyId& anomalyId)
{
    ActionResult result;
    result.anomalyId = anomalyId;
    if (!entered_)
    {
        result.status = ActionStatus::NotEntered;
        result.message = "尚未进入地下室。";
        return result;
    }
    const AnomalyDefinition* def = definition(anomalyId);
    const AnomalyRuntimeState* runtime = state(anomalyId);
    if (def == nullptr || runtime == nullptr)
    {
        result.status = ActionStatus::UnknownAnomaly;
        result.message = "未知异常：" + anomalyId;
        return result;
    }
    AnomalyRuntimeState& state = states_[index_.at(anomalyId)];
    if (state.status == AnomalyStatus::Resolved)
    {
        result.status = ActionStatus::AlreadyResolved;
        result.message = "奖励已经领取。";
        return result;
    }
    if (state.status != AnomalyStatus::Active || !allStepsCompleted(*def, state))
    {
        result.status = ActionStatus::NotActive;
        result.message = "异常尚未完成到可领取奖励的状态。";
        result.nextHint = hintFor(*def, state);
        return result;
    }
    return finishReward(*def, state);
}

std::vector<AnomalyId> BasementAnomalySystem::activeAnomalies() const
{
    std::vector<AnomalyId> ids;
    for (const auto& state : states_)
        if (state.status == AnomalyStatus::Active)
            ids.push_back(state.id);
    return ids;
}

std::vector<AnomalyRuntimeState> BasementAnomalySystem::states() const
{
    return states_;
}

std::size_t BasementAnomalySystem::resolvedCount() const noexcept
{
    std::size_t count = 0;
    for (const auto& state : states_)
        if (state.status == AnomalyStatus::Resolved)
            ++count;
    return count;
}

bool BasementAnomalySystem::taskComplete() const noexcept
{
    for (const auto& id : config_.taskRequiredAnomalies)
    {
        const auto found = index_.find(id);
        if (found == index_.end() || states_[found->second].status != AnomalyStatus::Resolved)
            return false;
    }
    return true;
}

EscapeOutcome BasementAnomalySystem::attemptEscape(bool atExitZone)
{
    EscapeOutcome outcome;
    if (!entered_)
    {
        outcome.status = EscapeStatus::NotEntered;
        outcome.message = "尚未进入地下室，无法逃离。";
        return outcome;
    }
    if (escaped_)
    {
        outcome.status = EscapeStatus::AlreadyEscaped;
        outcome.message = "已经逃出地下室。";
        return outcome;
    }
    if (!taskComplete())
    {
        outcome.status = EscapeStatus::TaskIncomplete;
        std::string missing;
        for (const auto& id : config_.taskRequiredAnomalies)
        {
            const auto found = index_.find(id);
            if (found != index_.end() && states_[found->second].status != AnomalyStatus::Resolved)
            {
                if (!missing.empty()) missing += "、";
                const auto* def = definition(id);
                missing += def == nullptr ? id : def->name;
            }
        }
        outcome.message = "地下室任务尚未完成，仍缺少：" + missing;
        return outcome;
    }
    if (!atExitZone)
    {
        outcome.status = EscapeStatus::NotAtExitZone;
        outcome.message = "出口已解锁，请先到达地下室出口。";
        return outcome;
    }
    escaped_ = true;
    outcome.status = EscapeStatus::Success;
    outcome.message = "逃出地下室：游戏测试完成。";
    events_.push_back({BasementEventType::Escaped, "", "", outcome.message});
    return outcome;
}

std::vector<BasementEvent> BasementAnomalySystem::drainEvents()
{
    std::vector<BasementEvent> result;
    result.swap(events_);
    return result;
}

void BasementAnomalySystem::reset() noexcept
{
    for (auto& state : states_)
    {
        state.status = AnomalyStatus::Locked;
        state.completedSteps.clear();
        state.failedAttempts = 0;
    }
    entered_ = false;
    escaped_ = false;
    events_.clear();
}
} // namespace basement
