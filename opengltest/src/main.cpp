#define STB_IMAGE_IMPLEMENTATION
#include <gameEngine.h>
#include <filesystem>
#include "haunt/session.h"
#include "../../tests/haunt_playtest.h"
#include "game_audio.h"
#include "gameplay/engine_adapter.h"
#include "direction_hud.h"
#include "mission_scene.h"
#include "exploration/exploration_system.h"
#include "basement/anomaly_system.h"
#include <algorithm>
#include <exception>
#include <memory>
#include <string>
#include <unordered_map>

namespace haunt {
struct GuidanceReader {
    static void useGameHud(Session& session) { session.legacyHud = false; }

    static direction::Encounter read(const Session& session)
    {
        return EncounterDisplay::classify(session.ai,session.paused);
    }

    static Overlay compose(const Session& session, EncounterDisplay& display)
    {
        const auto pos = session.engine.getPos();
        const bool choice = session.powerFound && session.oldPhoto && session.stage == 3 &&
                            room({pos.x,pos.z},3) == Power;
        return display.update(session.ai,session.paused,session.showStatus,choice,session.sacrifice);
    }
};
}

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
        const auto focusedBefore = engine.getFocusedObject();
        const auto& doors = engine.loader->doorMap;
        const bool wasDoorOpen = focusedBefore && doors.count(*focusedBefore) && doors.at(*focusedBefore);
        const bool suspended = haunt::GuidanceReader::read(*session) == direction::Encounter::Suspended;
        if (test) test->run();
        else session->update();
        if (audio) audio->update(engine.playercam->Position, engine.playercam->Yaw);

        overlay = haunt::GuidanceReader::compose(*session, encounterDisplay);
        restoring = suspended && !overlay.suspended();
        if (!suspended && overlay.death) {
            // Preserve inventory and completed lessons, discard transient UI
            // from the old position before returning to the checkpoint.
            mission = {};
            guidance.notify({});
            notice.clear();
        }
        if (!test && !overlay.suspended() && !restoring) {
            frameGameplay(engine, focusedBefore, wasDoorOpen);
            if (engine.getKeyPressedThisMoment(GLFW_KEY_F2)) debugHud = !debugHud;
        }
        // The engine copies this framebuffer into the photo after onUpdate.
        if (!engine.cameraTaken) {
            if (debugHud && !overlay.exclusive()) {
                drawDebug(engine);
                drawExplorationHud(engine);
                drawBasementDebug(engine);
            }
            if (narrator)
                narrator->update(engine, session->chapterNumber(), session->blocksMonologue());
            drawGuidance(engine, overlay.encounter);
        }

        if (smoke) {
            if (frames == 0) {
                // Aim the hidden test camera at the entrance for the next ray query.
                engine.playercam->Yaw = 0;
                engine.playercam->Pitch = -10;
                engine.playercam->ProcessMouseMovement(0, 0);
            }
            if (++frames == 2) {
                if (exploration) locations.verify(engine, *exploration);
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
            if (frames>=3) {
                verifyMission(engine);
                glfwSetWindowShouldClose(engine.window,true);
            }
        }

    }

    void drawDebug(gameEngine& engine)
    {
        const auto pos = engine.getPos();
        engine.text("X: " + std::to_string(pos.x) + " Y: " + std::to_string(pos.y) +
                    " Z: " + std::to_string(pos.z), 60, 1150, 0.5f);
        if (auto target = engine.getFocusedObject())
            engine.text(*target, 60, 60, 0.5f);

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
        session.emplace(engine);
        locations.load(engine);
        initialForward = engine.getCameraForward();
        try {
            hud = std::make_unique<DirectionHud>();
            haunt::GuidanceReader::useGameHud(*session);
        } catch (const std::exception& e) {
            std::cerr << "ERROR::" << e.what() << std::endl;
            debugHud = true;
        }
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
        for (const auto& prop : mission_scene::props)
            if (prop.node == node) return &prop.id;
        return nullptr;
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
                    if (item) guidance.notify("已拾取「" + item->name + "」");
                }
                else if (event.type == exploration::ExplorationEventType::ItemViewed)
                    notice = "Viewing " + event.itemId;
                else if (event.type == exploration::ExplorationEventType::BasementUnlocked) {
                    notice = "Growth target reached! The basement is now unlocked.";
                    guidance.notify("地下室已解锁");
                }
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
                else if (event.type == basement::BasementEventType::TaskCompleted) {
                    notice = "Basement task complete! Press T again to escape.";
                    guidance.notify("异常已全部处理，按 T 逃离地下室");
                } else if (event.type == basement::BasementEventType::Escaped) {
                    notice = "Escaped the basement: game test complete. Chapter 3 awaits.";
                    guidance.notify("已逃离地下室");
                }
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
        for (const auto& prop : mission_scene::props)
            if (exploration->inventory().contains(prop.id))
                engine.loader->setShowState(prop.node, true);
        notice = "Filed remaining growth materials (prototype helper).";
        drainEvents();
    }

    void viewNextItem()
    {
        if (!exploration || exploration->inventory().entries().empty())
        {
            guidance.notify("背包里还没有物品");
            return;
        }
        const auto& entries = exploration->inventory().entries();
        viewIndex = (viewIndex + 1) % int(entries.size());
        const auto result = exploration->openItem(entries[viewIndex].itemId);
        if (result.succeeded() && result.view)
            guidance.notify("正在查看「" + result.view->name + "」  ·  按 B 切换物品");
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

    struct ActiveStep {
        const basement::AnomalyDefinition* def = nullptr;
        const basement::PuzzleStepDefinition* step = nullptr;
    };

    ActiveStep activeStep() const
    {
        for (const auto& def : basement->config().anomalies) {
            auto* state = basement->state(def.id);
            if (state && state->status == basement::AnomalyStatus::Active)
                if (auto* step = nextReadyStep(def, *state)) return {&def, step};
        }
        return {};
    }

    // Last hidden frame only. Exercise the real catalogs without using the
    // prototype J shortcut or persisting anything to a player's session.
    void verifyMission(gameEngine& engine)
    {
        if (!exploration || !basement) {
            std::cerr << "ERROR::Mission configuration unavailable\n";
            return;
        }
        glm::vec3 eye{1,1.3f,-7};
        for (size_t i = 0; i < std::size(mission_scene::props); ++i) {
            const auto progress = exploration->progress();
            if (progress.basementUnlocked) break;
            direction::MissionState state;
            const auto* prop = locations.select(state, *exploration, progress, eye);
            if (!prop) break;
            collectFocused(engine, prop->node, prop->id);
            const auto& p = state.item->point;
            eye = {p.x,1.3f,p.z};
        }
        if (!exploration->progress().basementUnlocked) {
            std::cerr << "ERROR::Guided collection failed to unlock basement\n";
            return;
        }
        basement->enterBasement();
        while (!basement->taskComplete()) {
            const auto [def, step] = activeStep();
            if (!step || !basement->perform({def->id, step->action, step->key, step->value}).progressed()) {
                std::cerr << "ERROR::Basement objective stalled\n";
                return;
            }
        }
        if (!basement->attemptEscape(true).succeeded())
            std::cerr << "ERROR::Basement escape unavailable\n";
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
                const auto [def, step] = activeStep();
                if (step) {
                    const auto result = basement->perform({def->id, step->action, step->key, step->value});
                    notice = "Basement: " + def->id + " / " + result.stepId;
                    guidance.notify(result.message);
                    drainEvents();
                }
            }
        }

    }

    void drawBasementDebug(gameEngine& engine)
    {
        if (!basement || !basement->entered() || basement->escaped()) return;
        engine.text("BASEMENT ANOMALIES  " + std::to_string(basement->resolvedCount()) + "/" +
                    std::to_string(basement->config().anomalies.size()) + " resolved",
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

    void drawGuidance(gameEngine& engine, direction::Encounter encounter)
    {
        if (!hud) return;
        const float dt = restoring ? 0.f : engine.getDeltaTime();
        direction::Context c;
        c.encounter = encounter;
        c.toggleTutorial = !restoring && engine.getKeyPressedThisMoment(GLFW_KEY_F1);
        if (overlay.exclusive()) {
            hud->drawFrame(guidance.update(c,dt),{},overlay,dt,SCR_WIDTH,SCR_HEIGHT);
            return;
        }
        // Roughly three degrees keeps tiny mouse movements from skipping the lesson.
        c.looked = glm::dot(initialForward, engine.getCameraForward()) < 0.9986f;
        const auto pos = engine.getPos();
        c.inside = pos.x > 0 && pos.y > 0; // Same entrance plane as haunt::Session.
        c.flashlight = engine.flashlightEnabled();
        const auto& doors = engine.loader->doorMap;
        const auto entrance = doors.find("ARCH_Door_Entrance_32");
        c.entranceOpen = entrance != doors.end() && entrance->second;
        if (exploration) {
            const auto& entries = exploration->inventory().entries();
            c.collected = !entries.empty();
            c.viewed = std::any_of(entries.begin(), entries.end(),
                                  [](const auto& entry) { return entry.viewed; });
        }
        if (auto target = engine.getFocusedObject()) {
            if (auto door = doors.find(*target); door != doors.end()) {
                c.focus = direction::Focus::Door;
                c.doorOpen = door->second;
                if (exploration && isBasementDoor(*target)) {
                    const auto p = exploration->progress();
                    if (!p.basementUnlocked) {
                        c.focus = direction::Focus::Locked;
                        c.remaining = p.growthStillNeeded;
                    }
                }
            } else if (const auto* id = mappedItem(*target); id && exploration) {
                exploration::InteractionCandidate candidate;
                candidate.interactableId = *target;
                candidate.itemId = *id;
                const auto hint = exploration->queryHint(candidate);
                c.focus = direction::Focus::Item;
                c.canPickup = hint.interactable;
                c.itemHint = hint.text;
            } else if (*target == "ARCH_SwitchesSockets_65") {
                c.focus = direction::Focus::Switch;
            }
        } else {
            // Session resolves static switches only when Q is pressed.
            auto& physics = engine.loader->phymachine;
            JPH::RayCastResult hit;
            auto forward = engine.getCameraForward();
            if (physics.ray_cast(pos, forward, 10.f, hit)) {
                const auto it = physics.StaticMap.find(hit.mBodyID);
                if (it != physics.StaticMap.end() && it->second == "ARCH_SwitchesSockets_65")
                    c.focus = direction::Focus::Switch;
            }
        }
        direction::MissionState state;
        insideHouse |= c.inside;
        state.inside = insideHouse;
        state.open = c.entranceOpen;
        if (exploration) {
            const auto p = exploration->progress();
            state.collected = int(p.growthCollected);
            state.minimum = int(p.minimumGrowthForBasement);
            state.clues = int(p.clueCollected);
            state.unlocked = p.basementUnlocked;
            if (!state.unlocked) locations.select(state, *exploration, p, pos);
        }
        if (basement && basement->entered()) {
            state.entered = true;
            state.inBasement = isBasementRoom(engine.getCamPos());
            state.complete = basement->taskComplete();
            state.escaped = basement->escaped();
            for (const auto& id : basement->config().taskRequiredAnomalies) {
                ++state.required;
                const auto* anomaly = basement->state(id);
                if (anomaly && anomaly->status == basement::AnomalyStatus::Resolved) ++state.resolved;
            }
            if (state.complete) {
                if (!state.escaped && state.inBasement) c.action = "[T] 逃离地下室";
            } else {
                const auto [def, step] = activeStep();
                if (step) {
                    state.step = def->id + "/" + step->id;
                    state.detail = step->hint;
                    state.anomaly = def->name;
                    c.action = "[T] 处理异常 · " + def->name;
                }
            }
        }
        auto hints = guidance.update(c, dt);
        if (overlay.encounter == direction::Encounter::None &&
            (!overlay.status.empty() || !overlay.subtitle.empty())) hints.tutorial.clear();
        if (debugHud) hints.interaction.clear();
        if (smoke && frames == 1 && hints.interaction != "[F] 开门")
            std::cerr << "ERROR::Missing entrance interaction hint\n";
        direction::MissionPanel panel;
        if (exploration && basement && !debugHud) {
            const auto front = engine.getCameraForward();
            const bool request = (!restoring && engine.getKeyPressedThisMoment(GLFW_KEY_V)) || (smoke && frames == 1);
            panel = mission.update(state, {pos.x,pos.y,pos.z}, {front.x,front.y,front.z}, request, dt);
            if (smoke && frames == 1 && panel.destination.empty())
                std::cerr << "ERROR::Missing entrance direction\n";
            if (c.collected && !state.escaped) hints.progress = "[B]  查看背包";
        }
        hud->drawFrame(hints,panel,overlay,dt,SCR_WIDTH,SCR_HEIGHT);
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
    haunt::EncounterDisplay encounterDisplay;
    haunt::Overlay overlay;
    bool restoring = false;
    mission_scene::Locations locations;
    direction::MissionGuide mission;
    bool insideHouse = false;
    direction::DirectionSystem guidance;
    std::unique_ptr<DirectionHud> hud;
    glm::vec3 initialForward{};
    bool debugHud = false;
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
