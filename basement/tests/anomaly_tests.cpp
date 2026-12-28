#include "basement/anomaly_system.h"

#include <cmath>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

using namespace basement;
using exploration::ExplorationConfig;
using exploration::ExplorationService;
using exploration::MemoryExplorationRepository;

namespace
{
int gChecks = 0;
int gFailures = 0;

void check(bool condition, const std::string& what)
{
    ++gChecks;
    if (!condition)
    {
        ++gFailures;
        std::cout << "[FAIL] " << what << std::endl;
    }
}

PuzzleAction action(const AnomalyId& anomalyId, PuzzleActionType type,
                    const std::string& key = "", double value = 0.0)
{
    return {anomalyId, type, key, value};
}

bool has_event(const std::vector<BasementEvent>& events, BasementEventType type,
               const AnomalyId& anomalyId = {})
{
    for (const auto& event : events)
        if (event.type == type && (anomalyId.empty() || event.anomalyId == anomalyId))
            return true;
    return false;
}

int count_events(const std::vector<BasementEvent>& events, BasementEventType type)
{
    int count = 0;
    for (const auto& event : events)
        if (event.type == type) ++count;
    return count;
}

ActionResult expect_step(BasementAnomalySystem& system, const PuzzleAction& a,
                         const std::string& label)
{
    const ActionResult r = system.perform(a);
    check(r.status == ActionStatus::StepCompleted, label + " -> StepCompleted (" + r.message + ")");
    return r;
}

ActionResult expect_resolved(BasementAnomalySystem& system, const PuzzleAction& a,
                             const std::string& label)
{
    const ActionResult r = system.perform(a);
    check(r.status == ActionStatus::AnomalyResolved, label + " -> AnomalyResolved (" + r.message + ")");
    return r;
}

void test_config(const std::string& basementConfig, const std::string& collectibleConfig)
{
    const ExplorationConfig ec = exploration::load_config_file(collectibleConfig);
    BasementConfig config = load_basement_config_file(basementConfig);
    check(config.anomalies.size() == 11, "11 anomaly definitions");
    check(config.taskRequiredAnomalies.size() == 11, "task requires all 11 anomalies");
    std::set<AnomalyId> ids;
    for (const auto& anomaly : config.anomalies)
    {
        check(ids.insert(anomaly.id).second, "unique anomaly id " + anomaly.id);
        check(!anomaly.steps.empty(), "has puzzle steps " + anomaly.id);
        check(anomaly.rewardItemId.rfind("sound_", 0) == 0 ||
              anomaly.rewardItemId == "clue_music_box" ||
              anomaly.rewardItemId == "clue_stopped_clock",
              "reward is a sealed-chapter memory clue " + anomaly.id);
    }
    check(ids.count("breaker") && ids.count("furniture_shift") &&
          ids.count("phone_ringing") && ids.count("storage_locked") &&
          ids.count("radio_auto") && ids.count("photo_changed") &&
          ids.count("clock_stopped") && ids.count("confession_tape"),
          "all suggested events represented");
    const std::string categories[] = {
        "electrical", "object_displacement", "communication", "access_lock",
        "media_playback", "photo_evidence", "timepiece", "environmental"};
    for (const auto& expected : categories)
    {
        bool found = false;
        for (const auto& anomaly : config.anomalies)
            if (std::string(to_string(anomaly.category)) == expected) found = true;
        check(found, std::string("category represented: ") + expected);
    }

    ExplorationService exploration(ec);
    BasementConfig bad = config;
    bad.anomalies[0].rewardItemId = "missing_clue";
    bool threw = false;
    try { BasementAnomalySystem system(bad, exploration); }
    catch (const BasementConfigError&) { threw = true; }
    check(threw, "unknown reward rejected");

    bad = config;
    bad.anomalies[1].rewardItemId = bad.anomalies[0].rewardItemId;
    threw = false;
    try { BasementAnomalySystem system(bad, exploration); }
    catch (const BasementConfigError&) { threw = true; }
    check(threw, "duplicate reward rejected");

    bad = config;
    bad.anomalies[0].steps[0].prerequisites = {bad.anomalies[0].steps[1].id};
    threw = false;
    try { BasementAnomalySystem system(bad, exploration); }
    catch (const BasementConfigError&) { threw = true; }
    check(threw, "cyclic puzzle steps rejected");

    bad = config;
    for (auto& anomaly : bad.anomalies)
        anomaly.trigger = {};
    bad.anomalies[1].trigger.requiredCompleted = {bad.anomalies[0].id};
    bad.anomalies[0].trigger.requiredCompleted = {bad.anomalies[1].id};
    threw = false;
    try { BasementAnomalySystem system(bad, exploration); }
    catch (const BasementConfigError&) { threw = true; }
    check(threw, "cyclic anomaly dependency rejected");

    bad = config;
    bad.taskRequiredAnomalies.clear();
    threw = false;
    try { BasementAnomalySystem system(bad, exploration); }
    catch (const BasementConfigError&) { threw = true; }
    check(threw, "empty completion rule rejected");

    bad = config;
    bad.anomalies[0].rewardItemId = "photo_childhood";
    threw = false;
    try { BasementAnomalySystem system(bad, exploration); }
    catch (const BasementConfigError&) { threw = true; }
    check(threw, "growth material cannot be anomaly reward");

    threw = false;
    try { (void)parse_basement_config_text(R"({"schemaVersion":1,"taskRequiredAnomalies":["a"],"anomalies":[{"id":"a","name":"A","category":"laser","description":"d","rewardItemId":"x","steps":[{"id":"s","action":"take_photo","key":"k","hint":"h"}]}]})"); }
    catch (const BasementConfigError&) { threw = true; }
    check(threw, "unknown anomaly category rejected");
}

void test_full_run(const std::string& basementConfig, const std::string& collectibleConfig)
{
    MemoryExplorationRepository repository;
    ExplorationService exploration(exploration::load_config_file(collectibleConfig), &repository);
    BasementAnomalySystem system(load_basement_config_file(basementConfig), exploration);
    check(system.perform(action("breaker", PuzzleActionType::CollectPart, "fuse_01")).status ==
          ActionStatus::NotEntered, "actions rejected before entering basement");
    check(system.attemptEscape(true).status == EscapeStatus::NotEntered, "escape rejected before enter");
    check(system.activeAnomalies().empty(), "no active anomalies before enter");
    check(!system.taskComplete() && !system.escapeUnlocked() && !system.escaped(), "initial flags locked");

    system.enterBasement();
    system.enterBasement();
    auto events = system.drainEvents();
    check(count_events(events, BasementEventType::Entered) == 1, "enter idempotent");
    check(count_events(events, BasementEventType::AnomalyActivated) == 5, "five root anomalies activate");
    check(system.activeAnomalies().size() == 5 &&
          system.state("breaker")->status == AnomalyStatus::Active &&
          system.state("confession_tape")->status == AnomalyStatus::Locked,
          "initial states active/locked");
    check(system.currentHint("breaker").find("备用保险丝") != std::string::npos, "hint from first ready step");
    check(system.currentHint("confession_tape").find("尚未触发") != std::string::npos, "locked hint");

    // 电闸：先装后找 -> PrerequisiteMissing；错误动作不计入成功；找保险丝 -> 安装。
    auto r = system.perform(action("breaker", PuzzleActionType::InstallPart, "fuse_01"));
    check(r.status == ActionStatus::PrerequisiteMissing, "install before collect requires prerequisite");
    r = system.perform(action("breaker", PuzzleActionType::CollectPart, "wrong_fuse"));
    check(r.status == ActionStatus::WrongAction && system.state("breaker")->failedAttempts == 1,
          "wrong fuse increments failed attempts only");
    check(r.nextHint.find("备用保险丝") != std::string::npos, "wrong action returns useful hint");
    expect_step(system, action("breaker", PuzzleActionType::CollectPart, "fuse_01"), "collect fuse");
    r = system.perform(action("breaker", PuzzleActionType::CollectPart, "fuse_01"));
    check(r.status == ActionStatus::AlreadyCompletedStep, "repeated collect step is idempotent");
    check(system.currentHint("breaker").find("装回电闸箱") != std::string::npos, "next hint advances");
    expect_resolved(system, action("breaker", PuzzleActionType::InstallPart, "fuse_01"), "install fuse");
    check(exploration.inventory().contains("sound_rainy_argument") &&
          !exploration.inventory().contains("sound_glass_break"), "breaker rewards rainy argument only");
    check(system.state("furniture_shift")->status == AnomalyStatus::Active &&
          system.state("radio_auto")->status == AnomalyStatus::Active &&
          system.state("vent_scream")->status == AnomalyStatus::Locked,
          "power dependents activate; vent still waits for photo");

    // 八音盒：找发条并上弦。
    expect_step(system, action("music_box", PuzzleActionType::CollectPart, "music_box_crank"), "find crank");
    expect_resolved(system, action("music_box", PuzzleActionType::WindCrank, "music_box_crank"), "wind crank");
    check(exploration.inventory().contains("clue_music_box"), "music box reward");

    // 电话：可无限重试；拨号忽略分隔符。
    for (int i = 0; i < 2; ++i)
    {
        r = system.perform(action("phone_ringing", PuzzleActionType::DialNumber, "9999"));
        check(r.status == ActionStatus::WrongAction, "wrong dial retryable");
    }
    check(system.state("phone_ringing")->failedAttempts == 2, "failed attempts counted without lockout");
    expect_resolved(system, action("phone_ringing", PuzzleActionType::DialNumber, "0-3-1-7"),
                    "dial normalized extension");
    check(exploration.inventory().contains("sound_unanswered_phone"), "phone reward");
    check(system.state("emergency_call")->status == AnomalyStatus::Locked, "second call waits for radio");

    // 照片：对正确目标拍照；解锁通风管事件。
    r = system.perform(action("photo_changed", PuzzleActionType::TakePhoto, "other_photo"));
    check(r.status == ActionStatus::WrongAction, "wrong photo target rejected");
    expect_resolved(system, action("photo_changed", PuzzleActionType::TakePhoto, "wall_photo_changed"),
                    "photograph changed portrait");
    check(exploration.inventory().contains("sound_dragging"), "photo reward is incident-night dragging sound");
    check(system.state("vent_scream")->status == AnomalyStatus::Active,
          "vent event activates after power + photo");

    // 时钟：数值误差/错误值；197 分钟 = 03:17。
    r = system.perform(action("clock_stopped", PuzzleActionType::SetClock, "hall_clock", 198.0));
    check(r.status == ActionStatus::WrongAction, "wrong clock time rejected");
    r = system.perform(action("clock_stopped", PuzzleActionType::SetClock, "bedroom_clock", 197.0));
    check(r.status == ActionStatus::WrongAction, "wrong clock object rejected");
    expect_resolved(system, action("clock_stopped", PuzzleActionType::SetClock, "hall_clock", 197.0),
                    "set clock to 03:17");
    check(exploration.inventory().contains("clue_stopped_clock"), "clock time clue rewarded");
    auto clockView = exploration.openItem("clue_stopped_clock");
    check(clockView.succeeded() && clockView.view && clockView.view->audioCue == "stopped_clock" &&
          clockView.view->chapter == exploration::Chapter::Sealed, "clock clue carries audioCue stopped_clock");

    // 家具：任意顺序放回；只完成部分不发奖励。
    r = system.perform(action("furniture_shift", PuzzleActionType::PlaceObject, "dining_table"));
    check(r.status == ActionStatus::StepCompleted && r.stepId == "table_restored", "first placement any order");
    check(!exploration.inventory().contains("sound_glass_break"), "no reward before puzzle complete");
    expect_step(system, action("furniture_shift", PuzzleActionType::PlaceObject, "dining_chair_west"),
                "place west chair");
    r = system.perform(action("furniture_shift", PuzzleActionType::PlaceObject, "dining_table"));
    check(r.status == ActionStatus::AlreadyCompletedStep, "re-place completed object ignored");
    expect_resolved(system, action("furniture_shift", PuzzleActionType::PlaceObject, "dining_chair_head"),
                    "place head chair resolves furniture");
    check(exploration.inventory().contains("sound_glass_break"), "furniture reward heavy fall");
    check(system.state("storage_locked")->status == AnomalyStatus::Active,
          "storage unlock event activates after power + furniture");

    // 收音机：频率容差内成功、外失败。
    r = system.perform(action("radio_auto", PuzzleActionType::TuneFrequency, "basement_radio", 103.9));
    check(r.status == ActionStatus::WrongAction, "out-of-tolerance frequency rejected");
    r = system.perform(action("radio_auto", PuzzleActionType::TuneFrequency, "wrong_radio", 103.7));
    check(r.status == ActionStatus::WrongAction, "wrong tuner object rejected");
    expect_resolved(system, action("radio_auto", PuzzleActionType::TuneFrequency, "basement_radio", 103.8),
                    "frequency within tolerance accepted");
    check(exploration.inventory().contains("sound_reversed_lullaby"), "radio reward reversed lullaby");
    check(system.state("emergency_call")->status == AnomalyStatus::Active,
          "emergency call activates after phone + radio");

    // 通风管：封存声源。
    expect_resolved(system, action("vent_scream", PuzzleActionType::CaptureSound, "vent_01"),
                    "capture scream from vent");
    check(exploration.inventory().contains("sound_scream_cut"), "vent reward");

    // 储藏室：密码必须先集齐三块碎片；任意顺序收集；错误密码可重试。
    r = system.perform(action("storage_locked", PuzzleActionType::UnlockCode, "4726"));
    check(r.status == ActionStatus::PrerequisiteMissing, "code rejected before all fragments");
    expect_step(system, action("storage_locked", PuzzleActionType::CollectFragment, "code_fragment_c"),
                "collect fragment C first");
    expect_step(system, action("storage_locked", PuzzleActionType::CollectFragment, "code_fragment_a"),
                "collect fragment A");
    r = system.perform(action("storage_locked", PuzzleActionType::UnlockCode, "4726"));
    check(r.status == ActionStatus::PrerequisiteMissing, "still missing fragment B");
    expect_step(system, action("storage_locked", PuzzleActionType::CollectFragment, "code_fragment_b"),
                "collect fragment B");
    r = system.perform(action("storage_locked", PuzzleActionType::UnlockCode, "1111"));
    check(r.status == ActionStatus::WrongAction, "wrong storage code rejected without lockout");
    expect_resolved(system, action("storage_locked", PuzzleActionType::UnlockCode, "47-26"),
                    "fragment code unlocks storage");
    check(exploration.inventory().contains("sound_locked_outside"), "storage reward family knocking");

    // 第二通电话与最终磁带。
    expect_resolved(system, action("emergency_call", PuzzleActionType::DialNumber, "1 2 0"),
                    "dial emergency number");
    check(exploration.inventory().contains("sound_emergency_dial"), "emergency call reward");
    check(system.state("confession_tape")->status == AnomalyStatus::Active,
          "final tape event activates only after all other ten");
    check(!system.taskComplete() && !system.escapeUnlocked(), "task not complete before final tape");

    const auto earlyEscape = system.attemptEscape(true);
    check(earlyEscape.status == EscapeStatus::TaskIncomplete &&
          earlyEscape.message.find("老式录音机自转") != std::string::npos,
          "escape before completion reports missing final anomaly");
    r = system.perform(action("confession_tape", PuzzleActionType::InsertTape, "confession_tape"));
    check(r.status == ActionStatus::PrerequisiteMissing, "need tape before inserting");
    expect_step(system, action("confession_tape", PuzzleActionType::CollectPart, "confession_tape"),
                "find confession tape");
    system.drainEvents();
    expect_resolved(system, action("confession_tape", PuzzleActionType::InsertTape, "confession_tape"),
                    "play final tape resolves basement");
    events = system.drainEvents();
    check(has_event(events, BasementEventType::AnomalyResolved, "confession_tape"), "resolved event");
    check(count_events(events, BasementEventType::TaskCompleted) == 1, "task completion event once");
    check(count_events(events, BasementEventType::EscapeUnlocked) == 1, "escape unlock event once");
    check(system.taskComplete() && system.escapeUnlocked() && system.resolvedCount() == 11 &&
          system.activeAnomalies().empty(), "all 11 anomalies resolved, task complete");
    check(exploration.inventory().size() == 11 && exploration.progress().clueCollected == 11 &&
          exploration.progress().growthCollected == 0, "all 11 memory clues rewarded exactly once");
    check(exploration.inventory().contains("sound_confession_tape") &&
          exploration.inventory().contains("clue_stopped_clock"), "final evidence and clock clue recorded");
    for (const auto& anomaly : system.config().anomalies)
    {
        const auto* def = exploration.catalog().find(anomaly.rewardItemId);
        check(def != nullptr && !def->audioCue.empty() &&
              exploration.inventory().contains(anomaly.rewardItemId),
              "reward audioCue available for " + anomaly.id);
        check(system.state(anomaly.id)->status == AnomalyStatus::Resolved,
              "resolved state persists for " + anomaly.id);
    }

    // 已完成异常/步骤永不重复发奖励。
    const auto beforeSize = exploration.inventory().size();
    r = system.perform(action("breaker", PuzzleActionType::InstallPart, "fuse_01"));
    check(r.status == ActionStatus::AlreadyResolved, "resolved anomaly ignores repeat action");
    r = system.retryReward("confession_tape");
    check(r.status == ActionStatus::AlreadyResolved, "retry reward on resolved anomaly is idempotent");
    check(exploration.inventory().size() == beforeSize, "no duplicate inventory entries");
    check(system.drainEvents().empty(), "repeat on resolved anomalies emits no activation/task events");

    // 逃离：任务完成但不在出口 -> 提示；到达出口 -> 成功且幂等。
    auto escape = system.attemptEscape(false);
    check(escape.status == EscapeStatus::NotAtExitZone && !system.escaped(), "need exit zone");
    escape = system.attemptEscape(true);
    check(escape.succeeded() && system.escaped() &&
          escape.message.find("游戏测试完成") != std::string::npos, "escape succeeds and reports test complete");
    escape = system.attemptEscape(true);
    check(escape.status == EscapeStatus::AlreadyEscaped, "repeat escape idempotent");
    events = system.drainEvents();
    check(count_events(events, BasementEventType::Escaped) == 1, "escaped event emitted once");
    check(exploration.progress().basementUnlocked == false, "basement entry rule is independent from basement completion");
    check(exploration.inventory().entries().size() == 11 &&
          exploration.snapshot().entries.size() == 11, "exploration snapshot contains all collected clues");
}

void test_failure_recovery(const std::string& basementConfig, const std::string& collectibleConfig)
{
    ExplorationConfig ec = exploration::load_config_file(collectibleConfig);
    MemoryExplorationRepository repository;
    ExplorationService exploration(ec, &repository);
    BasementAnomalySystem system(load_basement_config_file(basementConfig), exploration);
    system.enterBasement();
    expect_step(system, action("breaker", PuzzleActionType::CollectPart, "fuse_01"), "collect fuse before failure");
    repository.setFailSaves(true);
    ActionResult r = system.perform(action("breaker", PuzzleActionType::InstallPart, "fuse_01"));
    check(r.status == ActionStatus::RewardPersistenceFailed, "save failure surfaces as reward pending");
    check(system.state("breaker")->status == AnomalyStatus::Active &&
          system.state("breaker")->completedSteps.size() == 2,
          "puzzle stays solved awaiting reward, not lost");
    check(!exploration.inventory().contains("sound_rainy_argument") &&
          exploration.inventory().size() == 0, "failed reward not inserted");
    check(system.resolvedCount() == 0, "not counted resolved until reward saved");
    repository.setFailSaves(false);
    r = system.retryReward("breaker");
    check(r.status == ActionStatus::AnomalyResolved &&
          exploration.inventory().contains("sound_rainy_argument"), "retry recovers reward exactly once");
    check(system.resolvedCount() == 1, "resolved after retry");
    r = system.retryReward("music_box");
    check(r.status == ActionStatus::NotActive, "retry reward before puzzle done rejected");

    // 背包已满：谜题不丢，可继续重试（腾出空间后由宿主再次调用）。
    ExplorationConfig small = ec;
    small.inventoryCapacity = 1;
    MemoryExplorationRepository smallRepository;
    ExplorationService smallExploration(small, &smallRepository);
    BasementAnomalySystem tight(load_basement_config_file(basementConfig), smallExploration);
    tight.enterBasement();
    tight.perform(action("breaker", PuzzleActionType::CollectPart, "fuse_01"));
    r = tight.perform(action("breaker", PuzzleActionType::InstallPart, "fuse_01"));
    check(r.status == ActionStatus::AnomalyResolved && smallExploration.inventory().size() == 1,
          "first clue fills one-slot inventory");
    r = tight.perform(action("music_box", PuzzleActionType::CollectPart, "music_box_crank"));
    check(r.status == ActionStatus::StepCompleted, "music box step before reward");
    r = tight.perform(action("music_box", PuzzleActionType::WindCrank, "music_box_crank"));
    check(r.status == ActionStatus::RewardInventoryFull &&
          tight.state("music_box")->status == AnomalyStatus::Active &&
          tight.state("music_box")->completedSteps.size() == 2,
          "full inventory leaves puzzle completed awaiting space");
    r = tight.retryReward("music_box");
    check(r.status == ActionStatus::RewardInventoryFull && smallExploration.inventory().size() == 1,
          "retry stays safe while inventory still full");
    r = tight.perform(action("unknown", PuzzleActionType::CollectPart, "x"));
    check(r.status == ActionStatus::UnknownAnomaly, "unknown anomaly reported");
    r = tight.perform(action("confession_tape", PuzzleActionType::CollectPart, "confession_tape"));
    check(r.status == ActionStatus::NotActive, "locked anomaly cannot be solved early");
    check(tight.attemptEscape(true).status == EscapeStatus::TaskIncomplete, "cannot escape incomplete task");

    tight.reset();
    check(!tight.entered() && !tight.escaped() && tight.resolvedCount() == 0 &&
          tight.activeAnomalies().empty(), "reset clears basement runtime only");
}
} // namespace

int main(int argc, char** argv)
{
    try
    {
        if (argc < 3)
        {
            std::cerr << "usage: anomaly_tests <anomalies.json> <collectibles.json>" << std::endl;
            return 2;
        }
        test_config(argv[1], argv[2]);
        test_full_run(argv[1], argv[2]);
        test_failure_recovery(argv[1], argv[2]);
    }
    catch (const std::exception& e)
    {
        std::cerr << "UNCAUGHT: " << e.what() << std::endl;
        return 2;
    }
    std::cout << "checks=" << gChecks << " failures=" << gFailures << std::endl;
    if (gFailures == 0) std::cout << "ALL_PASS" << std::endl;
    return gFailures == 0 ? 0 : 1;
}
