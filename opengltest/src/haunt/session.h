#pragma once
#include "controller.h"
#include "portrait.h"
#include <iomanip>
#include <sstream>

namespace haunt {
// Gameplay adapter. Uses the loaded scene's public queries and commands;
// the controller itself has no OpenGL, Jolt or input dependencies.
class Session {
    friend class Playtest;
    friend struct GuidanceReader;
    gameEngine& engine;
    Portrait portrait;
    std::map<std::string,double> openingUntil;
    std::map<std::string,bool> savedDoors, savedLights;
    JPH::RVec3 checkpoint=JPH::RVec3::sZero(), frozen=JPH::RVec3::sZero();
    bool paused=false, oldPhoto=false, basement=false, showStatus=true;
    bool powerFound=false, sacrifice=false;
    bool legacyHud=true;
    unsigned photoCount=0;
    bool reviewing=false;
    int stage=0;
    Controller ai{std::random_device{}()};

    auto& character() { return *engine.loader->phymachine.player->playerCharacter; }
    void relocate(JPH::RVec3Arg position) {
        character().SetPosition(position);
        character().SetLinearVelocity(JPH::Vec3::sZero());
    }
    void save() {
        checkpoint=character().GetPosition();
        for (auto& [id,on]:engine.loader->doorMap) savedDoors[id]=on;
        for (auto& [id,item]:engine.loader->lightCollection.controller) savedLights[id]=item.second;
    }
    void reload() {
        relocate(checkpoint);
        for (auto& [id,on]:savedDoors) {
            if (engine.loader->doorMap.at(id)!=on) {
                engine.setDoorOpen(id,on);
                openingUntil[id]=ai.now+2.1;
            }
        }
        for (auto& [id,on]:savedLights) if (light(id)!=on) toggleLight(id);
    }
public:
    void capture(const Controller& encounter) {
        // Ghost::updatePos uses a horizontal camera ray and a fixed basement Y.
        // Supply a temporary ray towards the logical position. The view uniform
        // is reset by the engine before each frame; the real camera never moves.
        auto camera=*engine.playercam;
        bool hidden=encounter.state==State::Hidden || !std::isfinite(encounter.gap)
                    || !standable(encounter.ghost);
        glm::vec3 delta(float(encounter.ghost.x)-camera.Position.x,0,float(encounter.ghost.z)-camera.Position.z);
        float offset=(basement ? -2.8f : 0.f)+0.95f+2.25f;
        camera.Position.y=-2.25f; // Keep the sprite upright even at close range.
        camera.Front=delta;
        engine.ghost->updatePos(camera,hidden ? 200.f : glm::length(delta));
        if (!hidden) portrait.draw(engine,offset);
        // Keep the default solid quad outside the camera for this capture.
        // The engine refreshes its view uniform on the next frame.
        engine.ghostShader->use();
        engine.ghostShader->setMat4("view",glm::translate(glm::mat4(1.f),glm::vec3(0,0,200)));
        engine.takePhotoNow();
        ++photoCount;
    }
private:
    void hud() {
        if (!legacyHud) return;
        std::string notice;
        if (ai.state==State::Dead) {
            if (ai.outcome==Outcome::Ending) notice="The lights fade. You stayed behind.  [END]";
            else if (ai.outcome==Outcome::Memory) notice="A memory: the face in the old photo was yours.  [R] Retry";
            else notice="You died.  [R] Retry";
        } else if (paused) notice="Paused  [P] Resume";
        else if (ai.state==State::Chase || ai.state==State::Contact) notice="RUN! Break contact!";
        else if (powerFound && oldPhoto && stage==3 && room({engine.getPos().x,engine.getPos().z},3)==Power)
            notice=sacrifice ? "[Y] Cancel sacrifice" : "[Y] Choose sacrifice on next death";
        else notice=line(ai.dialogue.visible,ai.dialogue.alternate);
        engine.text(notice,520,210,0.8f,{1.f,0.74f,0.53f});
        if (!showStatus || !stage || paused || ai.state==State::Dead) return;
        std::ostringstream s;
        s<<"Ch."<<stage<<"  "<<label(ai.state);
        if (ai.state!=State::Hidden && std::isfinite(ai.gap))
            s<<std::fixed<<std::setprecision(1)<<"  "<<ai.gap<<" m";
        if (ai.state==State::Watch)
            s<<"  "<<(ai.still>=chapters[stage-1].wait ? (ai.shots ? "[K] Again" : "[K] Photo") : "Stand still");
        engine.text(s.str(),60,1090,0.5f);
    }
public:
    explicit Session(gameEngine& e):engine(e) {}
    void restorePhoto(bool owned) { oldPhoto=owned; }
    int chapterNumber() const { return stage; }
    bool blocksMonologue() const {
        return paused || ai.state==State::Dead || ai.state==State::Chase ||
               ai.state==State::Contact || ai.dialogue.visible!=Cue::None;
    }
    bool clear(Point a,Point b) {
        double d=distance(a,b);
        if (d<1e-5) return true;
        glm::vec3 dir(float((b.x-a.x)/d),0,float((b.z-a.z)/d));
        JPH::RayCastResult hit;
        return !engine.loader->phymachine.ray_cast(
            {float(a.x),basement ? -1.65f : 1.15f,float(a.z)},dir,float(d),hit);
    }
    bool standable(Point q) {
        return engine.loader->phymachine.shouldShow({float(q.x),basement ? -1.85f : 0.95f,float(q.z)});
    }
    bool open(const std::string& id) {
        auto& doors=engine.loader->doorMap;
        return doors.count(id) && doors.at(id) && ai.now>=openingUntil[id];
    }
    bool doorSafe(const Portal& gate) {
        auto& doors=engine.loader->doorMap;
        if (!doors.count(gate.id) || ai.now<openingUntil[gate.id]) return false;
        // Preserve the route back to the chapter entrance. Side doors are
        // never needed on this corridor-only route.
        if (basement ? !open("ARCH_Door_Basement_39") : !open("ARCH_Door_Entrance_32")) return false;
        for (auto& [body,entry]:engine.loader->phymachine.DynamicMap) {
            if (entry.first==gate.id || !entry.second) continue;
            auto pos=(*entry.second)[3];
            if (std::abs(pos.y-(basement ? -2.8 : 0.))<2.2 && distance(gate.at,{pos.x,pos.z})<1.5)
                return false;
        }
        return true;
    }
    bool toggleDoor(const std::string& id) {
        if (!engine.toggleDoor(id)) return false;
        openingUntil[id]=ai.now+2.1;
        return true;
    }
    std::optional<bool> light(const std::string& id) {
        auto& lights=engine.loader->lightCollection.controller;
        if (!lights.count(id)) return {};
        return lights.at(id).second;
    }
    bool visible(const std::string& id) {
        auto order=engine.loader->lightCollection.choose_to_update(engine.getCamPos(),engine.getPos());
        return std::find(order.begin(),order.end(),id)!=order.end();
    }
    bool backupLight(const std::string& id) {
        if (engine.flashlightEnabled()) return true;
        for (auto& [name,item]:engine.loader->lightCollection.controller)
            if (name!=id && item.second && visible(name)) return true;
        return false;
    }
    bool toggleLight(const std::string& id) {
        auto& lights=engine.loader->lightCollection.controller;
        auto found=lights.find(id);
        if (found==lights.end()) return false;
        found->second.second=!found->second.second;
        return true;
    }

    void update(bool allowPickup=true, bool defaultPhoto=true) {
        apply([&](int key){ return (key!=GLFW_KEY_Q || allowPickup) && engine.getKeyPressedThisMoment(key); },
              [&](int key){ return (key!=GLFW_KEY_Q || defaultPhoto) && engine.getKeyPressed(key); },engine.getDeltaTime());
    }
private:
    template<class Pressed,class Held>
    void apply(Pressed pressed,Held held,double dt) {
        reviewing=false;
        auto pos=engine.getPos();
        Frame f;
        f.player={pos.x,pos.z};
        f.chapter=stage;
        if (ai.state==State::Dead) {
            if (pressed(GLFW_KEY_R) && ai.outcome!=Outcome::Ending) {
                reload();
                f.retry=true;
                ai.tick(*this,f,0);
            } else relocate(frozen);
            hud();
            return;
        }
        if (pressed(GLFW_KEY_P)) {
            paused=!paused;
            if (paused) frozen=character().GetPosition();
            else {
                relocate(frozen);
                f.player={frozen.GetX(),frozen.GetZ()};
                ai.tick(*this,f,0);
                hud();
                return;
            }
        }
        if (paused) {
            relocate(frozen);
            f.paused=true;
            ai.tick(*this,f,0);
            hud();
            return;
        }
        if (pressed(GLFW_KEY_H)) showStatus=!showStatus;
        auto target=engine.getFocusedObject();
        // The normal focus list only includes dynamic objects. The wall
        // switches are a static mesh, so resolve the nearest actual hit on Q.
        if (pressed(GLFW_KEY_Q) && !target) {
            auto& physics=engine.loader->phymachine;
            auto dir=engine.getCameraForward();
            JPH::RayCastResult hit;
            if (physics.ray_cast(pos,dir,10.f,hit)) {
                auto it=physics.StaticMap.find(hit.mBodyID);
                if (it!=physics.StaticMap.end() && it->second=="ARCH_SwitchesSockets_65")
                    target=it->second;
            }
        }
        if (pressed(GLFW_KEY_F) && target && toggleDoor(*target)) ai.effects.touched(*target,ai.now);
        if (pressed(GLFW_KEY_E)) engine.toggleFlashlight();
        if (pressed(GLFW_KEY_G)) {
            engine.change_red();
            engine.setMoveMode(10.f);
        }
        const bool wallSwitch=pressed(GLFW_KEY_Q) && target && *target=="ARCH_SwitchesSockets_65";
        if (pressed(GLFW_KEY_Z) || wallSwitch) {
            engine.change_light();
            for (const auto& id:engine.loader->lightCollection.prolight) ai.effects.touched(id,ai.now);
        }
        if (pressed(GLFW_KEY_Q) && target && !wallSwitch) {
            if (*target=="PROP_Corridor_Photo_3_147") oldPhoto=true;
            engine.get_obj(10.f);
        }
        if (held(GLFW_KEY_Q) && target && *target=="PROP_Corridor_Photo_3_147")
            engine.changeStateofSubWindow("",true);
        if (held(GLFW_KEY_TAB) && photoCount) {
            reviewing=true;
            engine.changeStateofSubWindow("Ghost",true);
        }

        bool downstairs=pos.y<-0.8f;
        // Cross the lower landing, not just the height threshold on the stairs.
        if (downstairs && (pos.z< -3.f || pos.x<14.f) && pos.y< -1.2f) basement=true;
        if (!stage && pos.x>0 && pos.y>0) stage=1;
        int next=basement ? 3 : (oldPhoto ? 2 : stage);
        bool changed=next!=ai.chapter;
        stage=f.chapter=next;
        f.safe=basement ? (!downstairs || (pos.z>=-1.1f && pos.x>=14) ||
            distance(f.player,{16,-1.1})<=1.5) : pos.y<0;
        f.airborne=character().GetGroundState()!=JPH::CharacterBase::EGroundState::OnGround;
        f.shot=pressed(GLFW_KEY_K);
        if (basement && !f.safe && room(f.player,3)==Power) {
            powerFound=true;
            if (oldPhoto && pressed(GLFW_KEY_Y)) sacrifice=!sacrifice;
        }
        f.powerClue=powerFound;
        f.sacrifice=sacrifice;
        auto result=ai.tick(*this,f,dt);
        if (changed && stage) save();
        if (result!=Outcome::None) frozen=character().GetPosition();
        else if (f.shot) capture(ai);
        hud();
    }
};
} // namespace haunt
