#pragma once
#include "apartment.h"
#include <map>
#include <optional>
#include <random>
#include <set>
#include <functional>
#include <cstdint>

namespace haunt {
enum class Cue { None, Warning, Photo, Light, Door, Basement };
inline const char* line(Cue cue, bool alternate=false) {
    if (alternate && cue==Cue::Warning) return "Another photo brings me closer.";
    if (alternate && cue==Cue::Light) return "Did the light change again?";
    switch(cue) {
    case Cue::Warning: return "Stop taking pictures. I get closer.";
    case Cue::Photo: return "I kept that old photograph.";
    case Cue::Light: return "Did you see the light change?";
    case Cue::Door: return "You heard that door, too?";
    case Cue::Basement: return "It was this dark that night.";
    default: return "";
    }
}

// An optional nonblocking selector can enqueue a choice between two reviewed
// lines. Replies are polled on the game thread. No model text reaches the HUD.
struct Dialogue {
    struct Request { std::uint64_t id; Cue cue; double deadline; };
    struct Reply { std::uint64_t id; std::string choice; };
    std::function<bool(Request)> enqueue;
    std::function<std::optional<Reply>()> poll;
    std::optional<Request> pending;
    std::uint64_t sequence=0;
    int failures=0;
    bool alternate=false;
    std::set<Cue> played;
    Cue visible=Cue::None;
    double expires=0, next=0;
    void display(Cue cue,double now,bool variant=false) {
        alternate=variant;
        played.insert(cue);
        visible=cue;
        expires=now+3;
        next=now+20;
    }
    void say(Cue cue,double now) {
        if (cue==Cue::None || pending || now<next || played.size()>=3 || played.count(cue)) return;
        if (enqueue && poll && failures<3 && (cue==Cue::Warning || cue==Cue::Light)) {
            Request request{++sequence,cue,now+1.5};
            try {
                if (enqueue(request)) {
                    pending=request;
                    return;
                }
            } catch (const std::exception&) { /* Use the reviewed fallback below. */ }
            ++failures;
        }
        display(cue,now);
    }
    void update(double now) {
        if (now>=expires) visible=Cue::None;
        if (!pending) return;
        const auto request=*pending;
        if (now<request.deadline) {
            try {
                auto reply=poll();
                if (!reply || reply->id!=request.id) return;
                if (reply->choice=="0" || reply->choice=="1") {
                    pending.reset();
                    failures=0;
                    display(request.cue,now,reply->choice=="1");
                    return;
                }
            } catch (const std::exception&) { /* Treat service failure as a timeout. */ }
        }
        pending.reset();
        ++failures;
        display(request.cue,now);
    }
    void dismiss() { visible=Cue::None; pending.reset(); }
    void newChapter() {
        dismiss();
        played.clear();
        failures=0;
        next=0;
    }
};

struct Fixture { const char* id; Point at; int firstChapter; };
inline constexpr Fixture fixtures[] = {
    {"CEIL_Fixture_Corridor_B_75",{7.5,-7},1},
    {"FURN_Living_FloorLamp_100",{8.35,-1},1},
    {"CEIL_Fixture_Bedroom_Bulb_80",{4,-11},2},
    {"CEIL_Fixture_Kitchen_79",{11.5,-3},2},
    {"BSMT_Fixture_Hub_379",{16.5,-6.8},3},
    {"BSMT_Fixture_Storage_381",{4,-11},3},
    {"BSMT_Fixture_Corr_A_377",{3,-7.9},3}
};

struct Effects {
    std::map<std::string,double> ready;
    std::string temporary;
    bool expected=false;
    double expiry=0, next=0;
    std::mt19937 rng;
    explicit Effects(unsigned seed):rng(seed) {}

    void touched(const std::string& id,double now) {
        ready[id]=std::max(ready[id],now+2);
        if (temporary==id) temporary.clear();
    }
    template<class World>
    void restore(World& w) {
        if (temporary.empty()) return;
        if (w.light(temporary)==expected && !w.toggleLight(temporary)) ready[temporary]=infinity;
        temporary.clear();
    }

    template<class World>
    Cue trigger(World& w, int chapter, Point p, Point g, double now, double cooldown) {
        next=now+cooldown;
        struct Pick { std::string id; double d=infinity; };
        Pick picks[4];
        auto consider=[&](int type,const std::string& id, double d) {
            auto& best=picks[type];
            if (d<=6 && now>=ready[id] && (d<best.d || (d==best.d && id<best.id)))
                best={id,d};
        };
        Room here=room(p,chapter);
        for (auto& f:fixtures) {
            if (f.firstChapter>chapter || (chapter==3)!=(f.firstChapter==3)) continue;
            auto on=w.light(f.id);
            if (!on || !w.visible(f.id) || (*on && !w.backupLight(f.id))) continue;
            Room there=room(f.at,chapter);
            bool nearby=here==there;
            for (auto& gate:portals)
                if (((gate.a==here && gate.b==there) || (gate.b==here && gate.a==there))
                    && (!*gate.id || w.open(gate.id))) nearby=true;
            if (nearby) consider(*on ? 0 : 1,f.id,route(p,f.at,chapter,w).length);
        }
        for (auto& gate:portals) {
            if (chapter<2 || !allowed(gate.a,chapter) || here!=gate.a ||
                !(gate.b==Bedroom || gate.b==Kitchen || gate.b==Store || gate.b==Shop)) continue;
            // Only operate from the corridor side, never seal an occupied room.
            if (room(g,chapter)==gate.b || distance(p,gate.at)<2.4 || distance(g,gate.at)<2.4 ||
                !w.doorSafe(gate) || !w.clear(p,towards(gate.at,p,0.6))) continue;
            consider(w.open(gate.id) ? 3 : 2,gate.id,distance(p,gate.at));
        }
        constexpr int weights[]={35,30,20,15};
        int total=0;
        for (int i=0;i<4;++i) if (!picks[i].id.empty()) total+=weights[i];
        if (!total) return Cue::None;
        double draw=double(rng())/(double(rng.max())+1)*total;
        for (int i=0;i<4;++i) {
            auto& id=picks[i].id;
            if (id.empty() || (draw-=weights[i])>=0) continue;
            if (i>=2) {
                if (!w.toggleDoor(id)) break;
                ready[id]=now+30;
                return Cue::Door;
            }
            if (!w.toggleLight(id)) break;
            temporary=id;
            expected=i==1;
            expiry=now+(expected ? 3 : 2);
            ready[id]=now+20;
            return Cue::Light;
        }
        return Cue::None;
    }
};
} // namespace haunt
