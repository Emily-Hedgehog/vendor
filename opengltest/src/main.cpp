#define STB_IMAGE_IMPLEMENTATION
#include <gameEngine.h>
#include <filesystem>
#include "haunt/session.h"
#include "../../tests/haunt_playtest.h"
#include "game_audio.h"
#include "gameplay/engine_adapter.h"
#include "exploration/exploration_system.h"
#include "basement/anomaly_system.h"
#include <algorithm>
#include <exception>
#include <memory>
#include <string>
#include <unordered_map>

class ExampleGame : public gameConfig
{
public:
    bool smoke = false;
    bool replay = false;
    std::optional<haunt::Playtest> test;
    void loadConfig(gameEngine& engine) override
    {
        engine.setInitialNodeModelMatrix(
            "PROP_Corridor_Photo_3_147",
            glm::transpose(glm::mat4{
                -1.0f, 0.0f, 0.0f, 6.550f,
                0.0f, 1.0f, 0.0f, 2.227f,
                0.0f, 0.0f, -1.0f, -7.8f,
                0.0f, 0.0f, 0.0f, 1.0f
            })
        );
        engine.setInitialNodeModelMatrix(
            "BSMT_Prop_Main_SumpCover_286",
            glm::mat4{
                0.944693208f, 0.0f, -0.0660593808f, 0.0f,
                0.0f, 0.584999979f, 0.0f, 0.0f,
                0.130793378f, 0.0f, 1.87043262f, 0.0f,
                5.4891181f, -2.79999995f, -1.45561993f, 1.0f
            }
        );
        engine.setInitialNodeModelMatrix(
            "BSMT_Pipes_Main_246",
            glm::mat4{
                1.0f, 0.0f, 0.0f, 0.0f,
                0.0f, 1.0f, 0.0f, 0.0f,
                0.0f, 0.0f, 1.0f, 0.0f,
                7.69134998f, -1.70000005f, -4.3375001f, 1.0f
            }
        );
    }

    void onUpdate(gameEngine& engine) override
    {
        if (test) test->run();
        else
        {
            const auto focusedBefore = engine.getFocusedObject();
            bool wasDoorOpenBefore = false;
            if (focusedBefore)
            {
                auto found = engine.loader->doorMap.find(*focusedBefore);
                if (found != engine.loader->doorMap.end())
                    wasDoorOpenBefore = found->second;
            }
            session->update();
            if (audio)
                audio->update(engine.playercam->Position, engine.playercam->Yaw);
            frameGameplay(engine, focusedBefore, wasDoorOpenBefore);
            if (narrator)
                narrator->update(engine, session->chapterNumber(), session->blocksMonologue());
        }

        engine.text(
            "X: " + std::to_string(engine.getPos().x)
                + " Y: " + std::to_string(engine.getPos().y)
                + " Z: " + std::to_string(engine.getPos().z),
            60.0f,
            1150.0f,
            0.5f
        );

        auto target = engine.getFocusedObject();
        if (target)
            engine.text(*target, 60.0f, 60.0f, 0.5f);

        if (smoke) {
            if (++frames == 2) {
                // Verify that the shipped scene supports the corridor encounter.
                haunt::Controller probe(1);
                haunt::Frame input{{2,-7},1};
                probe.tick(*session,input,0);
                input.shot=true;
                probe.tick(*session,input,3);
                probe.tick(*session,input,0.8);
                if (probe.state!=haunt::State::Approach)
                    std::cerr<<"ERROR::Haunt corridor route unavailable\n";
                session->capture(probe);
                auto drawn=engine.ghost->getPos();
                if (haunt::distance(probe.ghost,{drawn.x,drawn.z})>0.001)
                    std::cerr<<"ERROR::Haunt photo position mismatch\n";
                const std::string lamp="CEIL_Fixture_Corridor_B_75";
                auto initial=session->light(lamp);
                if (!initial || !session->toggleLight(lamp) || session->light(lamp)==initial ||
                    !session->toggleLight(lamp) || session->light(lamp)!=initial)
                    std::cerr<<"ERROR::Haunt lamp toggle failed\n";
                if (!session->toggleDoor("ARCH_Door_Bedroom_35") ||
                    session->open("ARCH_Door_Bedroom_35") ||
                    !session->toggleDoor("ARCH_Door_Bedroom_35"))
                    std::cerr<<"ERROR::Haunt animated door guard failed\n";
            }
            if (frames>=3) glfwSetWindowShouldClose(engine.window,true);
        }

        switch(engine.getCamPos())
        {
            case(ROOMTAG::CORRIDOR):
            {
                engine.text("CORRIDOR", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::BATHROOM):
            {
                engine.text("BATHROOM", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::BEDROOM):
            {
                engine.text("BEDROOM", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::KITCHEN):
            {
                engine.text("KITCHEN", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::LIVINGROOM):
            {
                engine.text("LIVINGROOM", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::OUTDOOR):
            {
                engine.text("OUTDOOR", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::UNILITYROOM):
            {
                engine.text("UNILITYROOM", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::HALL):
            {
                engine.text("HALL", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::BSMT_MAINHALL):
            {
                engine.text("BSMT_MAINHALL", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::BSMT_CORRIDOR):
            {
                engine.text("BSMT_CORRIDOR", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::BSMT_STORAGE):
            {
                engine.text("BSMT_STORAGE", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::BSMT_WORKSHOP):
            {
                engine.text("BSMT_WORKSHOP", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::BSMT_ELEC):
            {
                engine.text("BSMT_ELEC", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::OUTOFMAP):
            {
                engine.text("OUTOFMAP", 300.0f, 300.0f, 1.2f);
                break;  
            }
        }
        drawExplorationHud(engine);
    }

    void onStart(gameEngine& engine)override
    {
        session.emplace(engine);
        if (replay) test.emplace(*session);
        engine.loadPhotoTexture("", "skybox/front.png");
        try
        {
            explorationConfig = std::make_unique<exploration::ExplorationConfig>(
                exploration::load_config_file("../exploration/config/collectibles.json"));
            exploration = std::make_unique<exploration::ExplorationService>(*explorationConfig);
            basementConfig = std::make_unique<basement::BasementConfig>(
                basement::load_basement_config_file("../basement/config/anomalies.json"));
            basement = std::make_unique<basement::BasementAnomalySystem>(*basementConfig, *exploration);
        }
        catch (const std::exception& e)
        {
            std::cerr << "Gameplay config error: " << e.what() << std::endl;
            notice = "Gameplay config error - see console.";
        }
        if (!smoke && !replay)
        {
            audio = std::make_unique<GameAudio>("resources/audio");
            narrator = std::make_unique<spirit::SpiritNarrator>(spirit::configuredModel());
        }
    }
    static const std::string* mappedItem(const std::string& node)
    {
        static const std::unordered_map<std::string, std::string> mapping = {
            {"PROP_Corridor_Photo_3_147", "photo_childhood"},
            {"PROP_Living_Books_Floor_157", "book_picture_book"},
            {"PROP_Corridor_Papers_148", "paper_drawing"},
        };
        const auto found = mapping.find(node);
        return found == mapping.end() ? nullptr : &found->second;
    }

    // New upstream Loader no longer exposes the old focus hit point. Project the
    // listener's horizontal view direction instead; audio only needs direction.
    static glm::vec3 focusPoint(gameEngine& engine, float distance)
    {
        const glm::vec3 p = engine.getCameraPosition();
        const glm::vec3 f = engine.getCameraForward();
        glm::vec3 horizontal(f.x, 0.0f, f.z);
        if (glm::length(horizontal) > 1.0e-4f)
            horizontal = glm::normalize(horizontal);
        else
            horizontal = {0.0f, 0.0f, -1.0f};
        return {p.x + horizontal.x * distance, 0.0f, p.z + horizontal.z * distance};
    }

    static bool isBasementDoor(const std::string& name)
    {
        return name.find("Basement") != std::string::npos ||
               name.rfind("BSMT_Door", 0) == 0;
    }

    static bool isBasementRoom(ROOMTAG room)
    {
        return room == ROOMTAG::BSMT_MAINHALL || room == ROOMTAG::BSMT_CORRIDOR ||
               room == ROOMTAG::BSMT_STORAGE || room == ROOMTAG::BSMT_WORKSHOP ||
               room == ROOMTAG::BSMT_ELEC;
    }

    static const char* actionLabel(exploration::ItemCategory category)
    {
        switch (category)
        {
        case exploration::ItemCategory::Photo: return "photo";
        case exploration::ItemCategory::Book: return "book";
        case exploration::ItemCategory::Paper: return "paper";
        default: return "memory_clue";
        }
    }

    void drainEvents()
    {
        if (exploration)
        {
            for (const auto& event : exploration->drainEvents())
            {
                if (event.type == exploration::ExplorationEventType::ItemCollected)
                {
                    const auto* item = exploration->catalog().find(event.itemId);
                    notice = "Collected " + event.itemId;
                    if (item && !item->audioCue.empty())
                        notice += "  | clue audioCue: " + item->audioCue;
                }
                else if (event.type == exploration::ExplorationEventType::ItemViewed)
                    notice = "Viewing " + event.itemId;
                else if (event.type == exploration::ExplorationEventType::BasementUnlocked)
                    notice = "Growth target reached! The basement is now unlocked.";
            }
        }
        if (basement)
        {
            for (const auto& event : basement->drainEvents())
            {
                if (event.type == basement::BasementEventType::AnomalyActivated)
                    notice = "Anomaly awakened: " + event.anomalyId;
                else if (event.type == basement::BasementEventType::AnomalyResolved)
                    notice = "Anomaly resolved: " + event.anomalyId + " -> clue stored";
                else if (event.type == basement::BasementEventType::TaskCompleted)
                    notice = "Basement task complete! Press T again to escape.";
                else if (event.type == basement::BasementEventType::Escaped)
                    notice = "Escaped the basement: game test complete. Chapter 3 awaits.";
            }
        }
    }

    void collectFocused(gameEngine& engine, const std::string& nodeName, const std::string& itemId)
    {
        if (!exploration)
            return;
        exploration::PlayerView view;
        view.position = {engine.playercam->Position.x, 0.0f, engine.playercam->Position.z};
        view.forward = {engine.playercam->Front.x, 0.0f, engine.playercam->Front.z};
        exploration::InteractionCandidate candidate;
        candidate.interactableId = nodeName;
        candidate.itemId = itemId;
        const glm::vec3 point = focusPoint(engine, 1.2f);
        candidate.position = {point.x, point.y, point.z};
        const auto selected = exploration->selectInteractable(view, {candidate});
        if (!selected)
        {
            notice = "Not in reach or already collected: " + itemId;
            return;
        }
        const auto result = exploration->pickUp(*selected);
        if (result.succeeded() && mappedItem(nodeName))
            engine.loader->setShowState(nodeName, true);
        drainEvents();
    }

    void completeGrowthForDemo(gameEngine& engine)
    {
        if (!exploration)
            return;
        for (const auto& item : explorationConfig->items)
        {
            if (exploration->progress().basementUnlocked)
                break;
            if (exploration::group_of(item.category) != exploration::ItemGroup::GrowthMaterial)
                continue;
            if (exploration->inventory().contains(item.id))
                continue;
            exploration::InteractionCandidate candidate;
            candidate.interactableId = "field_note:" + item.id;
            candidate.itemId = item.id;
            exploration->pickUp(candidate);
            drainEvents();
        }
        // Hide physical mapped props that were collected through the fallback key.
        static const char* mappedNodes[] = {
            "PROP_Corridor_Photo_3_147", "PROP_Living_Books_Floor_157", "PROP_Corridor_Papers_148"
        };
        for (const char* node : mappedNodes)
        {
            if (const std::string* id = mappedItem(node))
                if (exploration->inventory().contains(*id))
                    engine.loader->setShowState(node, true);
        }
        notice = "Filed remaining growth materials (prototype helper).";
        drainEvents();
    }

    void viewNextItem()
    {
        if (!exploration || exploration->inventory().entries().empty())
        {
            notice = "Backpack is empty.";
            return;
        }
        const auto& entries = exploration->inventory().entries();
        viewIndex = (viewIndex + 1) % int(entries.size());
        const auto result = exploration->openItem(entries[viewIndex].itemId);
        if (result.succeeded() && result.view)
            notice = "Viewed: " + result.view->name + " [" + actionLabel(result.view->category) + "]";
        drainEvents();
    }

    const basement::PuzzleStepDefinition* nextReadyStep(const basement::AnomalyDefinition& def,
                                                         const basement::AnomalyRuntimeState& state) const
    {
        for (const auto& step : def.steps)
        {
            if (std::find(state.completedSteps.begin(), state.completedSteps.end(), step.id) !=
                state.completedSteps.end())
                continue;
            bool ready = true;
            for (const auto& prerequisite : step.prerequisites)
                if (std::find(state.completedSteps.begin(), state.completedSteps.end(), prerequisite) ==
                    state.completedSteps.end())
                    ready = false;
            if (ready)
                return &step;
        }
        return nullptr;
    }

    void updateBasement(gameEngine& engine)
    {
        if (!basement || !exploration)
            return;
        const auto progress = exploration->progress();
        if (!basement->entered() && progress.basementUnlocked && isBasementRoom(engine.getCamPos()))
        {
            basement->enterBasement();
            drainEvents();
        }
        if (!basement->entered())
            return;

        if (engine.getKeyPressedThisMoment(GLFW_KEY_T))
        {
            if (basement->taskComplete())
            {
                if (!basement->escaped())
                {
                    const auto escape = basement->attemptEscape(isBasementRoom(engine.getCamPos()));
                    notice = escape.succeeded() ? "Escaped the basement: game test complete. Chapter 3 awaits."
                                                : "Reach the basement interior to escape.";
                    drainEvents();
                }
            }
            else
            {
                for (const auto& def : basement->config().anomalies)
                {
                    const auto* state = basement->state(def.id);
                    if (!state || state->status != basement::AnomalyStatus::Active)
                        continue;
                    const auto* step = nextReadyStep(def, *state);
                    if (!step)
                        continue;
                    const basement::ActionResult result = basement->perform(
                        {def.id, step->action, step->key, step->value});
                    if (result.status == basement::ActionStatus::StepCompleted)
                        notice = "Action done: " + def.id + " / " + result.stepId;
                    else if (result.resolved())
                        notice = "Anomaly resolved: " + def.id;
                    else
                        notice = "Action rejected: see console.";
                    drainEvents();
                    break;
                }
            }
        }

        // Right-side ASCII mission panel.
        engine.text("BASEMENT ANOMALIES  " + std::to_string(basement->resolvedCount()) + "/11 resolved",
                    1180.0f, 1085.0f, 0.42f, glm::vec3(0.98f, 0.80f, 0.45f));
        float y = 1058.0f;
        for (const auto& def : basement->config().anomalies)
        {
            const auto* state = basement->state(def.id);
            if (!state || state->status == basement::AnomalyStatus::Locked)
                continue;
            engine.text(def.id + " [" +
                        (state->status == basement::AnomalyStatus::Resolved ? "OK]" : "ACTIVE]"),
                        1180.0f, y, 0.38f,
                        state->status == basement::AnomalyStatus::Resolved
                            ? glm::vec3(0.55f, 0.90f, 0.82f) : glm::vec3(0.96f, 0.72f, 0.38f));
            y -= 24.0f;
        }
        for (const auto& def : basement->config().anomalies)
        {
            const auto* state = basement->state(def.id);
            if (!state || state->status != basement::AnomalyStatus::Active)
                continue;
            const auto* step = nextReadyStep(def, *state);
            if (step)
                engine.text("[T] " + def.id + ": " + basement::to_string(step->action) + " " + step->key,
                            1180.0f, y, 0.38f, glm::vec3(0.72f, 0.78f, 0.88f));
            y -= 24.0f;
            if (y < 760.0f)
                break;
        }
        if (basement->taskComplete() && !basement->escaped())
            engine.text("[T] Escape basement", 1180.0f, y, 0.42f, glm::vec3(0.98f, 0.85f, 0.50f));
    }

    void frameGameplay(gameEngine& engine, const std::optional<std::string>& focusedBefore,
                       bool wasDoorOpenBefore)
    {
        auto pressed = [&](int key) { return engine.getKeyPressedThisMoment(key); };
        if (!audio && !exploration)
            return;
        if (pressed(GLFW_KEY_E) && audio)
            audio->play(GameAudioCue::LightSwitch, engine.getCameraPosition());
        if (pressed(GLFW_KEY_F))
        {
            if (focusedBefore && isBasementDoor(*focusedBefore) && exploration &&
                !exploration->progress().basementUnlocked)
            {
                // New haunt session already toggled it; re-seal until materials are complete.
                engine.setDoorOpen(*focusedBefore, wasDoorOpenBefore);
                notice = "The basement door is sealed. Collect more growth materials.";
            }
            else if (focusedBefore && audio)
            {
                audio->play(wasDoorOpenBefore ? GameAudioCue::DoorClose : GameAudioCue::DoorOpen,
                            focusPoint(engine, 1.6f));
            }
        }
        if (pressed(GLFW_KEY_G) && audio)
        {
            const glm::vec3 eye = engine.getCameraPosition();
            glm::vec3 behind(-engine.getCameraForward().x, 0.0f, -engine.getCameraForward().z);
            if (glm::length(behind) > 1.0e-4f)
            {
                behind = glm::normalize(behind) * 6.0f;
                audio->play(GameAudioCue::WolfHowl, eye + behind);
            }
        }
        const bool wallSwitch = focusedBefore && *focusedBefore == "ARCH_SwitchesSockets_65";
        if ((pressed(GLFW_KEY_Z) || (pressed(GLFW_KEY_Q) && wallSwitch)) && audio)
            audio->play(GameAudioCue::LightSwitch, focusPoint(engine, 1.6f));
        if (pressed(GLFW_KEY_Q) && focusedBefore)
        {
            if (const std::string* itemId = mappedItem(*focusedBefore))
                collectFocused(engine, *focusedBefore, *itemId);
        }
        if (pressed(GLFW_KEY_B))
            viewNextItem();
        if (pressed(GLFW_KEY_J))
            completeGrowthForDemo(engine);
        updateBasement(engine);
    }

    void drawExplorationHud(gameEngine& engine)
    {
        if (!exploration)
            return;
        const auto p = exploration->progress();
        engine.text("EXPLORATION  Growth " + std::to_string(p.growthCollected) + "/" +
                    std::to_string(p.growthTotal) + "  Clues " +
                    std::to_string(p.clueCollected) + "/" + std::to_string(p.clueTotal),
                    60.0f, 1000.0f, 0.42f, glm::vec3(0.98f, 0.80f, 0.45f));
        auto focused = engine.getFocusedObject();
        if (focused)
        {
            if (const std::string* itemId = mappedItem(*focused))
            {
                const bool owned = exploration->inventory().contains(*itemId);
                engine.text(owned ? ("Collected: " + *itemId) : ("[Q] Collect: " + *itemId),
                            60.0f, 973.0f, 0.42f, glm::vec3(0.55f, 0.90f, 0.92f));
            }
        }
        engine.text("[Q] Collect  [B] View next item  [J] File remaining growth  [T] Basement action",
                    60.0f, 946.0f, 0.36f, glm::vec3(0.72f, 0.78f, 0.88f));
        if (!notice.empty())
            engine.text(notice, 60.0f, 919.0f, 0.42f, glm::vec3(0.95f, 0.95f, 0.95f));
    }

private:
    std::unique_ptr<GameAudio> audio;
    std::unique_ptr<spirit::SpiritNarrator> narrator;
    std::unique_ptr<exploration::ExplorationConfig> explorationConfig;
    std::unique_ptr<exploration::ExplorationService> exploration;
    std::unique_ptr<basement::BasementConfig> basementConfig;
    std::unique_ptr<basement::BasementAnomalySystem> basement;
    std::string notice = "Explore the old house and look for growth materials.";
    int viewIndex = -1;
    int frames=0;
    std::optional<haunt::Session> session;
};

int main(int argc, char** argv)
{
    // The launcher and CTest both start outside the asset directory.
    std::filesystem::current_path(std::filesystem::absolute(argv[0]).parent_path());
    const bool smoke=argc>1 && std::string(argv[1])=="--smoke-test";
    const bool replay=argc>1 && std::string(argv[1])=="--haunt-playtest";
    if ((smoke || replay) && glfwInit()) glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
    gameEngine engine;
    ExampleGame game;
    game.smoke=smoke;
    game.replay=replay;
    engine.active(game);
    return game.test && game.test->failed ? 1 : 0;
}
