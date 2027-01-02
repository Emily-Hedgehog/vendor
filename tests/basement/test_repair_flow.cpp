#include <gtest/gtest.h>

#include "qa_support.h"
#include "controller.h"
#include "adapter.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {
using basement::ActionStatus; using basement::AnomalyStatus;
using basement::PuzzleActionType;

struct MotionFake : repairs::MotionPort {
    std::set<std::string> active; std::vector<std::pair<std::string, bool>> calls;

    void setFault(const std::string& node, bool on) override {
        calls.emplace_back(node, on);
        if (on)
            active.insert(node);
        else
            active.erase(node); } };

struct SoundFake : repairs::SoundPort {
    std::vector<std::pair<std::string, std::string>> plays; int stops = 0;

    void play(const std::string& rewardId, const std::string& cue) override {
        plays.emplace_back(rewardId, cue); }

    void stop() override { ++stops; } };

const std::string& repairConfigPath() {
    static const std::string path = qa::source_string("gameplay/repairs/defaults.json");
    return path; }

struct RepairFixture {
    exploration::MemoryExplorationRepository repository; exploration::ExplorationService exploration;
    basement::BasementAnomalySystem system; repairs::Controller control;
    MotionFake motion; SoundFake sound;
    repairs::Playback playback;

    RepairFixture()
        : exploration(exploration::load_config_file(
                          qa::source_string("exploration/config/collectibles.json")),
                      &repository),
          system(repairs::load(repairConfigPath().c_str()), exploration) {
        control.bindMotion(&motion); playback.bind(&sound); } };

repairs::Input aimedAt(const repairs::Anchor& anchor, float dt = 0.1f) {
    repairs::Input input; input.zone = anchor.zone;
    input.eye = {anchor.p.x, anchor.p.y, anchor.p.z + 1.0f}; input.forward = {0.0f, 0.0f, -1.0f};
    input.dt = dt;
    return input; }

repairs::Input released(repairs::Input input) {
    input.down = false; input.press = false;
    input.back = false; input.digit = -1;
    return input; }

void holdDown(repairs::Controller& control, basement::BasementAnomalySystem& system,
              const repairs::Input& aim, float dt, int updates) {
    repairs::Input input = aim; input.down = true;
    input.press = false; input.dt = dt;
    for (int i = 0; i < updates; ++i)
        control.update(system, input); }

void submitHold(repairs::Controller& control, basement::BasementAnomalySystem& system,
                const repairs::Anchor& anchor, const std::string& id, float dt, int maxUpdates) {
    repairs::Input input = aimedAt(anchor); control.update(system, input);
    const std::size_t before = system.state(id)->completedSteps.size(); input.down = true;
    input.press = false; input.dt = dt;
    for (int i = 0; i < maxUpdates; ++i) {
        control.update(system, input);
        if (system.state(id)->status == AnomalyStatus::Resolved ||
            system.state(id)->completedSteps.size() != before)
            break; }
    control.update(system, released(aimedAt(anchor))); } } // namespace

TEST(RepairFlow, DefaultsLoadAndMotionBindsActiveFaults) {
    RepairFixture fixture; EXPECT_EQ(fixture.system.config().anomalies.size(), 11u);
    EXPECT_EQ(fixture.system.config().taskRequiredAnomalies.size(), 11u);
    for (const auto& def : fixture.system.config().anomalies) {
        ASSERT_FALSE(def.steps.empty()) << def.id;
        EXPECT_NE(repairs::locate(def.steps.back().id), nullptr) << def.id; }
    repairs::Input any; any.zone = 1;
    fixture.control.update(fixture.system, any); EXPECT_TRUE(fixture.motion.calls.empty());

    fixture.system.enterBasement(); fixture.control.update(fixture.system, any);
    const std::set<std::string> expected = {
        "BSMT_Furn_Electrical_Disconnect_259", "BSMT_Prop_Main_Pallet_Boxes_291",
        "BSMT_Prop_Workshop_Drum_277", "BSMT_Prop_Main_Ladder_281",
        "BSMT_Prop_Main_Bucket_Leak_284"}; EXPECT_EQ(fixture.motion.active, expected);
    EXPECT_EQ(fixture.motion.calls.size(), 5u); fixture.control.update(fixture.system, any);
    EXPECT_EQ(fixture.motion.calls.size(), 5u); }

TEST(RepairFlow, SelectAimConeAcceptsInsideAndRejectsOutsideAngle) {
    RepairFixture fixture; fixture.system.enterBasement();
    const auto* ladder = repairs::locate("BSMT_Prop_Main_Ladder_281"); ASSERT_NE(ladder, nullptr);
    repairs::Input input = aimedAt(*ladder); const float inside = 25.0f * 3.14159265358979323846f / 180.0f;
    input.forward = {std::sin(inside), 0.0f, -std::cos(inside)}; auto target = fixture.control.select(fixture.system, input);
    ASSERT_NE(target.def, nullptr);
    EXPECT_EQ(target.def->id, "photo_changed"); EXPECT_TRUE(target.aimed);
    const float outside = 25.5f * 3.14159265358979323846f / 180.0f; input.forward = {std::sin(outside), 0.0f, -std::cos(outside)};
    target = fixture.control.select(fixture.system, input); ASSERT_NE(target.def, nullptr);
    EXPECT_EQ(target.def->id, "photo_changed"); EXPECT_FALSE(target.aimed);
    input.forward = {0.0f, 0.0f, 1.0f}; target = fixture.control.select(fixture.system, input);
    ASSERT_NE(target.def, nullptr);
    EXPECT_EQ(target.def->id, "photo_changed");
    EXPECT_FALSE(target.aimed); }

TEST(RepairFlow, SelectDistanceBoundaryAndZoneMismatch) {
    RepairFixture fixture; fixture.system.enterBasement();
    const auto* ladder = repairs::locate("BSMT_Prop_Main_Ladder_281"); ASSERT_NE(ladder, nullptr);
    repairs::Input input = aimedAt(*ladder); input.eye.z = ladder->p.z + 3.19f;
    auto target = fixture.control.select(fixture.system, input); ASSERT_NE(target.def, nullptr);
    EXPECT_EQ(target.def->id, "photo_changed"); EXPECT_TRUE(target.aimed);
    input.eye.z = ladder->p.z + 3.21f; target = fixture.control.select(fixture.system, input);
    ASSERT_NE(target.def, nullptr);
    EXPECT_EQ(target.def->id, "photo_changed"); EXPECT_FALSE(target.aimed);
    EXPECT_NEAR(target.distance, 3.21f, 1e-3f);

    input = aimedAt(*ladder); input.zone = 2;
    target = fixture.control.select(fixture.system, input); ASSERT_NE(target.def, nullptr);
    EXPECT_FALSE(target.aimed);
    input.zone = 0; fixture.control.update(fixture.system, input);
    EXPECT_TRUE(fixture.control.ui.detail.empty()); EXPECT_EQ(fixture.control.ui.place, nullptr);
    EXPECT_TRUE(fixture.motion.calls.empty()); }

TEST(RepairFlow, SelectRanksNearestThenPrefersAimedTarget) {
    RepairFixture fixture; fixture.system.enterBasement();
    repairs::Input input; input.zone = 1;
    input.eye = {0.0f, -1.65f, 0.0f}; input.forward = {0.0f, 0.0f, 1.0f};
    auto target = fixture.control.select(fixture.system, input); ASSERT_NE(target.def, nullptr);
    EXPECT_EQ(target.def->id, "photo_changed"); EXPECT_FALSE(target.aimed);
    input.eye = {2.5f, -2.32f, -4.0f}; target = fixture.control.select(fixture.system, input);
    ASSERT_NE(target.def, nullptr);
    EXPECT_EQ(target.def->id, "music_box"); EXPECT_FALSE(target.aimed);

    const auto* pallet = repairs::locate("BSMT_Prop_Main_Pallet_Boxes_291"); ASSERT_NE(pallet, nullptr);
    input = aimedAt(*pallet); target = fixture.control.select(fixture.system, input);
    ASSERT_NE(target.def, nullptr);
    EXPECT_EQ(target.def->id, "music_box"); EXPECT_TRUE(target.aimed);
    EXPECT_EQ(input.zone, 1); }

TEST(RepairFlow, SelectSkipsLockedAndResolvedAndAdvancesToNextStep) {
    RepairFixture fixture; fixture.system.enterBasement();
    const auto* meter = repairs::locate("BSMT_Furn_Electrical_MeterBank_258"); const auto* disconnect = repairs::locate("BSMT_Furn_Electrical_Disconnect_259");
    const auto* pallet = repairs::locate("BSMT_Prop_Main_Pallet_Boxes_291"); ASSERT_NE(meter, nullptr);
    ASSERT_NE(disconnect, nullptr);
    ASSERT_NE(pallet, nullptr);
    auto target = fixture.control.select(fixture.system, aimedAt(*meter)); ASSERT_NE(target.def, nullptr);
    EXPECT_EQ(target.def->id, "breaker"); EXPECT_EQ(target.step->id, "BSMT_Furn_Electrical_MeterBank_258");
    EXPECT_TRUE(target.aimed); EXPECT_EQ(fixture.system.state("radio_auto")->status, AnomalyStatus::Locked);

    ASSERT_EQ(fixture.system.perform(
        {std::string("breaker"), PuzzleActionType::CollectPart, "保险丝", 0.0}).status,
        ActionStatus::StepCompleted); target = fixture.control.select(fixture.system, aimedAt(*meter));
    ASSERT_NE(target.def, nullptr);
    EXPECT_EQ(target.def->id, "breaker"); EXPECT_EQ(target.step->id, "BSMT_Furn_Electrical_Disconnect_259");
    EXPECT_FALSE(target.aimed); target = fixture.control.select(fixture.system, aimedAt(*disconnect));
    ASSERT_NE(target.def, nullptr);
    EXPECT_EQ(target.def->id, "breaker"); EXPECT_EQ(target.step->id, "BSMT_Furn_Electrical_Disconnect_259");
    EXPECT_TRUE(target.aimed);

    ASSERT_EQ(fixture.system.perform(
        {std::string("breaker"), PuzzleActionType::InstallPart, "保险丝", 0.0}).status,
        ActionStatus::AnomalyResolved); target = fixture.control.select(fixture.system, aimedAt(*meter));
    ASSERT_NE(target.def, nullptr);
    EXPECT_EQ(target.def->id, "radio_auto"); EXPECT_TRUE(target.aimed);
    EXPECT_EQ(fixture.system.state("radio_auto")->status, AnomalyStatus::Active);

    ASSERT_EQ(fixture.system.perform(
        {std::string("music_box"), PuzzleActionType::PlaceObject,
         "BSMT_Prop_Main_Pallet_Boxes_291", 0.0}).status,
        ActionStatus::AnomalyResolved); target = fixture.control.select(fixture.system, aimedAt(*pallet));
    ASSERT_NE(target.def, nullptr);
    EXPECT_NE(target.def->id, "music_box"); }

TEST(RepairFlow, CollectPartPressCompletesStepAndShowsProgressNotice) {
    RepairFixture fixture; fixture.system.enterBasement();
    fixture.system.drainEvents(); const auto* meter = repairs::locate("BSMT_Furn_Electrical_MeterBank_258");
    ASSERT_NE(meter, nullptr);
    repairs::Input input = aimedAt(*meter); fixture.control.update(fixture.system, input);
    EXPECT_EQ(fixture.control.ui.place, meter); EXPECT_NEAR(fixture.control.ui.distance, 1.0f, 1e-4f);
    EXPECT_EQ(fixture.control.ui.detail, "配电间 · 电表箱  /  触点烧坏"); EXPECT_EQ(fixture.control.ui.help, fixture.system.definition("breaker")->steps[0].hint);
    EXPECT_EQ(fixture.control.ui.action, "[T] 取走保险丝"); input.press = true;
    fixture.control.update(fixture.system, input); const auto* state = fixture.system.state("breaker");
    ASSERT_EQ(state->completedSteps.size(), 1u);
    EXPECT_EQ(state->completedSteps[0], "BSMT_Furn_Electrical_MeterBank_258"); EXPECT_EQ(fixture.control.ui.notice, "已找到保险丝，返回隔离开关安装。");
    EXPECT_TRUE(fixture.motion.active.count("BSMT_Furn_Electrical_Disconnect_259")); const auto events = fixture.system.drainEvents();
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].stepId, "BSMT_Furn_Electrical_MeterBank_258"); }

TEST(RepairFlow, HoldPlaceObjectCompletesAtExactGoalDuration) {
    RepairFixture fixture; fixture.system.enterBasement();
    const auto* pallet = repairs::locate("BSMT_Prop_Main_Pallet_Boxes_291"); ASSERT_NE(pallet, nullptr);
    repairs::Input aim = aimedAt(*pallet); fixture.control.update(fixture.system, aim);
    EXPECT_EQ(fixture.control.ui.action, "按住 [T] 修复  0%"); repairs::Input down = aim;
    down.down = true; down.dt = 0.125f;
    for (int i = 0; i < 15; ++i)
        fixture.control.update(fixture.system, down); EXPECT_EQ(fixture.system.state("music_box")->status, AnomalyStatus::Active);
    EXPECT_EQ(fixture.control.ui.action, "按住 [T] 修复  93%"); fixture.control.update(fixture.system, down);
    EXPECT_EQ(fixture.system.state("music_box")->status, AnomalyStatus::Resolved); EXPECT_TRUE(fixture.control.ui.action.empty());
    EXPECT_EQ(fixture.control.ui.notice, "托盘上的纸箱已修复，声音已收录");
    EXPECT_EQ(fixture.system.state("music_box")->failedAttempts, 0u); }

TEST(RepairFlow, HoldClampsLargeDeltaTimeToFifteenHundredths) {
    RepairFixture fixture; fixture.system.enterBasement();
    const auto* pallet = repairs::locate("BSMT_Prop_Main_Pallet_Boxes_291"); ASSERT_NE(pallet, nullptr);
    repairs::Input aim = aimedAt(*pallet); fixture.control.update(fixture.system, aim);
    holdDown(fixture.control, fixture.system, aim, 1.0f, 13); EXPECT_EQ(fixture.system.state("music_box")->status, AnomalyStatus::Active);
    EXPECT_EQ(fixture.control.ui.action, "按住 [T] 修复  97%"); holdDown(fixture.control, fixture.system, aim, 1.0f, 1);
    EXPECT_EQ(fixture.system.state("music_box")->status, AnomalyStatus::Resolved); }

TEST(RepairFlow, ReleaseResetsPartialHoldAndAllowsRetry) {
    RepairFixture fixture; fixture.system.enterBasement();
    const auto* pallet = repairs::locate("BSMT_Prop_Main_Pallet_Boxes_291"); ASSERT_NE(pallet, nullptr);
    repairs::Input aim = aimedAt(*pallet); fixture.control.update(fixture.system, aim);
    holdDown(fixture.control, fixture.system, aim, 0.125f, 10); EXPECT_EQ(fixture.control.ui.action, "按住 [T] 修复  62%");
    fixture.control.update(fixture.system, released(aim)); EXPECT_EQ(fixture.control.ui.action, "按住 [T] 修复  0%");
    holdDown(fixture.control, fixture.system, aim, 0.125f, 15); EXPECT_EQ(fixture.system.state("music_box")->status, AnomalyStatus::Active);
    holdDown(fixture.control, fixture.system, aim, 0.125f, 1);
    EXPECT_EQ(fixture.system.state("music_box")->status, AnomalyStatus::Resolved); }

TEST(RepairFlow, InterruptClearsHoldAndRequiresFreshPress) {
    RepairFixture fixture; fixture.system.enterBasement();
    const auto* pallet = repairs::locate("BSMT_Prop_Main_Pallet_Boxes_291"); ASSERT_NE(pallet, nullptr);
    repairs::Input aim = aimedAt(*pallet); fixture.control.update(fixture.system, aim);
    holdDown(fixture.control, fixture.system, aim, 0.125f, 10); fixture.control.interrupt();
    EXPECT_TRUE(fixture.control.ui.action.empty()); EXPECT_TRUE(fixture.control.ui.detail.empty());
    EXPECT_EQ(fixture.control.ui.place, nullptr); holdDown(fixture.control, fixture.system, aim, 0.15f, 20);
    EXPECT_EQ(fixture.system.state("music_box")->status, AnomalyStatus::Active); EXPECT_EQ(fixture.control.ui.action, "按住 [T] 修复  0%");
    fixture.control.update(fixture.system, released(aim)); holdDown(fixture.control, fixture.system, aim, 0.15f, 14);
    EXPECT_EQ(fixture.system.state("music_box")->status, AnomalyStatus::Resolved); }

TEST(RepairFlow, HoldInstallPartUsesInstallLabelAndCompletionNotice) {
    RepairFixture fixture; fixture.system.enterBasement();
    fixture.system.drainEvents();
    ASSERT_EQ(fixture.system.perform(
        {std::string("breaker"), PuzzleActionType::CollectPart, "保险丝", 0.0}).status,
        ActionStatus::StepCompleted); fixture.system.drainEvents();
    const auto* disconnect = repairs::locate("BSMT_Furn_Electrical_Disconnect_259"); ASSERT_NE(disconnect, nullptr);
    repairs::Input aim = aimedAt(*disconnect); fixture.control.update(fixture.system, aim);
    EXPECT_EQ(fixture.control.ui.action, "按住 [T] 安装保险丝  0%"); holdDown(fixture.control, fixture.system, aim, 0.125f, 16);
    EXPECT_EQ(fixture.system.state("breaker")->status, AnomalyStatus::Resolved); EXPECT_EQ(fixture.control.ui.notice, "隔离开关已修复，声音已收录");
    EXPECT_TRUE(fixture.control.ui.action.empty()); EXPECT_EQ(fixture.motion.active.count("BSMT_Furn_Electrical_Disconnect_259"), 0u);
    EXPECT_EQ(fixture.system.state("breaker")->completedSteps.size(), 2u); }

TEST(RepairFlow, KeypadDigitsBackspaceAndEightDigitLimit) {
    RepairFixture fixture; fixture.system.enterBasement();
    const auto* drum = repairs::locate("BSMT_Prop_Workshop_Drum_277"); ASSERT_NE(drum, nullptr);
    repairs::Input input = aimedAt(*drum); fixture.control.update(fixture.system, input);
    EXPECT_EQ(fixture.control.ui.action, "密码  _   [T] 确认");
    EXPECT_EQ(fixture.control.ui.help,
              fixture.system.definition("phone_ringing")->steps[0].hint +
                  "  数字键输入，退格键删除。");
    for (int digit = 1; digit <= 8; ++digit) {
        input.digit = digit;
        fixture.control.update(fixture.system, input); }
    EXPECT_EQ(fixture.control.ui.action, "密码  12345678   [T] 确认"); input.digit = 9;
    fixture.control.update(fixture.system, input); EXPECT_EQ(fixture.control.ui.action, "密码  12345678   [T] 确认");
    input.digit = -1; input.back = true;
    fixture.control.update(fixture.system, input); EXPECT_EQ(fixture.control.ui.action, "密码  1234567   [T] 确认");
    input.back = false; input.digit = 8;
    fixture.control.update(fixture.system, input); input.digit = -1;
    input.back = true;
    for (int i = 0; i < 8; ++i)
        fixture.control.update(fixture.system, input); EXPECT_EQ(fixture.control.ui.action, "密码  _   [T] 确认");
    fixture.control.update(fixture.system, input); EXPECT_EQ(fixture.control.ui.action, "密码  _   [T] 确认");
    input.back = false;
    for (char c : std::string("0317")) {
        input.digit = c - '0';
        fixture.control.update(fixture.system, input); }
    EXPECT_EQ(fixture.control.ui.action, "密码  0317   [T] 确认"); input.digit = -1;
    input.press = true; fixture.control.update(fixture.system, input);
    EXPECT_EQ(fixture.system.state("phone_ringing")->status, AnomalyStatus::Resolved);
    EXPECT_EQ(fixture.control.ui.notice, "靠墙油桶已修复，声音已收录"); }

TEST(RepairFlow, KeypadPressWithDigitSubmitsSameFrame) {
    RepairFixture fixture; fixture.system.enterBasement();
    const auto* drum = repairs::locate("BSMT_Prop_Workshop_Drum_277"); ASSERT_NE(drum, nullptr);
    repairs::Input input = aimedAt(*drum); fixture.control.update(fixture.system, input);
    for (char c : std::string("031")) {
        input.digit = c - '0';
        fixture.control.update(fixture.system, input); }
    EXPECT_EQ(fixture.control.ui.action, "密码  031   [T] 确认"); input.digit = 7;
    input.press = true; fixture.control.update(fixture.system, input);
    EXPECT_EQ(fixture.system.state("phone_ringing")->status, AnomalyStatus::Resolved); EXPECT_EQ(fixture.system.state("phone_ringing")->failedAttempts, 0u);
    EXPECT_EQ(fixture.control.ui.notice, "靠墙油桶已修复，声音已收录"); }

TEST(RepairFlow, KeypadWrongCodeShowsNoticeAndCountsFailure) {
    RepairFixture fixture; fixture.system.enterBasement();
    const auto* drum = repairs::locate("BSMT_Prop_Workshop_Drum_277"); ASSERT_NE(drum, nullptr);
    repairs::Input input = aimedAt(*drum); fixture.control.update(fixture.system, input);
    input.press = true; fixture.control.update(fixture.system, input);
    EXPECT_EQ(fixture.system.state("phone_ringing")->failedAttempts, 1u); EXPECT_EQ(fixture.control.ui.notice, "密码不对，请再检查物品。");
    input.press = false;
    for (char c : std::string("9999")) {
        input.digit = c - '0';
        fixture.control.update(fixture.system, input); }
    input.digit = -1; input.press = true;
    fixture.control.update(fixture.system, input); EXPECT_EQ(fixture.system.state("phone_ringing")->failedAttempts, 2u);
    EXPECT_EQ(fixture.control.ui.notice, "密码不对，请再检查物品。"); input.press = false;
    for (char c : std::string("0317")) {
        input.digit = c - '0';
        fixture.control.update(fixture.system, input); }
    input.digit = -1; input.press = true;
    fixture.control.update(fixture.system, input); EXPECT_EQ(fixture.system.state("phone_ringing")->status, AnomalyStatus::Resolved);
    EXPECT_EQ(fixture.system.state("phone_ringing")->failedAttempts, 2u); }

TEST(RepairFlow, MotionFaultBindingReleasesOnResolution) {
    RepairFixture fixture; fixture.system.enterBasement();
    repairs::Input any; any.zone = 1;
    fixture.control.update(fixture.system, any); ASSERT_EQ(fixture.motion.calls.size(), 5u);
    EXPECT_TRUE(fixture.motion.active.count("BSMT_Prop_Main_Pallet_Boxes_291")); const auto* pallet = repairs::locate("BSMT_Prop_Main_Pallet_Boxes_291");
    ASSERT_NE(pallet, nullptr);
    submitHold(fixture.control, fixture.system, *pallet, "music_box", 0.15f, 20); ASSERT_EQ(fixture.system.state("music_box")->status, AnomalyStatus::Resolved);
    EXPECT_EQ(fixture.motion.active.count("BSMT_Prop_Main_Pallet_Boxes_291"), 0u); EXPECT_FALSE(fixture.motion.calls.empty());
    EXPECT_EQ(fixture.motion.calls.back().first, "BSMT_Prop_Main_Pallet_Boxes_291"); EXPECT_FALSE(fixture.motion.calls.back().second);
    EXPECT_EQ(fixture.motion.active.size(), 4u); const std::size_t calls = fixture.motion.calls.size();
    fixture.control.update(fixture.system, any);
    EXPECT_EQ(fixture.motion.calls.size(), calls); }

TEST(RepairFlow, MotionFaultActivatesNewlyUnlockedAnomalyOnNextUpdate) {
    RepairFixture fixture; fixture.system.enterBasement();
    repairs::Input any; any.zone = 1;
    fixture.control.update(fixture.system, any); ASSERT_EQ(fixture.motion.calls.size(), 5u);
    const auto* meter = repairs::locate("BSMT_Furn_Electrical_MeterBank_258"); const auto* disconnect = repairs::locate("BSMT_Furn_Electrical_Disconnect_259");
    ASSERT_NE(meter, nullptr);
    ASSERT_NE(disconnect, nullptr);
    repairs::Input aim = aimedAt(*meter); fixture.control.update(fixture.system, aim);
    repairs::Input press = aim; press.press = true;
    fixture.control.update(fixture.system, press); ASSERT_EQ(fixture.system.state("breaker")->completedSteps.size(), 1u);
    repairs::Input install = aimedAt(*disconnect); fixture.control.update(fixture.system, released(install));
    holdDown(fixture.control, fixture.system, install, 0.15f, 14); ASSERT_EQ(fixture.system.state("breaker")->status, AnomalyStatus::Resolved);
    EXPECT_EQ(fixture.motion.active.count("BSMT_Furn_Electrical_Disconnect_259"), 0u); EXPECT_EQ(fixture.motion.active.count("BSMT_Prop_Main_Tarp_287"), 0u);
    EXPECT_EQ(fixture.motion.active.count("BSMT_Furn_Electrical_MeterBank_258"), 0u); const std::size_t before = fixture.motion.calls.size();
    const auto* pallet = repairs::locate("BSMT_Prop_Main_Pallet_Boxes_291"); ASSERT_NE(pallet, nullptr);
    fixture.control.update(fixture.system, released(aimedAt(*pallet))); ASSERT_EQ(fixture.motion.calls.size(), before + 2u);
    EXPECT_EQ(fixture.motion.calls[before].first, "BSMT_Prop_Main_BrokenChair_283"); EXPECT_TRUE(fixture.motion.calls[before].second);
    EXPECT_EQ(fixture.motion.calls[before + 1].first, "BSMT_Furn_Electrical_MeterBank_258"); EXPECT_TRUE(fixture.motion.calls[before + 1].second);
    EXPECT_TRUE(fixture.motion.active.count("BSMT_Prop_Main_BrokenChair_283"));
    EXPECT_TRUE(fixture.motion.active.count("BSMT_Furn_Electrical_MeterBank_258")); }

TEST(RepairFlow, InterruptClearsKeypadAndUi) {
    RepairFixture fixture; fixture.system.enterBasement();
    const auto* drum = repairs::locate("BSMT_Prop_Workshop_Drum_277"); ASSERT_NE(drum, nullptr);
    repairs::Input input = aimedAt(*drum); fixture.control.update(fixture.system, input);
    input.digit = 1; fixture.control.update(fixture.system, input);
    input.digit = 2; fixture.control.update(fixture.system, input);
    EXPECT_EQ(fixture.control.ui.action, "密码  12   [T] 确认"); fixture.control.interrupt();
    EXPECT_TRUE(fixture.control.ui.action.empty()); EXPECT_TRUE(fixture.control.ui.detail.empty());
    EXPECT_TRUE(fixture.control.ui.help.empty()); EXPECT_EQ(fixture.control.ui.place, nullptr);
    input.digit = -1; fixture.control.update(fixture.system, input);
    EXPECT_EQ(fixture.control.ui.action, "密码  _   [T] 确认");
    for (char c : std::string("0317")) {
        input.digit = c - '0';
        fixture.control.update(fixture.system, input); }
    input.digit = -1; input.press = true;
    fixture.control.update(fixture.system, input);
    EXPECT_EQ(fixture.system.state("phone_ringing")->status, AnomalyStatus::Resolved); }

TEST(RepairFlow, RewardPersistenceFailureShowsRetryActionAndRetryResolves) {
    RepairFixture fixture; fixture.repository.setFailSaves(true);
    fixture.system.enterBasement(); const auto* pallet = repairs::locate("BSMT_Prop_Main_Pallet_Boxes_291");
    ASSERT_NE(pallet, nullptr);
    repairs::Input aim = aimedAt(*pallet); fixture.control.update(fixture.system, aim);
    holdDown(fixture.control, fixture.system, aim, 0.15f, 14);
    const std::string persistenceNotice =
        "谜题已完成，但存档失败，记忆声片尚未回收；请重试。"; EXPECT_EQ(fixture.system.state("music_box")->status, AnomalyStatus::Active);
    EXPECT_EQ(fixture.system.state("music_box")->completedSteps.size(), 1u); EXPECT_EQ(fixture.control.ui.notice, persistenceNotice);
    EXPECT_FALSE(fixture.exploration.inventory().contains("clue_music_box")); fixture.control.update(fixture.system, aim);
    EXPECT_EQ(fixture.control.ui.action, "[T] 重新收录声音"); repairs::Input retry = aim;
    retry.press = true; fixture.control.update(fixture.system, retry);
    EXPECT_EQ(fixture.control.ui.notice, persistenceNotice); EXPECT_EQ(fixture.system.state("music_box")->status, AnomalyStatus::Active);
    fixture.repository.setFailSaves(false); fixture.control.update(fixture.system, retry);
    EXPECT_EQ(fixture.system.state("music_box")->status, AnomalyStatus::Resolved); EXPECT_TRUE(fixture.exploration.inventory().contains("clue_music_box"));
    EXPECT_EQ(fixture.control.ui.notice, "托盘上的纸箱已修复，声音已收录"); }

TEST(RepairFlow, RewardInventoryFullShowsRetryActionAndRetryAfterSpace) {
    exploration::ExplorationConfig config =
        exploration::load_config_file(qa::source_string("exploration/config/collectibles.json")); config.inventoryCapacity = 1;
    exploration::ExplorationService exploration(config); basement::BasementAnomalySystem system(repairs::load(repairConfigPath().c_str()), exploration);
    repairs::Controller control; MotionFake motion;
    control.bindMotion(&motion); ASSERT_TRUE(exploration.pickUp(qa::candidate("filler", "photo_childhood")).succeeded());
    system.enterBasement(); const auto* pallet = repairs::locate("BSMT_Prop_Main_Pallet_Boxes_291");
    ASSERT_NE(pallet, nullptr);
    repairs::Input aim = aimedAt(*pallet); control.update(system, aim);
    holdDown(control, system, aim, 0.15f, 14);
    const std::string fullNotice =
        "谜题已完成，但背包已满，无法回收记忆声片；腾出空间后重试。"; EXPECT_EQ(system.state("music_box")->status, AnomalyStatus::Active);
    EXPECT_EQ(control.ui.notice, fullNotice); EXPECT_FALSE(exploration.inventory().contains("clue_music_box"));
    control.update(system, aim); EXPECT_EQ(control.ui.action, "[T] 重新收录声音");
    repairs::Input retry = aim; retry.press = true;
    control.update(system, retry); EXPECT_EQ(control.ui.notice, fullNotice);
    EXPECT_EQ(system.state("music_box")->status, AnomalyStatus::Active); exploration.reset();
    control.update(system, retry); EXPECT_EQ(system.state("music_box")->status, AnomalyStatus::Resolved);
    EXPECT_TRUE(exploration.inventory().contains("clue_music_box")); EXPECT_EQ(exploration.inventory().size(), 1u);
    EXPECT_EQ(motion.active.count("BSMT_Prop_Main_Pallet_Boxes_291"), 0u); }

TEST(RepairFlow, AllElevenRepairsCompleteAndRewardRetryIsRejected) {
    RepairFixture fixture; fixture.system.enterBasement();
    int solved = 0; int guard = 0;
    while (!fixture.system.taskComplete()) {
        ASSERT_LT(++guard, 100);
        repairs::Target target;
        for (int zone = 1; zone <= 5 && target.def == nullptr; ++zone) {
            repairs::Input any; any.zone = zone;
            target = fixture.control.select(fixture.system, any); }
        ASSERT_NE(target.def, nullptr);
        ASSERT_NE(target.place, nullptr);
        const std::string id = target.def->id; const auto actionType = target.step->action;
        const auto before = fixture.system.state(id)->completedSteps.size(); repairs::Input aim = aimedAt(*target.place);
        fixture.control.update(fixture.system, aim);
        if (actionType == PuzzleActionType::CollectPart) {
            repairs::Input press = aim; press.press = true;
            fixture.control.update(fixture.system, press); }
        else if (actionType == PuzzleActionType::UnlockCode) {
            repairs::Input digits = aim;
            for (char c : target.step->key) {
                digits.digit = c - '0';
                fixture.control.update(fixture.system, digits); }
            digits.digit = -1; digits.press = true;
            fixture.control.update(fixture.system, digits); }
        else {
            repairs::Input down = aim; down.down = true;
            down.dt = 0.15f;
            for (int i = 0; i < 60 && fixture.system.state(id)->status == AnomalyStatus::Active &&
                            fixture.system.state(id)->completedSteps.size() == before; ++i)
                fixture.control.update(fixture.system, down); }
        const auto* state = fixture.system.state(id);
        ASSERT_TRUE(state->status == AnomalyStatus::Resolved ||
                    state->completedSteps.size() > before) << id;
        if (state->status == AnomalyStatus::Resolved) {
            ++solved; const auto* item = fixture.exploration.catalog().find(target.def->rewardItemId);
            ASSERT_NE(item, nullptr);
            fixture.playback.play(*item); }
        fixture.control.update(fixture.system, released(aimedAt(*target.place))); }
    EXPECT_EQ(solved, 11); EXPECT_EQ(fixture.system.resolvedCount(), 11u);
    EXPECT_TRUE(fixture.system.taskComplete()); EXPECT_TRUE(fixture.system.escapeUnlocked());
    EXPECT_TRUE(fixture.system.activeAnomalies().empty()); EXPECT_EQ(fixture.exploration.inventory().size(), 11u);
    EXPECT_EQ(fixture.exploration.progress().clueCollected, 11u); EXPECT_TRUE(fixture.motion.active.empty());
    EXPECT_EQ(fixture.sound.plays.size(), 11u); EXPECT_FALSE(fixture.playback.subtitle.empty());
    for (const auto& play : fixture.sound.plays) {
        EXPECT_FALSE(play.first.empty());
        EXPECT_FALSE(play.second.empty()); }
    for (const auto& def : fixture.system.config().anomalies) {
        const auto retry = fixture.system.retryReward(def.id); EXPECT_EQ(retry.status, ActionStatus::AlreadyResolved) << def.id;
        EXPECT_EQ(retry.message, "奖励已经领取。"); }
    EXPECT_TRUE(fixture.system.attemptEscape(true).succeeded()); fixture.playback.stop();
    fixture.playback.stop();
    EXPECT_EQ(fixture.sound.stops, 1); }
