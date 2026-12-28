#define STB_IMAGE_IMPLEMENTATION
#include <gameEngine.h>
#include "game_audio.h"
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
        if (audio)
            audio->update(engine.playercam->Position, engine.playercam->Yaw);

        if (engine.getKeyPressedThisMoment(GLFW_KEY_E))
        {
            engine.toggleFlashlight();
            if (audio)
                audio->play(GameAudioCue::LightSwitch, engine.getCameraPosition());
        }

        if (engine.getKeyPressedThisMoment(GLFW_KEY_F))
        {
            auto target = engine.getFocusedObject();
            if (target)
            {
                const bool basementDoor = isBasementDoor(*target);
                if (basementDoor && exploration && !exploration->progress().basementUnlocked)
                {
                    notice = "The basement door is sealed. Collect more growth materials.";
                }
                else
                {
                    bool wasOpen = false;
                    auto found = engine.loader->doorMap.find(*target);
                    if (found != engine.loader->doorMap.end())
                        wasOpen = found->second;
                    if (engine.toggleDoor(*target) && audio)
                    {
                        audio->play(wasOpen ? GameAudioCue::DoorClose : GameAudioCue::DoorOpen,
                                    focusPoint(engine, 1.6f));
                    }
                }
            }
        }

        if (engine.getKeyPressedThisMoment(GLFW_KEY_G))
        {
               engine.change_red();
               engine.setMoveMode(10.0f);
               if (audio)
               {
                   const glm::vec3 eye = engine.getCameraPosition();
                   glm::vec3 behind(-engine.getCameraForward().x, 0.0f,
                                    -engine.getCameraForward().z);
                   if (glm::length(behind) > 1.0e-4f)
                   {
                       behind = glm::normalize(behind) * 6.0f;
                       audio->play(GameAudioCue::WolfHowl, eye + behind);
                   }
               }
        }

        if (engine.getKeyPressedThisMoment(GLFW_KEY_Q))
        {
            auto target = engine.getFocusedObject();
            if (target)
            {
                if (*target == "ARCH_SwitchesSockets_65")
                {
                    engine.change_light();
                    if (audio)
                        audio->play(GameAudioCue::LightSwitch, focusPoint(engine, 1.6f));
                }
                else if (const std::string* itemId = mappedItem(*target))
                    collectFocused(engine, *target, *itemId);
                else
                    engine.get_obj(10.0f);
            }
        }

        if (engine.getKeyPressed(GLFW_KEY_Q))
        {
            auto target = engine.getFocusedObject();
            if (target && *target == "PROP_Corridor_Photo_3_147")
                engine.changeStateofSubWindow("", true);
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

        if (engine.getKeyPressedThisMoment(GLFW_KEY_K))
        {
            engine.takePhotoNow();
        }

        if (engine.getKeyPressed(GLFW_KEY_TAB))
        {
            engine.changeStateofSubWindow("Ghost", true);
        }

        if (engine.getKeyPressedThisMoment(GLFW_KEY_Z))
        {
            engine.change_light();
            if (audio)
                audio->play(GameAudioCue::LightSwitch, engine.getCameraPosition());
        }

        if (engine.getKeyPressedThisMoment(GLFW_KEY_B))
            viewNextItem();

        if (engine.getKeyPressedThisMoment(GLFW_KEY_H))
            completeGrowthForDemo(engine);

        updateBasement(engine);

        // ASCII HUD (the engine's bitmap font only contains ASCII glyphs).
        if (exploration)
        {
            const auto p = exploration->progress();
            engine.text("EXPLORATION  Growth " + std::to_string(p.growthCollected) + "/" +
                        std::to_string(p.growthTotal) + "  Clues " +
                        std::to_string(p.clueCollected) + "/" + std::to_string(p.clueTotal),
                        60.0f, 1085.0f, 0.42f, glm::vec3(0.98f, 0.80f, 0.45f));
            auto focused = engine.getFocusedObject();
            if (focused)
            {
                if (const std::string* itemId = mappedItem(*focused))
                {
                    const bool owned = exploration->inventory().contains(*itemId);
                    engine.text(owned ? ("Collected: " + *itemId)
                                      : ("[Q] Collect: " + *itemId),
                                60.0f, 1058.0f, 0.42f, glm::vec3(0.55f, 0.90f, 0.82f));
                }
            }
            engine.text("[Q] Collect  [B] View next item  [H] File remaining growth  [T] Basement action",
                        60.0f, 1031.0f, 0.36f, glm::vec3(0.72f, 0.78f, 0.88f));
            if (!notice.empty())
                engine.text(notice, 60.0f, 1004.0f, 0.42f, glm::vec3(0.95f, 0.95f, 0.95f));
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
    }

    void onStart(gameEngine& engine)override
    {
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
        audio = std::make_unique<GameAudio>("resources/audio");
    }

private:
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

    private:
    std::unique_ptr<GameAudio> audio;
    std::unique_ptr<exploration::ExplorationConfig> explorationConfig;
    std::unique_ptr<exploration::ExplorationService> exploration;
    std::unique_ptr<basement::BasementConfig> basementConfig;
    std::unique_ptr<basement::BasementAnomalySystem> basement;
    std::string notice = "Explore the old house and look for growth materials.";
    int viewIndex = -1;
};

int main()
{
    gameEngine engine;
    ExampleGame game;
    engine.active(game);
    return 0;
}
