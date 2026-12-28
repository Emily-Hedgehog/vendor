#pragma once
#include "events.h"

namespace haunt {
enum class State { Hidden, Watch, Approach, Disturb, Chase, Contact, Dead };
enum class Outcome { None, Memory, Retry, Ending };
inline const char* label(State state) {
    static constexpr const char* names[]={"Dormant","Watching","Closing in","Disturbance",
        "RUN!","Contact!","Dead"};
    return names[static_cast<int>(state)];
}
struct Rules { double wait, stride; int count; double radius, speed, cooldown, sense; };
inline constexpr Rules chapters[]={
    {3,0.8,2,0,0,15,10}, {2,1.1,2,3,2.2,10,12}, {1.5,1.4,1,4,2.8,6,15}
};
struct Frame {
    Point player{};
    int chapter=0;
    bool shot=false, paused=false, cinematic=false, safe=false, airborne=false;
    bool retry=false, sacrifice=false, powerClue=false;
};

class Controller {
    friend class Playtest;
    Point previous{}, origin{}, sample{};
    bool sampled=false, occupied=false, held=false, cutscene=false;
    double sampleTime=0, last=0, farTime=0, blocked=0, entered=0, pursuit=0;
    double spawnAt=0, protectedUntil=0;
    bool sawMemory=false, firstPhoto=false, firstEffect=false;
    void clearRound() { shots=completed=0; remaining=0; }
    void enter(State s) {
        if (s!=state) dialogue.pending.reset();
        state=s;
        entered=now;
        farTime=blocked=0;
        if (s!=State::Watch && s!=State::Disturb) dialogue.dismiss();
    }
    void chase() {
        clearRound();
        enter(State::Chase);
        pursuit=now;
    }
    void escape() {
        clearRound();
        alert=false;
        enter(State::Watch);
    }
    template<class World>
    void hide(World& w) {
        effects.restore(w);
        enter(State::Hidden);
        occupied=alert=sampled=false;
        clearRound();
        still=0;
        gap=infinity;
        spawnAt=now;
    }
    bool moving(Point p, double dt, bool airborne) {
        if (!sampled) {
            sampled=true;
            sample=origin=p;
            sampleTime=0;
            return airborne;
        }
        sampleTime+=dt;
        bool check=sampleTime+1e-7>=0.2;
        // Reject a sample as soon as it exceeds the full 0.2 s allowance.
        // Waiting for the next boundary allowed one extra approach step.
        bool moved=airborne || distance(p,origin)>0.25 ||
            distance(p,sample)>0.15*std::max(0.2,sampleTime)+1e-7;
        if (check || moved) {
            sample=p;
            sampleTime=0;
        }
        if (moved) { origin=p; still=0; }
        else still+=dt;
        return moved;
    }

public:
    explicit Controller(unsigned seed):effects(seed) {}
    Effects effects;
    Dialogue dialogue;
    State state=State::Hidden;
    Outcome outcome=Outcome::None;
    int chapter=0, shots=0, completed=0;
    double now=0, still=0, gap=infinity, remaining=0;
    bool alert=false;
    Point ghost{};

    // Returns a story event only on the frame that acquires the death lock.
    template<class World>
    Outcome tick(World& w, Frame f, double dt) {
        if (state==State::Dead) {
            if (!f.retry || outcome==Outcome::Ending) return Outcome::None;
            hide(w);
            outcome=Outcome::None;
            protectedUntil=now+3;
            return Outcome::None;
        }
        if (chapter!=f.chapter) {
            const bool switching=chapter!=0;
            hide(w);
            chapter=f.chapter;
            dialogue.newChapter();
            firstPhoto=firstEffect=false;
            effects.next=now;
            effects.ready.clear();
            protectedUntil=now;
            f.shot=false;
            if (switching) return Outcome::None;
        }
        if (f.paused || f.cinematic) {
            held=true;
            if (f.cinematic && !cutscene) {
                cutscene=true;
                effects.restore(w);
                dialogue.dismiss();
                if (state==State::Disturb) enter(State::Watch);
                if (state==State::Contact) chase();
            }
            return Outcome::None;
        }
        Point p=f.player;
        if (!std::isfinite(p.x) || !std::isfinite(p.z) || !std::isfinite(dt) || dt<0) {
            if (state==State::Contact) enter(State::Chase);
            sampled=false;
            return Outcome::None;
        }
        if (held) {
            held=cutscene=false;
            f.shot=false;
            dt=0;
            if (sampled && distance(p,previous)>0.25) hide(w);
            sampled=false;
        }
        now+=dt;
        if (now>=effects.expiry) effects.restore(w);
        if (chapter<1 || chapter>3 || f.safe || now<protectedUntil || !room(p,chapter)
            || (sampled && distance(previous,p)>3)) {
            hide(w);
            return Outcome::None;
        }
        previous=p;
        bool moved=moving(p,dt,f.airborne);
        const auto& rule=chapters[chapter-1];
        if (!occupied) {
            if (now<spawnAt) return Outcome::None;
            spawnAt=now+1;
            for (Point q:anchors[chapter-1]) {
                if (!w.standable(q)) continue;
                double d=route(q,p,chapter,w).length;
                if (d>=4 && d<infinity) {
                    occupied=true;
                    ghost=q;
                    break;
                }
            }
            if (!occupied) return Outcome::None;
        }
        Route path=route(ghost,p,chapter,w);
        gap=path.length;
        bool reachable=gap<infinity;
        auto danger=[&]{ return alert && rule.speed>0 && gap<=rule.radius+1e-7; };
        auto contact=[&]{ return gap<=0.65 && path.direct; };
        auto advance=[&](double budget,double speed) {
            double total=0;
            while (total<budget && gap<infinity && gap>0) {
                const double used=path.walk(ghost,std::min(budget-total,speed*0.05));
                if (used<=0) break;
                total+=used;
                path=route(ghost,p,chapter,w);
                gap=path.length;
                if (state==State::Chase ? contact() : danger()) break;
            }
            return total;
        };
        switch (state) {
        case State::Hidden:
            if (gap>rule.sense && !(f.shot && reachable)) break;
            enter(State::Watch);
            [[fallthrough]];
        case State::Watch:
            if (danger()) { chase(); break; }
            farTime=(gap>rule.sense+2 && !(f.shot && reachable)) ? farTime+dt : 0;
            if (farTime>=5) { hide(w); break; }
            if (moved || !reachable || now-last>8+1e-7) clearRound();
            if (!f.shot || !reachable || still+1e-7<rule.wait ||
                (shots && now-last<0.8-1e-7)) break;
            last=now;
            if (++shots==1) {
                if (!firstPhoto) dialogue.say(chapter==2 ? Cue::Photo : Cue::Warning,now);
                firstPhoto=true;
                break;
            }
            alert=true;
            if (danger()) { chase(); break; }
            remaining=std::min(rule.stride*(1+0.25*std::min(shots-2,2)),
                std::max(0.,gap-std::max(1.5,rule.radius)));
            if (remaining>0) enter(State::Approach);
            break;
        case State::Approach:
            if (danger()) { chase(); break; }
            if (moved || !reachable) { clearRound(); enter(State::Watch); break; }
            remaining-=advance(std::min({remaining,1.6*dt,std::max(0.,gap-std::max(1.5,rule.radius))}),1.6);
            if (danger()) { chase(); break; }
            if (remaining<=0.001 || gap<=std::max(1.5,rule.radius)+0.001) {
                remaining=0;
                if (++completed>=rule.count && now>=effects.next) {
                    completed=0;
                    enter(State::Disturb);
                    Cue cue=effects.trigger(w,chapter,p,ghost,now,rule.cooldown);
                    if (!firstEffect && chapter==3 && f.powerClue) cue=Cue::Basement;
                    firstEffect=true;
                    dialogue.say(cue,now);
                } else enter(State::Watch);
            }
            break;
        case State::Disturb:
            if (danger()) chase();
            else if (moved || !reachable) { clearRound(); enter(State::Watch); }
            else if (now-entered>=1-1e-7) enter(State::Watch);
            break;
        case State::Chase:
            blocked=reachable ? 0 : blocked+dt;
            farTime=gap>rule.radius+4 ? farTime+dt : 0;
            if (blocked>=2-1e-7 || farTime>=3-1e-7) { escape(); break; }
            if (!reachable || now-pursuit<1) break;
            if (!contact()) advance(rule.speed*std::min(dt,now-pursuit-1),rule.speed);
            if (contact()) enter(State::Contact);
            break;
        case State::Contact:
            if (!reachable) escape();
            else if (!contact()) enter(State::Chase);
            else if (now-entered>=0.35-1e-7) {
                enter(State::Dead);
                effects.restore(w);
                outcome=Outcome::Retry;
                if (chapter==2 && !sawMemory) { sawMemory=true; outcome=Outcome::Memory; }
                if (chapter==3 && f.sacrifice) outcome=Outcome::Ending;
                return outcome;
            }
            break;
        case State::Dead: break;
        }
        dialogue.update(now);
        return Outcome::None;
    }
};
} // namespace haunt
