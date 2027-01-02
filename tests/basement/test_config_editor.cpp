#include <gtest/gtest.h>

#include "qa_support.h"
#include "basement/anomaly_system.h"
#include "controller.h"
#include "../../gameplay/clue_bridge.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {
std::string readText(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary); std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str(); }

bool replaceOnce(std::string& text, const std::string& from, const std::string& to) {
    const auto position = text.find(from);
    if (position == std::string::npos)
        return false;
    text.replace(position, from.size(), to);
    return true; }

std::size_t replaceAll(std::string& text, const std::string& from, const std::string& to) {
    std::size_t count = 0; std::size_t position = 0;
    while ((position = text.find(from, position)) != std::string::npos) {
        text.replace(position, from.size(), to); position += to.size();
        ++count; }
    return count; }

bool sameConfig(const basement::BasementConfig& a, const basement::BasementConfig& b) {
    if (a.schemaVersion != b.schemaVersion ||
        a.taskRequiredAnomalies != b.taskRequiredAnomalies ||
        a.anomalies.size() != b.anomalies.size())
        return false;
    for (std::size_t i = 0; i < a.anomalies.size(); ++i) {
        const auto& x = a.anomalies[i]; const auto& y = b.anomalies[i];
        if (x.id != y.id || x.name != y.name || x.category != y.category ||
            x.description != y.description || x.rewardItemId != y.rewardItemId)
            return false;
        if (x.trigger.requiredCompleted != y.trigger.requiredCompleted ||
            x.trigger.minimumResolvedAnomalies != y.trigger.minimumResolvedAnomalies ||
            x.steps.size() != y.steps.size())
            return false;
        for (std::size_t j = 0; j < x.steps.size(); ++j) {
            const auto& s = x.steps[j]; const auto& t = y.steps[j];
            if (s.id != t.id || s.action != t.action || s.key != t.key ||
                s.value != t.value || s.tolerance != t.tolerance ||
                s.prerequisites != t.prerequisites || s.hint != t.hint)
                return false; } }
    return true; }

bool sameExploration(const exploration::ExplorationConfig& a,
                     const exploration::ExplorationConfig& b) {
    if (a.inventoryCapacity != b.inventoryCapacity ||
        a.basementRule.minimumGrowthCollected != b.basementRule.minimumGrowthCollected ||
        a.basementRule.requiredItemIds != b.basementRule.requiredItemIds ||
        a.items.size() != b.items.size())
        return false;
    for (std::size_t i = 0; i < a.items.size(); ++i) {
        const auto& x = a.items[i]; const auto& y = b.items[i];
        if (x.id != y.id || x.name != y.name || x.category != y.category ||
            x.chapter != y.chapter || x.viewText != y.viewText ||
            x.pickupPrompt != y.pickupPrompt || x.viewAsset != y.viewAsset ||
            x.audioCue != y.audioCue)
            return false; }
    return true; }

std::string basementError(const std::string& text,
                          const std::string& source = "qa-basement.json") {
    try {
        (void)basement::parse_basement_config_text(text, source); }
    catch (const basement::BasementConfigError& error) {
        return error.what(); }
    catch (const std::exception& error) {
        return std::string("unexpected:") + error.what(); }
    return {}; }

std::string constructionError(const std::string& text) {
    try {
        const basement::BasementConfig config = basement::parse_basement_config_text(text, "qa");
        exploration::ExplorationService exploration(exploration::load_config_file(
            qa::source_string("exploration/config/collectibles.json")));
        basement::BasementAnomalySystem system(config, exploration); }
    catch (const basement::BasementConfigError& error) {
        return error.what(); }
    catch (const std::exception& error) {
        return std::string("unexpected:") + error.what(); }
    return {}; }

std::string explorationError(const std::string& text,
                             const std::string& source = "qa-exploration.json") {
    try {
        (void)exploration::parse_config_text(text, source); }
    catch (const exploration::ExplorationConfigError& error) {
        return error.what(); }
    catch (const std::exception& error) {
        return std::string("unexpected:") + error.what(); }
    return {}; }

const std::string& defaultAnomaly() {
    static const std::string value =
        R"({"id":"a","name":"A","category":"environmental","description":"D","rewardItemId":"sound_dragging","steps":[{"id":"s","action":"place_object","key":"k","hint":"h"}]})";
    return value; }

const std::string& defaultStep() {
    static const std::string value = R"({"id":"s","action":"place_object","key":"k","hint":"h"})";
    return value; }

std::string basementRoot(const std::string& anomalies, const std::string& task = "[]") {
    return "{\"schemaVersion\":1,\"taskRequiredAnomalies\":" + task +
           ",\"anomalies\":[" + anomalies + "]}"; }

std::string anomalyWithSteps(const std::string& stepsJson) {
    return "{\"id\":\"a\",\"name\":\"A\",\"category\":\"environmental\",\"description\":\"D\","
           "\"rewardItemId\":\"sound_dragging\",\"steps\":" + stepsJson + "}"; }

std::string basementWithStep(const std::string& stepJson) {
    return "{\"schemaVersion\":1,\"taskRequiredAnomalies\":[\"a\"],\"anomalies\":[" +
           anomalyWithSteps("[" + stepJson + "]") + "]}"; }

const std::string& minimalPaperItem() {
    static const std::string value =
        R"({"id":"p","name":"P","category":"paper","chapter":"memories","viewText":"T"})";
    return value; }

const std::string& paperItem() {
    static const std::string value =
        R"({"id":"p","name":"P","category":"paper","chapter":"memories","viewText":"T","pickupPrompt":"Take P","viewAsset":"asset_p","audioCue":""})";
    return value; }

std::string explorationRoot(const std::string& items, const std::string& capacity = "4",
                            const std::string& minimumGrowth = "0",
                            const std::string& required = "[]") {
    return "{\"schemaVersion\":1,\"inventoryCapacity\":" + capacity +
           ",\"basementRule\":{\"minimumGrowthCollected\":" + minimumGrowth +
           ",\"requiredItemIds\":" + required + "},\"items\":[" + items + "]}"; }

struct RepairTempFile {
    std::string name;

    explicit RepairTempFile(const std::string& text) {
        static int counter = 0; name = "qa_repairs_validation_" + std::to_string(++counter) + ".json";
        std::ofstream out(name, std::ios::binary);
        out << text; }

    ~RepairTempFile() {
        std::error_code error; std::filesystem::remove(name, error); } };

using Matrix = std::array<std::array<float, 4>, 4>;

struct BridgeEngine {
    std::string key; float time = 0.0f;
    Matrix matrix{}; int textureLoads = 0;

    float getRunTime() const { return time; }
    void loadPhotoTexture(const std::string&, const char*) { ++textureLoads; }
    void changeStateofSubWindow(const std::string& k, bool visible) {
        if (visible)
            key = k; }
    void setInitialNodeModelMatrix(const std::string&, Matrix value) { matrix = value; } };

struct Prop {
    std::string node; std::string id;
    std::string room; std::array<float, 3> local{}; };

using Props = std::vector<Prop>;

Props baseProps() {
    return Props{{"PROP_Corridor_Photo_3_147", "photo_childhood", "corridor", {}}}; }

std::string clueEntry(const std::string& id, const std::string& node, int pickup, int zoom,
                      int normal, int alternate, int trigger, int overrideTransform,
                      const std::string& matrix = "1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1") {
    std::ostringstream out;
    out << id << ' ' << node << ' ' << pickup << ' ' << zoom << ' ' << normal << ' '
        << alternate << ' ' << trigger << ' ' << overrideTransform << ' ' << matrix << '\n';
    return out.str(); }

std::string cluePackage(int count, const std::string& entries) {
    return "CLUES1 " + std::to_string(count) + "\n" + entries; }

std::string corridorEntry() {
    return clueEntry("photo_childhood", "PROP_Corridor_Photo_3_147", 1, 1, 0, 0, 0, 0); } } // namespace

TEST(ConfigEditor, RealBasementConfigLoadsTextAndFileConsistently) {
    const auto path = qa::source("basement/config/anomalies.json"); const std::string text = readText(path);
    const auto fromText = basement::parse_basement_config_text(text, "anomalies.json"); const auto fromFile = basement::load_basement_config_file(path.u8string());
    EXPECT_TRUE(sameConfig(fromText, fromFile)); const auto again = basement::parse_basement_config_text(text, "anomalies.json");
    EXPECT_TRUE(sameConfig(fromText, again)); EXPECT_EQ(fromFile.schemaVersion, 1u);
    EXPECT_EQ(fromFile.anomalies.size(), 11u); EXPECT_EQ(fromFile.taskRequiredAnomalies.size(), 11u);
    std::size_t stepCount = 0;
    for (const auto& def : fromFile.anomalies)
        stepCount += def.steps.size();
    EXPECT_EQ(stepCount, 19u); }

TEST(ConfigEditor, RealRepairDefaultsPassBackendAndAnchors) {
    const auto path = qa::source("gameplay/repairs/defaults.json"); const std::string text = readText(path);
    const auto parsed = basement::parse_basement_config_text(text, "defaults.json"); const auto fromFile = basement::load_basement_config_file(path.u8string());
    EXPECT_TRUE(sameConfig(parsed, fromFile)); const std::string repairPath = path.u8string(); const basement::BasementConfig loaded = repairs::load(repairPath.c_str());
    EXPECT_TRUE(sameConfig(parsed, loaded)); EXPECT_EQ(loaded.anomalies.size(), 11u);
    EXPECT_EQ(loaded.taskRequiredAnomalies.size(), 11u); std::size_t stepCount = 0;
    for (const auto& def : loaded.anomalies)
        for (const auto& step : def.steps) {
            ++stepCount;
            EXPECT_NE(repairs::locate(step.id), nullptr) << def.id << "/" << step.id; }
    EXPECT_EQ(stepCount, 15u); }

TEST(ConfigEditor, RealExplorationConfigLoadsAndValidates) {
    const auto path = qa::source("exploration/config/collectibles.json"); const std::string text = readText(path);
    const auto fromText = exploration::parse_config_text(text, "collectibles.json"); const auto fromFile = exploration::load_config_file(path.u8string());
    EXPECT_TRUE(sameExploration(fromText, fromFile)); EXPECT_EQ(fromFile.inventoryCapacity, 24u);
    EXPECT_EQ(fromFile.basementRule.minimumGrowthCollected, 10u); EXPECT_EQ(fromFile.basementRule.requiredItemIds.size(), 3u);
    EXPECT_EQ(fromFile.items.size(), 23u); int clues = 0;
    int growth = 0;
    for (const auto& definition : fromFile.items) {
        EXPECT_FALSE(definition.id.empty()); EXPECT_FALSE(definition.name.empty());
        EXPECT_FALSE(definition.viewText.empty()); EXPECT_FALSE(definition.pickupPrompt.empty());
        if (definition.category == exploration::ItemCategory::MemoryClue) {
            ++clues; EXPECT_EQ(definition.chapter, exploration::Chapter::Sealed) << definition.id;
            EXPECT_FALSE(definition.audioCue.empty()) << definition.id; }
        else {
            ++growth;
            EXPECT_EQ(definition.chapter, exploration::Chapter::Memories) << definition.id; } }
    EXPECT_EQ(clues, 11); EXPECT_EQ(growth, 12);
    exploration::ExplorationService service(fromFile); EXPECT_EQ(service.catalog().size(), 23u);
    EXPECT_FALSE(service.progress().basementUnlocked); }

TEST(ConfigEditor, BasementRewardsCrossReferenceCatalog) {
    const auto basementConfig = basement::load_basement_config_file(
        qa::source_string("basement/config/anomalies.json"));
    const auto explorationConfig = exploration::load_config_file(
        qa::source_string("exploration/config/collectibles.json")); exploration::ExplorationService service(explorationConfig);
    std::set<std::string> clueIds;
    for (const auto& definition : explorationConfig.items)
        if (definition.category == exploration::ItemCategory::MemoryClue)
            clueIds.insert(definition.id); std::set<std::string> used;
    std::set<std::string> anomalyIds;
    for (const auto& def : basementConfig.anomalies) {
        anomalyIds.insert(def.id); const auto* reward = service.catalog().find(def.rewardItemId);
        ASSERT_NE(reward, nullptr) << def.id;
        EXPECT_EQ(reward->category, exploration::ItemCategory::MemoryClue) << def.id; EXPECT_EQ(reward->chapter, exploration::Chapter::Sealed) << def.id;
        EXPECT_FALSE(reward->audioCue.empty()) << def.id;
        EXPECT_TRUE(used.insert(def.rewardItemId).second) << def.id; }
    EXPECT_EQ(used, clueIds);
    for (const auto& id : basementConfig.taskRequiredAnomalies)
        EXPECT_EQ(anomalyIds.count(id), 1u) << id; }

TEST(ConfigEditor, BasementRootAndSchemaValidation) {
    EXPECT_NO_THROW((void)basement::parse_basement_config_text(
        basementRoot(defaultAnomaly()))); EXPECT_NE(basementError("[]").find("配置根节点必须是对象"), std::string::npos);
    EXPECT_NE(basementError("{}").find("缺少数值字段：schemaVersion"), std::string::npos);
    EXPECT_NE(basementError("{\"schemaVersion\":2,\"anomalies\":[]}")
                  .find("不支持的 schemaVersion"),
              std::string::npos);
    EXPECT_NE(basementError("{\"schemaVersion\":\"1\",\"anomalies\":[]}")
                  .find("缺少数值字段：schemaVersion"),
              std::string::npos);
    EXPECT_NE(basementError("{\"schemaVersion\":1.5,\"anomalies\":[]}")
                  .find("字段应为非负整数：schemaVersion"),
              std::string::npos);
    EXPECT_NE(basementError("{\"schemaVersion\":-1,\"anomalies\":[]}")
                  .find("字段应为非负整数：schemaVersion"),
              std::string::npos);
    EXPECT_NE(basementError("{\"schemaVersion\":0,\"anomalies\":[]}")
                  .find("不支持的 schemaVersion"),
              std::string::npos);
    EXPECT_NE(basementError("{\"schemaVersion\":1}").find("缺少 anomalies 数组"),
              std::string::npos);
    EXPECT_NE(basementError("{\"schemaVersion\":1,\"anomalies\":{}}")
                  .find("缺少 anomalies 数组"),
              std::string::npos); const std::string syntax = basementError("{", "qa-syntax.json");
    EXPECT_NE(syntax.find("解析地下室配置失败（qa-syntax.json）"), std::string::npos)
        << syntax; }

TEST(ConfigEditor, BasementRequiredAnomalyFieldsValidation) {
    EXPECT_NO_THROW((void)basement::parse_basement_config_text(
        basementRoot(defaultAnomaly())));
    auto expectMissing = [](const std::string& field) {
        std::string anomaly = defaultAnomaly(); const std::string token = "\"" + field + "\":";
        const auto position = anomaly.find(token); ASSERT_NE(position, std::string::npos) << field;
        const auto comma = anomaly.find(',', position); ASSERT_NE(comma, std::string::npos) << field;
        anomaly.erase(position, comma - position + 1); const std::string error = basementError(basementRoot(anomaly));
        EXPECT_NE(error.find("缺少字符串字段：" + field), std::string::npos)
            << field << ": " << error; }; expectMissing("id");
    expectMissing("name"); expectMissing("category");
    expectMissing("description"); expectMissing("rewardItemId");
    std::string anomaly = defaultAnomaly(); ASSERT_TRUE(replaceOnce(anomaly, "\"name\":\"A\"", "\"name\":42"));
    EXPECT_NE(basementError(basementRoot(anomaly)).find("缺少字符串字段：name"),
              std::string::npos); anomaly = defaultAnomaly();
    ASSERT_TRUE(replaceOnce(anomaly, "\"description\":\"D\"", "\"description\":null"));
    EXPECT_NE(basementError(basementRoot(anomaly)).find("缺少字符串字段：description"),
              std::string::npos); anomaly = defaultAnomaly();
    ASSERT_TRUE(replaceOnce(anomaly, "\"name\":\"A\"", "\"name\":\"\""));
    EXPECT_NO_THROW((void)basement::parse_basement_config_text(
        basementRoot(anomaly))); }

TEST(ConfigEditor, BasementUnknownCategoryAndActionErrors) {
    std::string anomaly = defaultAnomaly();
    ASSERT_TRUE(replaceOnce(anomaly, "\"category\":\"environmental\"",
                            "\"category\":\"spooky\"")); const std::string categoryError = basementError(basementRoot(anomaly));
    EXPECT_NE(categoryError.find("未知异常分类：spooky"), std::string::npos) << categoryError; anomaly = defaultAnomaly();
    ASSERT_TRUE(replaceOnce(anomaly, "\"action\":\"place_object\"",
                            "\"action\":\"teleport\"")); const std::string actionError = basementError(basementRoot(anomaly));
    EXPECT_NE(actionError.find("未知谜题动作：teleport"), std::string::npos) << actionError; }

TEST(ConfigEditor, BasementStepArrayAndFieldErrors) {
    const std::string missingSteps =
        R"({"id":"a","name":"A","category":"environmental","description":"D","rewardItemId":"sound_dragging"})";
    EXPECT_NE(basementError(basementRoot(missingSteps)).find("至少需要一个解谜步骤"),
              std::string::npos);
    EXPECT_NE(basementError(basementRoot(anomalyWithSteps("{}"))).find("至少需要一个解谜步骤"),
              std::string::npos);
    EXPECT_NE(basementError(basementRoot(anomalyWithSteps("[]"))).find("至少需要一个解谜步骤"),
              std::string::npos);
    EXPECT_NE(basementError(basementRoot(anomalyWithSteps("[5]")))
                  .find("steps[0] 必须是对象"),
              std::string::npos);
    EXPECT_NE(basementError(basementRoot(anomalyWithSteps(
                  "[{\"action\":\"place_object\",\"key\":\"k\",\"hint\":\"h\"}]")))
                  .find("缺少字符串字段：id"),
              std::string::npos);
    EXPECT_NE(basementError(basementRoot(anomalyWithSteps(
                  "[{\"id\":\"s\",\"key\":\"k\",\"hint\":\"h\"}]")))
                  .find("缺少字符串字段：action"),
              std::string::npos);
    EXPECT_NE(basementError(basementWithStep(
                  R"({"id":"s","action":"place_object","key":5,"hint":"h"})"))
                  .find("字段应为字符串：key"),
              std::string::npos);
    EXPECT_NE(basementError(basementWithStep(
                  R"({"id":"s","action":"place_object","key":"k","value":"x","hint":"h"})"))
                  .find("字段应为数值：value"),
              std::string::npos);
    EXPECT_NE(basementError(basementWithStep(
                  R"({"id":"s","action":"set_clock","key":"k","value":12,"tolerance":"x","hint":"h"})"))
                  .find("字段应为数值：tolerance"),
              std::string::npos);
    EXPECT_NE(basementError(basementWithStep(
                  R"({"id":"s","action":"place_object","key":"k","requires":5,"hint":"h"})"))
                  .find("字段应为字符串数组：requires"),
              std::string::npos);
    EXPECT_NE(basementError(basementWithStep(
                  R"({"id":"s","action":"place_object","key":"k","requires":[1],"hint":"h"})"))
                  .find("数组元素应为字符串：requires"),
              std::string::npos);
    EXPECT_NE(basementError(basementWithStep(
                  R"({"id":"s","action":"place_object","key":"k","hint":5})"))
                  .find("字段应为字符串：hint"),
              std::string::npos); }

TEST(ConfigEditor, BasementOptionalFieldsDefaultToZeroOrEmpty) {
    std::string anomaly =
        R"({"id":"a","name":"A","category":"environmental","description":"D","rewardItemId":"sound_dragging","steps":[{"id":"s","action":"place_object"}]})";
    const basement::BasementConfig config = basement::parse_basement_config_text(
        "{\"schemaVersion\":1,\"anomalies\":[" + anomaly + "]}"); EXPECT_TRUE(config.taskRequiredAnomalies.empty());
    ASSERT_EQ(config.anomalies.size(), 1u);
    EXPECT_TRUE(config.anomalies[0].trigger.requiredCompleted.empty()); EXPECT_EQ(config.anomalies[0].trigger.minimumResolvedAnomalies, 0u);
    ASSERT_EQ(config.anomalies[0].steps.size(), 1u);
    const auto& step = config.anomalies[0].steps[0]; EXPECT_TRUE(step.key.empty());
    EXPECT_DOUBLE_EQ(step.value, 0.0); EXPECT_DOUBLE_EQ(step.tolerance, 0.0);
    EXPECT_TRUE(step.prerequisites.empty()); EXPECT_TRUE(step.hint.empty());

    const std::string nulls =
        R"({"schemaVersion":1,"taskRequiredAnomalies":null,"anomalies":[{"id":"a","name":"A","category":"environmental","description":"D","rewardItemId":"sound_dragging","trigger":null,"steps":[{"id":"s","action":"place_object","key":null,"value":null,"tolerance":null,"requires":null,"hint":null}]}]})";
    const basement::BasementConfig nullConfig =
        basement::parse_basement_config_text(nulls); EXPECT_TRUE(nullConfig.taskRequiredAnomalies.empty());
    ASSERT_EQ(nullConfig.anomalies.size(), 1u);
    EXPECT_TRUE(nullConfig.anomalies[0].trigger.requiredCompleted.empty()); EXPECT_EQ(nullConfig.anomalies[0].trigger.minimumResolvedAnomalies, 0u);
    const auto& nullStep = nullConfig.anomalies[0].steps[0]; EXPECT_TRUE(nullStep.key.empty());
    EXPECT_DOUBLE_EQ(nullStep.value, 0.0); EXPECT_DOUBLE_EQ(nullStep.tolerance, 0.0);
    EXPECT_TRUE(nullStep.prerequisites.empty());
    EXPECT_TRUE(nullStep.hint.empty()); }

TEST(ConfigEditor, BasementTriggerAndTaskArrayValidation) {
    auto withTrigger = [](const std::string& trigger) {
        std::string anomaly = defaultAnomaly();
        EXPECT_TRUE(replaceOnce(anomaly, "\"steps\":",
                                "\"trigger\":" + trigger + ",\"steps\":")); return basementRoot(anomaly); };
    EXPECT_NE(basementError(withTrigger("5")).find("trigger 必须是对象"), std::string::npos);
    EXPECT_NE(basementError(withTrigger(R"({"requires":5})"))
                  .find("字段应为字符串数组：requires"),
              std::string::npos);
    EXPECT_NE(basementError(withTrigger(R"({"requires":[1]})"))
                  .find("数组元素应为字符串：requires"),
              std::string::npos);
    EXPECT_NE(basementError(withTrigger(R"({"requires":[],"minimumResolved":"x"})"))
                  .find("缺少数值字段：minimumResolved"),
              std::string::npos);
    EXPECT_NE(basementError(withTrigger(R"({"requires":[],"minimumResolved":-1})"))
                  .find("字段应为非负整数：minimumResolved"),
              std::string::npos);
    EXPECT_NE(basementError(withTrigger(R"({"requires":[],"minimumResolved":1.5})"))
                  .find("字段应为非负整数：minimumResolved"),
              std::string::npos);
    EXPECT_NO_THROW((void)basement::parse_basement_config_text(
        withTrigger(R"({"minimumResolved":0})")));
    EXPECT_NE(basementError("{\"schemaVersion\":1,\"taskRequiredAnomalies\":5,\"anomalies\":[]}")
                  .find("字段应为字符串数组：taskRequiredAnomalies"),
              std::string::npos);
    EXPECT_NE(basementError("{\"schemaVersion\":1,\"taskRequiredAnomalies\":[1],\"anomalies\":[]}")
                  .find("数组元素应为字符串：taskRequiredAnomalies"),
              std::string::npos);
    const auto nullTask = basement::parse_basement_config_text(
        "{\"schemaVersion\":1,\"taskRequiredAnomalies\":null,\"anomalies\":[]}");
    EXPECT_TRUE(nullTask.taskRequiredAnomalies.empty()); }

TEST(ConfigEditor, BasementDuplicateKeysAndMalformedJson) {
    const std::string duplicateRoot =
        R"({"schemaVersion":1,"schemaVersion":1,"anomalies":[]})"; EXPECT_NE(basementError(duplicateRoot).find("Duplicate JSON key"), std::string::npos);
    std::string anomaly = defaultAnomaly(); ASSERT_TRUE(replaceOnce(anomaly, "\"id\":\"a\"", "\"id\":\"a\",\"id\":\"b\""));
    EXPECT_NE(basementError(basementRoot(anomaly)).find("Duplicate JSON key"),
              std::string::npos);
    EXPECT_NE(basementError(basementRoot(defaultAnomaly()) + " trailing")
                  .find("Unexpected content"),
              std::string::npos);
    EXPECT_NE(basementError(R"({"schemaVersion":1,"anomalies":[],})")
                  .find("JSON object key must be a string"),
              std::string::npos);
    EXPECT_NE(basementError(R"({"schemaVersion":1,"anomalies":[],"note":"\u0041"})")
                  .find("Unsupported JSON escape"),
              std::string::npos);
    EXPECT_NE(basementError(R"({"schemaVersion":1,"anomalies":[],"x":NaN})")
                  .find("Invalid JSON"),
              std::string::npos);
    EXPECT_NE(basementError(R"({"schemaVersion":1,"anomalies":[],"x":'single'})")
                  .find("Invalid JSON"),
              std::string::npos);
    EXPECT_NE(basementError(R"({"schemaVersion":1,"anomalies":[],"x":"unterminated})")
                  .find("Unterminated JSON string"),
              std::string::npos); const std::string withSource = basementError("{", "editor-export.json");
    EXPECT_NE(withSource.find("editor-export.json"), std::string::npos) << withSource; }

TEST(ConfigEditor, ParseAcceptsSemanticErrorsThatConstructionRejects) {
    const std::string anomaly = defaultAnomaly(); const std::string duplicated = basementRoot(anomaly + "," + anomaly);
    EXPECT_NO_THROW((void)basement::parse_basement_config_text(duplicated)); EXPECT_NE(constructionError(duplicated).find("异常 ID 重复：a"), std::string::npos);

    std::string unknown = anomaly; ASSERT_TRUE(replaceOnce(unknown, "sound_dragging", "ghost_reward"));
    EXPECT_NO_THROW((void)basement::parse_basement_config_text(basementRoot(unknown)));
    EXPECT_NE(constructionError(basementRoot(unknown))
                  .find("奖励不在探索物品目录中：ghost_reward"),
              std::string::npos);

    std::string other = anomaly; ASSERT_TRUE(replaceOnce(other, "\"id\":\"a\"", "\"id\":\"b\""));
    const std::string sharedReward = basementRoot(anomaly + "," + other); EXPECT_NO_THROW((void)basement::parse_basement_config_text(sharedReward));
    EXPECT_NE(constructionError(sharedReward).find("多个异常不能绑定同一奖励：sound_dragging"),
              std::string::npos);

    const std::string noTask = "{\"schemaVersion\":1,\"anomalies\":[" + anomaly + "]}"; EXPECT_NO_THROW((void)basement::parse_basement_config_text(noTask));
    EXPECT_NE(constructionError(noTask).find("taskRequiredAnomalies 不能为空"),
              std::string::npos);

    std::string badPrerequisite = anomaly;
    ASSERT_TRUE(replaceOnce(badPrerequisite, "\"key\":\"k\"",
                            "\"key\":\"k\",\"requires\":[\"missing\"]")); EXPECT_NO_THROW((void)basement::parse_basement_config_text(basementRoot(badPrerequisite)));
    EXPECT_NE(constructionError(basementRoot(badPrerequisite)).find("无效前置步骤"),
              std::string::npos); }

TEST(ConfigEditor, BasementKeyActionToleranceBoundaryValidation) {
    EXPECT_NE(constructionError(basementWithStep(
                  R"({"id":"s","action":"dial_number","key":"abc","hint":"h"})"))
                  .find("密码必须包含数字"),
              std::string::npos);
    EXPECT_NE(constructionError(basementWithStep(
                  R"({"id":"s","action":"unlock_code","key":"","hint":"h"})"))
                  .find("缺少 key"),
              std::string::npos);
    EXPECT_TRUE(constructionError(basementWithStep(
                    R"({"id":"s","action":"unlock_code","key":"12-4","hint":"h"})"))
                    .empty());
    EXPECT_NE(constructionError(basementWithStep(
                  R"({"id":"s","action":"dial_number","key":"  ","hint":"h"})"))
                  .find("密码必须包含数字"),
              std::string::npos);
    EXPECT_NE(constructionError(basementWithStep(
                  R"({"id":"s","action":"set_clock","key":"clock","value":1440,"hint":"h"})"))
                  .find("SetClock 目标必须是 0~1439 的分钟数"),
              std::string::npos);
    EXPECT_NE(constructionError(basementWithStep(
                  R"({"id":"s","action":"set_clock","key":"clock","value":-1,"hint":"h"})"))
                  .find("SetClock 目标必须是 0~1439 的分钟数"),
              std::string::npos);
    EXPECT_NE(constructionError(basementWithStep(
                  R"({"id":"s","action":"set_clock","key":"clock","value":1.5,"hint":"h"})"))
                  .find("SetClock 目标必须是 0~1439 的分钟数"),
              std::string::npos);
    EXPECT_TRUE(constructionError(basementWithStep(
                    R"({"id":"s","action":"set_clock","key":"clock","value":1439,"hint":"h"})"))
                    .empty());
    EXPECT_NE(constructionError(basementWithStep(
                  R"({"id":"s","action":"tune_frequency","key":"radio","value":0,"hint":"h"})"))
                  .find("TuneFrequency 目标必须大于 0"),
              std::string::npos);
    EXPECT_NE(constructionError(basementWithStep(
                  R"({"id":"s","action":"tune_frequency","key":"radio","value":-2,"hint":"h"})"))
                  .find("TuneFrequency 目标必须大于 0"),
              std::string::npos);
    EXPECT_TRUE(constructionError(basementWithStep(
                    R"({"id":"s","action":"tune_frequency","key":"radio","value":0.001,"hint":"h"})"))
                    .empty());
    EXPECT_NE(constructionError(basementWithStep(
                  R"({"id":"s","action":"tune_frequency","key":"radio","value":103.7,"tolerance":-0.1,"hint":"h"})"))
                  .find("数值/容差无效"),
              std::string::npos);
    EXPECT_TRUE(constructionError(basementWithStep(
                    R"({"id":"s","action":"place_object","key":"k","value":999,"tolerance":-5,"hint":"h"})"))
                    .empty());
    EXPECT_NE(constructionError(basementWithStep(
                  R"({"id":"s","action":"set_clock","key":"clock","value":"197","hint":"h"})"))
                  .find("字段应为数值：value"),
              std::string::npos);
    EXPECT_NE(constructionError(basementWithStep(
                  R"({"id":"s","action":"set_clock","key":"clock","value":197,"tolerance":"x","hint":"h"})"))
                  .find("字段应为数值：tolerance"),
              std::string::npos);
    EXPECT_NE(constructionError(basementWithStep(
                  R"({"id":"s","action":"set_clock","value":197,"hint":"h"})"))
                  .find("缺少 key"),
              std::string::npos); }

TEST(ConfigEditor, ExplorationRootAndRuleValidation) {
    EXPECT_NO_THROW((void)exploration::parse_config_text(
        explorationRoot(minimalPaperItem()))); EXPECT_NE(explorationError("[]").find("配置根节点必须是对象"), std::string::npos);
    EXPECT_NE(explorationError("{}").find("缺少数值字段：schemaVersion"), std::string::npos);
    EXPECT_NE(explorationError("{\"schemaVersion\":2}")
                  .find("不支持的配置 schemaVersion"),
              std::string::npos);
    EXPECT_NE(explorationError("{\"schemaVersion\":1}")
                  .find("缺少数值字段：inventoryCapacity"),
              std::string::npos);
    EXPECT_NE(explorationError(explorationRoot(minimalPaperItem(), "0"))
                  .find("inventoryCapacity 必须大于 0"),
              std::string::npos);
    EXPECT_NE(explorationError(explorationRoot(minimalPaperItem(), "1.5"))
                  .find("字段应为非负整数：inventoryCapacity"),
              std::string::npos);
    EXPECT_NE(explorationError(explorationRoot(minimalPaperItem(), "4", "\"x\""))
                  .find("缺少数值字段：minimumGrowthCollected"),
              std::string::npos);
    EXPECT_NE(explorationError(explorationRoot(minimalPaperItem(), "4", "-1"))
                  .find("字段应为非负整数：minimumGrowthCollected"),
              std::string::npos);
    const std::string noRule = "{\"schemaVersion\":1,\"inventoryCapacity\":4,\"items\":[" +
                               minimalPaperItem() + "]}"; EXPECT_NE(explorationError(noRule).find("缺少 basementRule 对象"), std::string::npos);
    const std::string emptyRule =
        "{\"schemaVersion\":1,\"inventoryCapacity\":4,\"basementRule\":{},\"items\":[" +
        minimalPaperItem() + "]}";
    EXPECT_NE(explorationError(emptyRule).find("缺少数值字段：minimumGrowthCollected"),
              std::string::npos);
    const std::string noRequired =
        "{\"schemaVersion\":1,\"inventoryCapacity\":4,\"basementRule\":{\"minimumGrowthCollected\":0},\"items\":[" +
        minimalPaperItem() + "]}";
    EXPECT_NE(explorationError(noRequired).find("缺少数组字段：requiredItemIds"),
              std::string::npos);
    const std::string badRequired =
        "{\"schemaVersion\":1,\"inventoryCapacity\":4,\"basementRule\":{\"minimumGrowthCollected\":0,\"requiredItemIds\":[1]},\"items\":[" +
        minimalPaperItem() + "]}";
    EXPECT_NE(explorationError(badRequired).find("数组元素应为字符串：requiredItemIds"),
              std::string::npos);
    const std::string noItems =
        "{\"schemaVersion\":1,\"inventoryCapacity\":4,\"basementRule\":{\"minimumGrowthCollected\":0,\"requiredItemIds\":[]}}";
    EXPECT_NE(explorationError(noItems).find("缺少 items 数组"), std::string::npos); }

TEST(ConfigEditor, ExplorationItemFieldAndCategoryValidation) {
    EXPECT_NE(explorationError(explorationRoot("{}")).find("items[0] 缺少字符串字段：id"),
              std::string::npos);
    const std::string noItems =
        "{\"schemaVersion\":1,\"inventoryCapacity\":4,\"basementRule\":"
        "{\"minimumGrowthCollected\":0,\"requiredItemIds\":[]},\"items\":[]}";
    EXPECT_NE(explorationError(noItems).find("items 不能为空"),
              std::string::npos);
    EXPECT_NE(explorationError(explorationRoot("[5]")).find("items[0] 必须是对象"),
              std::string::npos);
    auto without = [](const std::string& field) {
        std::string item = paperItem(); const std::string token = "\"" + field + "\":";
        const auto position = item.find(token); EXPECT_NE(position, std::string::npos) << field;
        const auto comma = item.find(',', position); EXPECT_NE(comma, std::string::npos) << field;
        item.erase(position, comma - position + 1); return item; };
    for (const std::string& field : {"id", "name", "category", "chapter", "viewText"}) {
        const std::string error = explorationError(explorationRoot(without(field)));
        EXPECT_NE(error.find("缺少字符串字段：" + field), std::string::npos) << error; }
    std::string item = paperItem(); ASSERT_TRUE(replaceOnce(item, "\"name\":\"P\"", "\"name\":5"));
    EXPECT_NE(explorationError(explorationRoot(item)).find("缺少字符串字段：name"),
              std::string::npos); item = paperItem();
    ASSERT_TRUE(replaceOnce(item, "\"category\":\"paper\"", "\"category\":\"spooky\""));
    EXPECT_NE(explorationError(explorationRoot(item)).find("未知物品分类：spooky"),
              std::string::npos); item = paperItem();
    ASSERT_TRUE(replaceOnce(item, "\"chapter\":\"memories\"", "\"chapter\":\"unknown\""));
    EXPECT_NE(explorationError(explorationRoot(item)).find("未知章节：unknown"),
              std::string::npos); item = paperItem();
    ASSERT_TRUE(replaceOnce(item, "\"category\":\"paper\"", "\"category\":\"memory_clue\""));
    ASSERT_TRUE(replaceOnce(item, "\"chapter\":\"memories\"", "\"chapter\":\"sealed\""));
    EXPECT_NE(explorationError(explorationRoot(item)).find("记忆线索必须配置 audioCue：p"),
              std::string::npos); item = paperItem();
    ASSERT_TRUE(replaceOnce(item, "\"id\":\"p\"", "\"id\":\"\""));
    EXPECT_NE(explorationError(explorationRoot(item)).find("物品 ID 不能为空"),
              std::string::npos); item = paperItem();
    ASSERT_TRUE(replaceOnce(item, "\"name\":\"P\"", "\"name\":\"\""));
    EXPECT_NE(explorationError(explorationRoot(item)).find("物品名称不能为空：p"),
              std::string::npos); item = paperItem();
    ASSERT_TRUE(replaceOnce(item, "\"viewText\":\"T\"", "\"viewText\":\"\""));
    EXPECT_NE(explorationError(explorationRoot(item)).find("物品查看文本不能为空：p"),
              std::string::npos); item = paperItem();
    ASSERT_TRUE(replaceOnce(item, "\"pickupPrompt\":\"Take P\"", "\"pickupPrompt\":5"));
    EXPECT_NE(explorationError(explorationRoot(item)).find("字段应为字符串：pickupPrompt"),
              std::string::npos); }

TEST(ConfigEditor, ExplorationSemanticRulesAndPromptDefaults) {
    const std::string sharedItems = paperItem() + "," + paperItem(); const std::string duplicate = explorationRoot(sharedItems);
    EXPECT_NE(explorationError(duplicate).find("物品 ID 重复：p"), std::string::npos);
    EXPECT_NE(explorationError(explorationRoot(minimalPaperItem(), "4", "2"))
                  .find("minimumGrowthCollected 超过成长资料总数"),
              std::string::npos);
    EXPECT_NE(explorationError(explorationRoot(minimalPaperItem(), "4", "0",
                                               "[\"missing_required\"]"))
                  .find("basementRule 引用了未知物品：missing_required"),
              std::string::npos);
    EXPECT_NE(explorationError(explorationRoot(minimalPaperItem(), "4", "0",
                                               "[\"p\",\"p\"]"))
                  .find("basementRule.requiredItemIds 含重复项：p"),
              std::string::npos);
    const auto defaults = exploration::parse_config_text(
        explorationRoot(minimalPaperItem())); ASSERT_EQ(defaults.items.size(), 1u);
    EXPECT_EQ(defaults.items[0].pickupPrompt, "拾取「P」"); EXPECT_TRUE(defaults.items[0].viewAsset.empty());
    EXPECT_TRUE(defaults.items[0].audioCue.empty());
    const auto explicitPrompt = exploration::parse_config_text(
        explorationRoot(paperItem())); ASSERT_EQ(explicitPrompt.items.size(), 1u);
    EXPECT_EQ(explicitPrompt.items[0].pickupPrompt, "Take P"); EXPECT_EQ(explicitPrompt.items[0].viewAsset, "asset_p");
    EXPECT_TRUE(explicitPrompt.items[0].audioCue.empty()); std::string clue = paperItem();
    ASSERT_TRUE(replaceOnce(clue, "\"category\":\"paper\"", "\"category\":\"memory_clue\""));
    ASSERT_TRUE(replaceOnce(clue, "\"chapter\":\"memories\"", "\"chapter\":\"sealed\""));
    ASSERT_TRUE(replaceOnce(clue, "\"audioCue\":\"\"", "\"audioCue\":\"cue_1\""));
    const auto clueConfig = exploration::parse_config_text(explorationRoot(clue)); ASSERT_EQ(clueConfig.items.size(), 1u);
    EXPECT_EQ(clueConfig.items[0].category, exploration::ItemCategory::MemoryClue); EXPECT_EQ(clueConfig.items[0].chapter, exploration::Chapter::Sealed);
    EXPECT_EQ(clueConfig.items[0].audioCue, "cue_1"); }

TEST(ConfigEditor, CluePackageReadAndConfigure) {
    clues::Bridge bridge; Props props = baseProps();
    const std::string entries =
        corridorEntry() +
        clueEntry("secret_note", "BSMT_Prop_Workshop_Toolbox_279", 0, 0, 0, 0, 2, 1,
                  "1 0 0 0 0 1 0 0 0 0 1 0 6.54 2 -7 1"); std::istringstream input(cluePackage(2, entries));
    bridge.read(input, props); EXPECT_TRUE(bridge.active());
    const auto* photo = bridge.find("photo_childhood"); ASSERT_NE(photo, nullptr);
    EXPECT_EQ(photo->node, "PROP_Corridor_Photo_3_147"); EXPECT_EQ(photo->pickup, 1);
    EXPECT_EQ(photo->zoom, 1); EXPECT_EQ(photo->normal, 0);
    EXPECT_EQ(photo->alternate, 0); EXPECT_EQ(photo->trigger, 0);
    EXPECT_EQ(photo->overrideTransform, 0); EXPECT_EQ(bridge.atNode("PROP_Corridor_Photo_3_147"), photo);
    const auto* note = bridge.atNode("BSMT_Prop_Workshop_Toolbox_279"); ASSERT_NE(note, nullptr);
    EXPECT_EQ(note->id, "secret_note"); EXPECT_EQ(note->trigger, 2);
    EXPECT_EQ(note->overrideTransform, 1); EXPECT_FLOAT_EQ(note->matrix[12], 6.54f);
    ASSERT_EQ(props.size(), 1u);
    EXPECT_EQ(props[0].id, "photo_childhood"); EXPECT_EQ(props[0].node, "PROP_Corridor_Photo_3_147");
    EXPECT_EQ(props[0].room, "corridor"); BridgeEngine engine;
    bridge.configure<Matrix>(engine); EXPECT_FLOAT_EQ(engine.matrix[3][0], 6.54f);
    EXPECT_FLOAT_EQ(engine.matrix[3][1], 2.0f); EXPECT_FLOAT_EQ(engine.matrix[3][2], -7.0f);
    EXPECT_FLOAT_EQ(engine.matrix[3][3], 1.0f); bridge.start(engine);
    EXPECT_EQ(engine.textureLoads, 0); }

TEST(ConfigEditor, ClueShowAndPreviewTriggerBehavior) {
    clues::Bridge bridge; Props props = baseProps();
    std::istringstream input(cluePackage(1, corridorEntry())); bridge.read(input, props);
    const auto* stored = bridge.find("photo_childhood"); ASSERT_NE(stored, nullptr);
    BridgeEngine engine; clues::Entry entry = *stored;
    EXPECT_FALSE(bridge.show(engine, nullptr, {true, true, true})); EXPECT_FALSE(bridge.show(engine, &entry, {true, true, true}));
    entry.normal = 1; entry.alternate = 1;
    entry.trigger = 0; EXPECT_TRUE(bridge.show(engine, &entry, {false, false, false}));
    EXPECT_EQ(engine.key, entry.key(false)); EXPECT_TRUE(bridge.show(engine, &entry, {true, false, false}));
    EXPECT_EQ(engine.key, entry.key(true)); entry.trigger = 1;
    EXPECT_TRUE(bridge.show(engine, &entry, {false, true, false})); EXPECT_EQ(engine.key, entry.key(true));
    EXPECT_TRUE(bridge.show(engine, &entry, {true, false, true})); EXPECT_EQ(engine.key, entry.key(false));
    entry.trigger = 2; EXPECT_TRUE(bridge.show(engine, &entry, {false, false, true}));
    EXPECT_EQ(engine.key, entry.key(true)); EXPECT_TRUE(bridge.show(engine, &entry, {true, true, false}));
    EXPECT_EQ(engine.key, entry.key(false)); entry.zoom = 0;
    EXPECT_FALSE(bridge.show(engine, &entry, {true, true, true}));

    clues::Entry previewEntry = *stored; previewEntry.pickup = 1;
    previewEntry.zoom = 1; previewEntry.normal = 1;
    previewEntry.alternate = 1; clues::PickupPreview preview;
    preview.start(nullptr, 0.0f); EXPECT_FALSE(preview.show(engine));
    for (int trigger = 0; trigger < 3; ++trigger) {
        previewEntry.trigger = trigger; engine.time = 10.0f;
        preview.start(&previewEntry, engine.time); EXPECT_TRUE(preview.show(engine));
        EXPECT_EQ(engine.key, previewEntry.key(true)); engine.time = 11.49f;
        EXPECT_TRUE(preview.show(engine)); EXPECT_EQ(engine.key, previewEntry.key(true));
        engine.time = 11.5f; EXPECT_FALSE(preview.show(engine));
        preview.start(&previewEntry, engine.time); preview.clear();
        EXPECT_FALSE(preview.show(engine)); }
    previewEntry.pickup = 0; preview.start(&previewEntry, engine.time);
    EXPECT_FALSE(preview.show(engine)); previewEntry.pickup = 1;
    previewEntry.zoom = 0; preview.start(&previewEntry, engine.time);
    EXPECT_FALSE(preview.show(engine)); previewEntry.zoom = 1;
    previewEntry.alternate = 0; preview.start(&previewEntry, engine.time);
    EXPECT_FALSE(preview.show(engine)); }

TEST(ConfigEditor, CluePackageRejectsMalformedInputAndKeepsPreviousPackage) {
    auto expectReject = [](const std::string& text) {
        clues::Bridge bridge; Props props = baseProps();
        std::istringstream input(text); EXPECT_THROW(bridge.read(input, props), std::runtime_error);
        EXPECT_FALSE(bridge.active()); }; expectReject("CLUEZ1 1\n" + corridorEntry());
    expectReject("CLUES1 0\n"); expectReject(cluePackage(129, corridorEntry()));
    expectReject(cluePackage(1, clueEntry("photo_childhood", "PROP_Corridor_Photo_3_147",
                                          2, 1, 0, 0, 0, 0)));
    expectReject(cluePackage(1, clueEntry("photo_childhood", "PROP_Corridor_Photo_3_147",
                                          1, 1, 0, 1, 3, 0)));
    expectReject(cluePackage(1, clueEntry("photo_childhood", "PROP_Corridor_Photo_3_147",
                                          1, 1, 0, 0, 0, 0,
                                          "10001 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1")));
    expectReject(cluePackage(2, corridorEntry() +
                                    clueEntry("note", "PROP_Corridor_Photo_3_147",
                                              0, 0, 0, 0, 0, 0)));
    expectReject(cluePackage(2, corridorEntry() +
                                    clueEntry("photo_childhood", "BSMT_Prop_Workshop_Toolbox_279",
                                              0, 0, 0, 0, 0, 0))); expectReject(cluePackage(1, clueEntry("photo_childhood", "-", 1, 0, 0, 0, 0, 1)));
    expectReject(cluePackage(2, corridorEntry() +
                                    clueEntry("bad$id", "BSMT_Prop_Workshop_Toolbox_279",
                                              0, 0, 0, 0, 0, 0)));
    expectReject(cluePackage(1, clueEntry("photo_childhood", "BSMT_Unknown_Node_1",
                                          1, 0, 0, 0, 0, 0))); expectReject(cluePackage(1, corridorEntry()) + "junk");
    expectReject("CLUES1 2\n" + corridorEntry());
    expectReject(cluePackage(1, clueEntry("photo_childhood", "BSMT_Prop_Workshop_Toolbox_279",
                                          1, 0, 0, 0, 0, 0)));

    clues::Bridge bridge; Props props = baseProps();
    std::istringstream good(cluePackage(1, corridorEntry())); bridge.read(good, props);
    ASSERT_TRUE(bridge.active());
    std::istringstream broken("CLUES1 1\nbad\n"); EXPECT_THROW(bridge.read(broken, props), std::runtime_error);
    EXPECT_TRUE(bridge.active()); ASSERT_NE(bridge.find("photo_childhood"), nullptr);
    EXPECT_NE(bridge.atNode("PROP_Corridor_Photo_3_147"), nullptr); ASSERT_EQ(props.size(), 1u);
    EXPECT_EQ(props[0].id, "photo_childhood"); }

TEST(ConfigEditor, ClueRepairConfigBackendRejectsInvalidEdits) {
    const std::string valid = readText(qa::source("gameplay/repairs/defaults.json")); {
        RepairTempFile file(valid);
        EXPECT_NO_THROW((void)repairs::load(file.name.c_str())); }
    auto expectRejected = [](const std::string& text) {
        RepairTempFile file(text);
        try {
            (void)repairs::load(file.name.c_str());
            ADD_FAILURE() << "expected repair backend to reject the edited config"; }
        catch (const std::runtime_error& error) {
            EXPECT_NE(std::string(error.what())
                          .find("Invalid chapter 2 repair configuration"),
                      std::string::npos)
                << error.what(); } }; std::string text = valid;
    ASSERT_TRUE(replaceOnce(text, "\"key\": \"0317\"", "\"key\": \"03A7\""));
    expectRejected(text); text = valid;
    ASSERT_TRUE(replaceOnce(text, "\"key\": \"0317\"", "\"key\": \"031712345\""));
    expectRejected(text); text = valid;
    ASSERT_TRUE(replaceOnce(text, "\"key\": \"0317\"", "\"key\": \"0\""));
    expectRejected(text); text = valid;
    ASSERT_GT(replaceAll(text, "\"value\": 2,", "\"value\": 16,"), 0u);
    expectRejected(text); text = valid;
    ASSERT_GT(replaceAll(text, "\"action\": \"collect_part\"",
                         "\"action\": \"place_object\""),
              0u); expectRejected(text);
    text = valid;
    ASSERT_GT(replaceAll(text, "BSMT_Prop_Main_Ladder_281", "BSMT_Prop_Main_Ladder_999"),
              0u); expectRejected(text);
    text = valid; const auto lastRequired = text.rfind("\"storage_locked\",");
    ASSERT_NE(lastRequired, std::string::npos);
    text.erase(lastRequired, std::string("\"storage_locked\",").size()); expectRejected(text);
    text = valid; const auto phone = text.find("\"id\": \"phone_ringing\"");
    ASSERT_NE(phone, std::string::npos);
    const auto requiresPosition = text.find("\"requires\": []", phone); ASSERT_NE(requiresPosition, std::string::npos);
    text.replace(requiresPosition, std::string("\"requires\": []").size(),
                 "\"requires\": [\"emergency_call\"]"); expectRejected(text);
    expectRejected("{\"schemaVersion\":1,\"taskRequiredAnomalies\":[],\"anomalies\":[]}"); }
