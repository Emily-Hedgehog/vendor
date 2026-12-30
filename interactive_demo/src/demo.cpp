#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include "exploration/exploration_system.h"
#include "basement/anomaly_system.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <deque>
#include <exception>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <cstdlib>
#include <filesystem>

namespace I = ImGui;
using namespace exploration;
using namespace basement;

namespace
{
const ImVec4 kBg(0.055f, 0.065f, 0.09f, 1.0f);
const ImVec4 kPanel(0.10f, 0.115f, 0.155f, 1.0f);
const ImVec4 kPanel2(0.13f, 0.15f, 0.20f, 1.0f);
const ImVec4 kAmber(0.96f, 0.72f, 0.38f, 1.0f);
const ImVec4 kTeal(0.42f, 0.82f, 0.74f, 1.0f);
const ImVec4 kRed(0.96f, 0.48f, 0.45f, 1.0f);
const ImVec4 kDim(0.58f, 0.63f, 0.72f, 1.0f);
const ImVec4 kInk(0.93f, 0.94f, 0.96f, 1.0f);
const ImVec4 kGold(0.98f, 0.85f, 0.50f, 1.0f);

struct DemoApp
{
    ExplorationService* exploration = nullptr;
    BasementAnomalySystem* basement = nullptr;
    std::unique_ptr<ExplorationConfig> config;
    std::unique_ptr<ExplorationService> ownedExploration;
    std::unique_ptr<BasementAnomalySystem> ownedBasement;
    std::optional<ItemView> detail;
    std::string selectedItem;
    std::string selectedAnomaly;
    std::string message;
    bool messageGood = true;
    int chapter = 0;
    int bagFilter = 0;
    std::deque<std::string> logs;
    std::string latestCue;
    double cueTime = -100.0;
    char codeInput[32] = "";
    float radioFreq = 88.0f;
    int clockMinutes = 0;
    std::string basementMessage = "选择左侧一个异常开始调查。";
    bool basementMessageGood = true;

    void reset()
    {
        config = std::make_unique<ExplorationConfig>(load_config_file(std::string(DEMO_SOURCE_ROOT) + "/exploration/config/collectibles.json"));
        ownedExploration = std::make_unique<ExplorationService>(*config);
        ownedBasement = std::make_unique<BasementAnomalySystem>(
            load_basement_config_file(std::string(DEMO_SOURCE_ROOT) + "/basement/config/anomalies.json"),
            *ownedExploration);
        exploration = ownedExploration.get();
        basement = ownedBasement.get();
        detail.reset(); selectedItem.clear(); selectedAnomaly.clear();
        message.clear(); chapter = 0; bagFilter = 0; logs.clear();
        latestCue.clear(); cueTime = -100.0;
        codeInput[0] = '\0'; radioFreq = 88.0f; clockMinutes = 0;
        basementMessage = "选择左侧一个异常开始调查。"; basementMessageGood = true;
        log("进入老宅。先在一楼寻找成长资料。");
    }

    void log(const std::string& text)
    {
        logs.push_back(text);
        if (logs.size() > 40) logs.pop_front();
    }

    void drainEvents()
    {
        for (const auto& event : exploration->drainEvents())
        {
            const auto* item = exploration->catalog().find(event.itemId);
            const std::string name = item ? item->name : event.itemId;
            if (event.type == ExplorationEventType::ItemCollected)
            {
                log("获得「" + name + "」。");
                if (item && !item->audioCue.empty())
                {
                    latestCue = item->audioCue;
                    cueTime = I::GetTime();
                    log("记忆声片已封存：" + name + "（" + item->audioCue + "）");
                }
            }
            else if (event.type == ExplorationEventType::ItemViewed && event.firstTime)
                log("首次查看「" + name + "」。");
            else if (event.type == ExplorationEventType::BasementUnlocked)
                log("成长资料已达标：地下室入口解锁！");
        }
        for (const auto& event : basement->drainEvents())
        {
            if (event.type == BasementEventType::AnomalyActivated)
                log("新异常出现：" + event.message);
            else if (event.type == BasementEventType::AnomalyResolved)
                log(event.message);
            else if (event.type == BasementEventType::TaskCompleted)
                log("★ " + event.message);
            else if (event.type == BasementEventType::Escaped)
                log("★ " + event.message);
        }
    }

    InteractionCandidate candidateFor(const ItemDefinition& item) const
    {
        InteractionCandidate candidate;
        candidate.interactableId = "demo:" + item.id;
        candidate.itemId = item.id;
        candidate.position = {0.0f, 0.0f, -1.2f};
        return candidate;
    }

    void clickItem(const ItemDefinition& item)
    {
        if (exploration->inventory().contains(item.id))
        {
            ViewResult result = exploration->openItem(item.id);
            if (result.succeeded()) { detail = result.view; message = result.message; messageGood = true; }
            drainEvents();
            return;
        }
        selectedItem = item.id;
        message = exploration->queryHint(candidateFor(item)).text;
        messageGood = true;
        detail.reset();
    }

    void pickSelected()
    {
        const ItemDefinition* item = exploration->catalog().find(selectedItem);
        if (!item) return;
        const PlayerView view{{0, 0, 0}, {0, 0, -1}};
        const auto best = exploration->selectInteractable(view, {candidateFor(*item)});
        if (!best) { message = "当前视角/距离内没有可选目标。"; messageGood = false; return; }
        const PickupResult result = exploration->pickUp(*best);
        message = result.message; messageGood = result.succeeded();
        if (result.succeeded())
        {
            ViewResult viewResult = exploration->openItem(item->id);
            if (viewResult.succeeded()) detail = viewResult.view;
            selectedItem.clear();
        }
        drainEvents();
    }

    void quickCollect()
    {
        for (const auto& item : config->items)
        {
            if (item.category == ItemCategory::MemoryClue) continue;
            if (exploration->progress().basementUnlocked) break;
            exploration->pickUp(candidateFor(item));
            drainEvents();
        }
        message = exploration->progress().basementUnlocked
            ? "成长资料达标，可以去地下室了。"
            : "资料还不够。";
        messageGood = exploration->progress().basementUnlocked;
    }

    void enterBasement()
    {
        if (!exploration->progress().basementUnlocked)
        {
            message = "资料尚未达标，地下室入口仍然锁着。";
            messageGood = false;
            return;
        }
        basement->enterBasement();
        chapter = 1;
        drainEvents();
        auto active = basement->activeAnomalies();
        if (!active.empty()) selectedAnomaly = active.front();
        basementMessage = "地下室的异常开始出现了。";
        basementMessageGood = true;
    }

    void doAction(const PuzzleAction& action)
    {
        const ActionResult result = basement->perform(action);
        basementMessage = result.message;
        basementMessageGood = result.progressed();
        drainEvents();
    }

    void selectAnomaly(const std::string& id)
    {
        selectedAnomaly = id;
        codeInput[0] = '\0'; radioFreq = 88.0f; clockMinutes = 0;
        basementMessage = "按照提示操作异常物体。";
        basementMessageGood = true;
    }

    bool stepDone(const AnomalyRuntimeState& state, const std::string& id) const
    {
        return std::find(state.completedSteps.begin(), state.completedSteps.end(), id) != state.completedSteps.end();
    }

    void heading(const char* text, ImFont* font, float size, const ImVec4& color)
    {
        I::PushFont(font, size); I::PushStyleColor(ImGuiCol_Text, color);
        I::TextUnformatted(text); I::PopStyleColor(); I::PopFont();
    }

    bool accentButton(const char* label, const ImVec2& size = {0, 0}, bool teal = false)
    {
        I::PushStyleColor(ImGuiCol_Button, teal ? ImVec4(0.16f, 0.42f, 0.40f, 1) : ImVec4(0.45f, 0.30f, 0.11f, 1));
        I::PushStyleColor(ImGuiCol_ButtonHovered, teal ? ImVec4(0.22f, 0.55f, 0.52f, 1) : ImVec4(0.62f, 0.42f, 0.16f, 1));
        I::PushStyleColor(ImGuiCol_ButtonActive, teal ? ImVec4(0.14f, 0.36f, 0.34f, 1) : ImVec4(0.38f, 0.25f, 0.08f, 1));
        const bool clicked = I::Button(label, size);
        I::PopStyleColor(3);
        return clicked;
    }

    void drawHeader(ImFont* title, float width)
    {
        heading("老宅  ·  回忆与封存", title, 31.0f, kGold);
        I::SameLine();
        I::TextColored(kDim, "    任务一 + 任务四  独立可视化演示（真实模块驱动）");
        I::SameLine(width - 110.0f);
        if (I::Button("重置演示")) reset();
        I::Spacing();
        const ProgressSummary p = exploration->progress();
        I::TextColored(kDim, "总收集");
        I::SameLine(90.0f);
        I::PushStyleColor(ImGuiCol_PlotHistogram, kAmber);
        char overlay[96];
        std::snprintf(overlay, sizeof(overlay), "%zu / %zu 件（%.0f%%）", p.collectedItems, p.totalItems, p.completionPercent);
        I::ProgressBar(p.completionPercent / 100.0f, ImVec2(330.0f, 14.0f), overlay);
        I::PopStyleColor();
        I::SameLine(); I::TextColored(kDim, "成长资料");
        I::SameLine(); I::PushStyleColor(ImGuiCol_PlotHistogram, kTeal);
        char g[64]; std::snprintf(g, sizeof(g), "%zu / %zu", p.growthCollected, p.growthTotal);
        I::ProgressBar(float(p.growthCollected) / float(p.growthTotal), ImVec2(150.0f, 14.0f), g);
        I::PopStyleColor();
        I::SameLine(); I::TextColored(kDim, "记忆线索");
        I::SameLine(); I::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.68f, 0.52f, 0.90f, 1));
        std::snprintf(g, sizeof(g), "%zu / %zu", p.clueCollected, p.clueTotal);
        I::ProgressBar(float(p.clueCollected) / float(p.clueTotal), ImVec2(150.0f, 14.0f), g);
        I::PopStyleColor();
        I::Spacing();
    }

    void drawChapterTabs()
    {
        if (chapter == 0)
        {
            accentButton("第一章 · 回忆（一楼探索）", ImVec2(290, 38), false);
            I::SameLine();
            I::BeginDisabled(!exploration->progress().basementUnlocked);
            if (accentButton("第二章 · 封存（地下室）", ImVec2(290, 38), true)) enterBasement();
            I::EndDisabled();
            if (!exploration->progress().basementUnlocked)
            {
                I::SameLine(); I::TextColored(kDim, "地下室尚未解锁：成长资料还差 %zu 件，缺 %zu 项必需资料",
                    exploration->progress().growthStillNeeded, exploration->progress().missingRequiredItems.size());
            }
        }
        else
        {
            accentButton("第一章 · 回忆（一楼探索）", ImVec2(290, 38), false);
            I::SameLine();
            accentButton("第二章 · 封存（地下室）", ImVec2(290, 38), true);
        }
        I::Separator(); I::Spacing();
    }

    void drawLogs(float height)
    {
        I::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.07f, 0.08f, 0.11f, 1));
        I::BeginChild("logs", ImVec2(0, height), ImGuiChildFlags_Borders);
        I::TextColored(kDim, "事件日志");
        const int first = int(logs.size()) > 4 ? int(logs.size()) - 4 : 0;
        for (int i = first; i < int(logs.size()); ++i)
            I::TextWrapped("· %s", logs[size_t(i)].c_str());
        I::EndChild(); I::PopStyleColor();
    }

    void drawCuePlayer()
    {
        if (latestCue.empty()) { I::TextColored(kDim, "还没有回收记忆声片。"); return; }
        const double age = I::GetTime() - cueTime;
        I::TextColored(kIvory(), "正在回放：");
        I::SameLine(); I::TextColored(kAmber, "%s", latestCue.c_str());
        I::SameLine(); I::TextColored(kDim, age < 6.0 ? "  [界面声波模拟]" : "  [已播放完]");
        I::PushStyleColor(ImGuiCol_PlotHistogram, kAmber);
        const int frames = 44;
        for (int i = 0; i < frames; ++i)
        {
            const float phase = float(I::GetTime()) * 6.0f + float(i) * 0.55f;
            const float h = age < 6.0 ? (0.25f + 0.75f * std::abs(std::sin(phase)) * (0.5f + 0.5f * std::sin(float(i) * 0.37f))) : 0.08f;
            char label[8]; std::snprintf(label, sizeof(label), "##w%d", i);
            I::ProgressBar(h, ImVec2(7.0f, 26.0f), "");
            if (i + 1 < frames) I::SameLine(0, 2);
        }
        I::PopStyleColor();
    }

    static ImVec4 kIvory() { return ImVec4(0.98f, 0.86f, 0.66f, 1); }

    void drawGrowthRoom(ImFont* title, ImFont* bold, float height)
    {
        const float availW = I::GetContentRegionAvail().x;
        const float leftW = availW * 0.54f;
        I::PushStyleColor(ImGuiCol_ChildBg, kPanel);
        I::BeginChild("room", ImVec2(leftW, height), ImGuiChildFlags_Borders);
        heading("第一章 · 回忆  —  一楼探索", title, 24.0f, kIvory());
        I::TextWrapped("老宅很暗。点击地上的旧物会有交互提示，再确认拾取。照片、书籍、纸张都是成长资料；收集达标后地下室入口会解锁。");
        I::Spacing();
        if (I::Button("演示：自动拾取直到解锁地下室")) quickCollect();
        I::Spacing(); I::Separator(); I::Spacing();
        const float buttonW = (I::GetContentRegionAvail().x - 12.0f) * 0.5f;
        int index = 0;
        for (const auto& item : config->items)
        {
            if (item.category == ItemCategory::MemoryClue) continue;
            const bool owned = exploration->inventory().contains(item.id);
            const bool chosen = selectedItem == item.id;
            const char* kind = item.category == ItemCategory::Photo ? "照片" : item.category == ItemCategory::Book ? "书籍" : "纸张";
            ImVec4 color = chosen ? ImVec4(0.36f, 0.28f, 0.14f, 1) : owned ? ImVec4(0.13f, 0.25f, 0.23f, 1) : ImVec4(0.16f, 0.18f, 0.25f, 1);
            I::PushStyleColor(ImGuiCol_Button, color);
            char label[128]; std::snprintf(label, sizeof(label), "[%s] %s%s", kind, item.name.c_str(), owned ? "  已收集" : "");
            if (I::Button(label, ImVec2(buttonW, 42.0f))) clickItem(item);
            I::PopStyleColor();
            if (++index % 2 != 0) I::SameLine();
        }
        I::Spacing(); I::Separator(); I::Spacing();
        if (const ItemDefinition* chosen = exploration->catalog().find(selectedItem))
        {
            heading("发现物品", bold, 19.0f, kAmber);
            I::TextWrapped("%s", chosen->name.c_str());
            I::TextColored(kIvory(), "交互提示：%s", exploration->queryHint(candidateFor(*chosen)).text.c_str());
            if (accentButton("  确认拾取  ", ImVec2(190, 40))) pickSelected();
        }
        else if (!message.empty())
            I::TextColored(messageGood ? kTeal : kRed, "%s", message.c_str());
        I::EndChild(); I::PopStyleColor();
        I::SameLine();
        drawBackpack(bold, height);
    }

    void drawBackpack(ImFont* bold, float height)
    {
        I::PushStyleColor(ImGuiCol_ChildBg, kPanel);
        I::BeginChild("bag", ImVec2(0, height), ImGuiChildFlags_Borders);
        heading("背包  ·  物品与记忆线索", bold, 23.0f, kTeal);
        if (I::Button("全部")) bagFilter = 0; I::SameLine();
        if (I::Button("成长资料")) bagFilter = 1; I::SameLine();
        if (I::Button("记忆线索")) bagFilter = 2;
        I::Separator();
        const auto& entries = exploration->inventory().entries();
        if (entries.empty()) I::TextColored(kDim, "背包还是空的。拾取物品后会按获得顺序出现在这里。");
        for (const auto& entry : entries)
        {
            if (bagFilter == 1 && entry.group != ItemGroup::GrowthMaterial) continue;
            if (bagFilter == 2 && entry.group != ItemGroup::MemoryClue) continue;
            const ItemDefinition* def = exploration->catalog().find(entry.itemId);
            if (!def) continue;
            const bool selected = detail && detail->itemId == entry.itemId;
            ImVec4 color = selected ? ImVec4(0.30f, 0.25f, 0.16f, 1) : ImVec4(0.15f, 0.17f, 0.23f, 1);
            I::PushStyleColor(ImGuiCol_Button, color);
            char label[160]; std::snprintf(label, sizeof(label), "%s%s   %s", entry.viewed ? " " : "● ", def->name.c_str(), to_string(entry.category));
            if (I::Button(label, ImVec2(I::GetContentRegionAvail().x, 32.0f))) clickItem(*def);
            I::PopStyleColor();
        }
        if (detail)
        {
            I::Spacing(); I::Separator(); I::Spacing();
            heading(detail->name.c_str(), bold, 22.0f, kAmber);
            I::TextColored(kDim, "%s  ·  %s", detail->group == ItemGroup::GrowthMaterial ? "成长资料" : "记忆线索", detail->chapter == Chapter::Memories ? "第一章《回忆》" : "第二章《封存》");
            I::Spacing(); I::TextWrapped("%s", detail->text.c_str());
            if (!detail->audioCue.empty())
            {
                I::Spacing();
                if (accentButton("模拟回放这段声音", ImVec2(210, 34))) { latestCue = detail->audioCue; cueTime = I::GetTime(); }
                I::SameLine(); I::TextColored(kDim, "audioCue: %s", detail->audioCue.c_str());
            }
        }
        I::Spacing(); I::Separator(); I::Spacing();
        drawCuePlayer();
        I::EndChild(); I::PopStyleColor();
    }

    void drawAnomalyList(ImFont* title, ImFont* bold, float height)
    {
        I::PushStyleColor(ImGuiCol_ChildBg, kPanel);
        I::BeginChild("anomaly-list", ImVec2(I::GetContentRegionAvail().x * 0.36f, height), ImGuiChildFlags_Borders);
        heading("第二章 · 封存  —  地下室异常", title, 23.0f, kIvory());
        const auto p = exploration->progress();
        I::TextColored(kDim, "已解决 %zu / 11   ·   记忆线索 %zu / %zu", basement->resolvedCount(), p.clueCollected, p.clueTotal);
        I::Separator();
        for (const auto& def : basement->config().anomalies)
        {
            const AnomalyRuntimeState* st = basement->state(def.id);
            const bool sel = selectedAnomaly == def.id;
            ImVec4 color = st->status == AnomalyStatus::Resolved ? ImVec4(0.12f, 0.27f, 0.23f, 1)
                : st->status == AnomalyStatus::Active ? ImVec4(0.34f, 0.23f, 0.11f, 1)
                : ImVec4(0.12f, 0.13f, 0.17f, 1);
            if (sel) color = ImVec4(color.x + 0.08f, color.y + 0.06f, color.z + 0.04f, 1);
            I::PushStyleColor(ImGuiCol_Button, color);
            const char* badge = st->status == AnomalyStatus::Resolved ? "已解决" : st->status == AnomalyStatus::Active ? "异常中" : "未触发";
            char label[160]; std::snprintf(label, sizeof(label), "%s   [%s]", def.name.c_str(), badge);
            if (I::Button(label, ImVec2(I::GetContentRegionAvail().x, 36.0f))) selectAnomaly(def.id);
            I::PopStyleColor();
        }
        I::EndChild(); I::PopStyleColor();
    }

    void drawAnomalyDetail(ImFont* bold, float height)
    {
        I::PushStyleColor(ImGuiCol_ChildBg, kPanel);
        I::BeginChild("anomaly-detail", ImVec2(0, height), ImGuiChildFlags_Borders);
        const AnomalyDefinition* def = basement->definition(selectedAnomaly);
        const AnomalyRuntimeState* st = basement->state(selectedAnomaly);
        if (!def || !st)
        {
            I::TextColored(kDim, "在左侧选择一个异常，查看它的表现、提示和解法。");
            I::EndChild(); I::PopStyleColor(); return;
        }
        heading(def->name.c_str(), bold, 25.0f, st->status == AnomalyStatus::Resolved ? kTeal : kAmber);
        I::SameLine(); I::TextColored(kDim, "  %s · %s", to_string(def->category), to_string(st->status));
        I::TextWrapped("%s", def->description.c_str());
        I::Spacing();
        I::TextColored(kIvory(), "步骤进度");
        for (const auto& step : def->steps)
            I::TextColored(stepDone(*st, step.id) ? kTeal : kDim, "%s  %s", stepDone(*st, step.id) ? "[已完成]" : "[待办]  ", step.id.c_str());
        I::Spacing();
        I::TextColored(kAmber, "当前提示：");
        I::SameLine(); I::TextWrapped("%s", basement->currentHint(def->id).c_str());
        I::Spacing();
        if (st->status == AnomalyStatus::Resolved)
        {
            const ItemDefinition* reward = exploration->catalog().find(def->rewardItemId);
            I::TextColored(kTeal, "异常已解决，记忆声片「%s」已经进入背包。", reward ? reward->name.c_str() : def->rewardItemId.c_str());
        }
        else if (st->status == AnomalyStatus::Active)
        {
            I::Separator(); I::Spacing();
            const std::string& id = def->id;
            if (id == "breaker")
            {
                if (I::Button("在工具架找到备用保险丝", ImVec2(260, 38))) doAction({id, PuzzleActionType::CollectPart, "fuse_01", 0});
                I::SameLine();
                if (I::Button("把保险丝装回电闸箱并合闸", ImVec2(290, 38))) doAction({id, PuzzleActionType::InstallPart, "fuse_01", 0});
            }
            else if (id == "music_box")
            {
                if (I::Button("在旧书堆找到发条钥匙", ImVec2(250, 38))) doAction({id, PuzzleActionType::CollectPart, "music_box_crank", 0});
                I::SameLine();
                if (I::Button("给八音盒上满一圈发条", ImVec2(260, 38))) doAction({id, PuzzleActionType::WindCrank, "music_box_crank", 0});
            }
            else if (id == "phone_ringing" || id == "emergency_call")
            {
                I::TextUnformatted(id == "phone_ringing" ? "输入要回拨的分机号：" : "输入要拨出的急救号码：");
                I::InputText("##code", codeInput, sizeof(codeInput));
                I::SameLine();
                if (I::Button("拨出号码", ImVec2(130, 32))) doAction({id, PuzzleActionType::DialNumber, codeInput, 0});
            }
            else if (id == "photo_changed")
            {
                if (accentButton("举起相机，对准变化的合影拍照", ImVec2(370, 42), true)) doAction({id, PuzzleActionType::TakePhoto, "wall_photo_changed", 0});
            }
            else if (id == "clock_stopped")
            {
                I::TextUnformatted("拨动挂钟指针：");
                char clock[16]; std::snprintf(clock, sizeof(clock), "%02d:%02d", clockMinutes / 60, clockMinutes % 60);
                I::TextColored(kGold, "%s", clock); I::SameLine();
                I::SliderInt("##clock", &clockMinutes, 0, 1439, "分钟");
                if (I::Button("把指针拨到这个时刻", ImVec2(220, 38))) doAction({id, PuzzleActionType::SetClock, "hall_clock", double(clockMinutes)});
            }
            else if (id == "furniture_shift")
            {
                I::TextWrapped("对照旧照片，把三件家具放回正确位置（顺序不限）：");
                if (I::Button("扶正主位餐椅", ImVec2(180, 38))) doAction({id, PuzzleActionType::PlaceObject, "dining_chair_head", 0});
                I::SameLine(); if (I::Button("扶起西侧餐椅", ImVec2(180, 38))) doAction({id, PuzzleActionType::PlaceObject, "dining_chair_west", 0});
                I::SameLine(); if (I::Button("把餐桌推回压痕中央", ImVec2(230, 38))) doAction({id, PuzzleActionType::PlaceObject, "dining_table", 0});
            }
            else if (id == "radio_auto")
            {
                I::TextColored(kGold, "调频：%.1f MHz", radioFreq);
                I::SliderFloat("##radio", &radioFreq, 87.0f, 108.0f, "%.1f MHz");
                if (I::Button("锁定当前频率", ImVec2(180, 38))) doAction({id, PuzzleActionType::TuneFrequency, "basement_radio", double(radioFreq)});
            }
            else if (id == "vent_scream")
            {
                if (accentButton("靠近管口，用相机/封存动作记录惨叫", ImVec2(390, 42), true)) doAction({id, PuzzleActionType::CaptureSound, "vent_01", 0});
            }
            else if (id == "storage_locked")
            {
                I::TextWrapped("收集三块密码碎片（顺序不限），再输入完整密码：");
                if (I::Button("餐椅下的碎片 A", ImVec2(190, 36))) doAction({id, PuzzleActionType::CollectFragment, "code_fragment_a", 0});
                I::SameLine(); if (I::Button("电闸箱内侧碎片 B", ImVec2(210, 36))) doAction({id, PuzzleActionType::CollectFragment, "code_fragment_b", 0});
                I::SameLine(); if (I::Button("听筒下的碎片 C", ImVec2(180, 36))) doAction({id, PuzzleActionType::CollectFragment, "code_fragment_c", 0});
                I::InputText("##storage", codeInput, sizeof(codeInput));
                I::SameLine(); if (I::Button("在密码锁输入", ImVec2(170, 34))) doAction({id, PuzzleActionType::UnlockCode, codeInput, 0});
            }
            else if (id == "confession_tape")
            {
                if (I::Button("打开铁盒，取出没有标签的磁带", ImVec2(300, 38))) doAction({id, PuzzleActionType::CollectPart, "confession_tape", 0});
                I::SameLine(); if (accentButton("把磁带放进老式录音机", ImVec2(280, 38), true)) doAction({id, PuzzleActionType::InsertTape, "confession_tape", 0});
            }
        }
        I::Spacing(); I::Separator(); I::Spacing();
        I::TextColored(basementMessageGood ? kTeal : kRed, "%s", basementMessage.c_str());
        if (basement->taskComplete() && !basement->escaped())
        {
            I::Spacing(); I::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.27f, 0.21f, 0.09f, 1));
            I::BeginChild("complete", ImVec2(0, 0), ImGuiChildFlags_Borders);
            heading("★ 地下室任务完成 · 最深处的记忆已找回", bold, 23.0f, kGold);
            I::TextWrapped("十一项异常全部解决，出口已经解锁。");
            if (accentButton("  逃出地下室  ", ImVec2(230, 44), true))
            {
                const EscapeOutcome out = basement->attemptEscape(true);
                basementMessage = out.message; basementMessageGood = out.succeeded();
                drainEvents();
            }
            I::EndChild(); I::PopStyleColor();
        }
        else if (basement->escaped())
        {
            I::Spacing(); I::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.10f, 0.28f, 0.25f, 1));
            I::BeginChild("escaped", ImVec2(0, 0), ImGuiChildFlags_Borders);
            heading("逃出地下室：游戏测试完成。", bold, 25.0f, kGold);
            I::TextWrapped("但这并不是真正的重生……第三章《重生》将听到逃离后的哀嚎。");
            I::EndChild(); I::PopStyleColor();
        }
        I::EndChild(); I::PopStyleColor();
    }

    void drawBasement(ImFont* title, ImFont* bold, float height)
    {
        if (!basement->entered())
        {
            I::PushStyleColor(ImGuiCol_ChildBg, kPanel);
            I::BeginChild("locked", ImVec2(0, height), ImGuiChildFlags_Borders);
            heading("地下室尚未进入", title, 26.0f, kAmber);
            I::TextWrapped("需要先在一楼收集足够的成长资料。回到第一章完成收集后点击“第二章 · 封存”。");
            if (I::Button("返回第一章")) chapter = 0;
            I::EndChild(); I::PopStyleColor(); return;
        }
        drawAnomalyList(title, bold, height);
        I::SameLine();
        drawAnomalyDetail(bold, height);
    }

    void render(ImFont* title, ImFont* bold)
    {
        const ImVec2 size = I::GetIO().DisplaySize;
        I::SetNextWindowPos({0, 0});
        I::SetNextWindowSize(size);
        I::PushStyleVar(ImGuiStyleVar_WindowPadding, {22, 16});
        I::Begin("##root", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
        drawHeader(title, size.x);
        drawChapterTabs();
        const float logsH = 120.0f;
        const float contentH = std::max(360.0f, I::GetContentRegionAvail().y - logsH - 10.0f);
        if (chapter == 0) drawGrowthRoom(title, bold, contentH);
        else drawBasement(title, bold, contentH);
        I::Spacing();
        drawLogs(logsH);
        I::End();
        I::PopStyleVar();
    }
};

void applyStyle()
{
    ImGuiStyle& s = I::GetStyle();
    s.FrameRounding = 6.0f; s.WindowRounding = 12.0f; s.ChildRounding = 10.0f;
    s.WindowPadding = {20, 16}; s.FramePadding = {10, 7}; s.ItemSpacing = {9, 8};
    s.Colors[ImGuiCol_WindowBg] = kBg;
    s.Colors[ImGuiCol_ChildBg] = kPanel;
    s.Colors[ImGuiCol_Text] = kInk;
    s.Colors[ImGuiCol_TextDisabled] = kDim;
    s.Colors[ImGuiCol_Button] = kPanel2;
    s.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.23f, 0.27f, 0.36f, 1);
    s.Colors[ImGuiCol_ButtonActive] = ImVec4(0.30f, 0.34f, 0.44f, 1);
    s.Colors[ImGuiCol_FrameBg] = ImVec4(0.08f, 0.095f, 0.13f, 1);
    s.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.15f, 0.18f, 0.24f, 1);
    s.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.19f, 0.23f, 0.30f, 1);
    s.Colors[ImGuiCol_PlotHistogram] = kAmber;
    s.Colors[ImGuiCol_Separator] = ImVec4(0.25f, 0.29f, 0.37f, 1);
    s.Colors[ImGuiCol_Border] = ImVec4(0.22f, 0.26f, 0.34f, 1);
    s.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0.07f, 0.08f, 0.11f, 1);
    s.Colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.27f, 0.31f, 0.40f, 1);
}
} // namespace

int main()
{
    try
    {
        if (!glfwInit()) throw std::runtime_error("GLFW initialization failed");
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        int x, y, w, h;
        glfwGetMonitorWorkarea(glfwGetPrimaryMonitor(), &x, &y, &w, &h);
        const int width = std::min(1540, w - 60), height = std::min(950, h - 90);
        GLFWwindow* window = glfwCreateWindow(width, height, "老宅 · 回忆与封存 — 独立可视化演示", nullptr, nullptr);
        if (!window) throw std::runtime_error("需要 OpenGL 3.3 支持");
        glfwSetWindowPos(window, x + (w - width) / 2, y + (h - height) / 2);
        glfwMakeContextCurrent(window); glfwSwapInterval(1);
        if (!gladLoadGL(glfwGetProcAddress)) throw std::runtime_error("GLAD initialization failed");
        IMGUI_CHECKVERSION(); I::CreateContext();
        ImGuiIO& io = I::GetIO(); io.IniFilename = nullptr;
        ImFont* body = io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/msyh.ttc", 19.0f);
        ImFont* bold = io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/msyhbd.ttc", 24.0f);
        if (!body) throw std::runtime_error("找不到微软雅黑字体 C:/Windows/Fonts/msyh.ttc");
        if (!bold) bold = body;
        io.FontDefault = body;
        applyStyle();
        if (!ImGui_ImplGlfw_InitForOpenGL(window, true) || !ImGui_ImplOpenGL3_Init("#version 330"))
            throw std::runtime_error("ImGui backend initialization failed");

        DemoApp app;
        app.reset();
        while (!glfwWindowShouldClose(window))
        {
            glfwPollEvents();
            ImGui_ImplOpenGL3_NewFrame(); ImGui_ImplGlfw_NewFrame(); I::NewFrame();
            app.render(bold, bold);
            I::Render();
            int fw, fh; glfwGetFramebufferSize(window, &fw, &fh);
            glViewport(0, 0, fw, fh);
            glClearColor(kBg.x, kBg.y, kBg.z, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            ImGui_ImplOpenGL3_RenderDrawData(I::GetDrawData());
            glfwSwapBuffers(window);
        }
        ImGui_ImplOpenGL3_Shutdown(); ImGui_ImplGlfw_Shutdown(); I::DestroyContext();
        glfwDestroyWindow(window); glfwTerminate();
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << "ERROR: " << e.what() << std::endl;
        glfwTerminate();
        return 1;
    }
}
