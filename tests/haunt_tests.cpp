#include "haunt/controller.h"
#include <iostream>
#include <stdexcept>

using namespace haunt;
#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(std::to_string(__LINE__) + ": " #expr); } while(false)

struct World {
    bool blocked=false, spawn=true, safe=true, lit=false, lamps=true;
    std::set<std::string> doors;
    int toggles=0;
    bool nearOnly=false;
    bool clear(Point,Point) { return !blocked; }
    bool standable(Point p) { return spawn && (!nearOnly || p.x==2); }
    bool open(const std::string& id) { return doors.count(id)!=0; }
    bool doorSafe(const Portal&) { return safe; }
    bool toggleDoor(const std::string& id) {
        if (!doors.erase(id)) doors.insert(id);
        return true;
    }
    bool visible(const std::string&) { return lamps; }
    bool backupLight(const std::string&) { return true; }
    std::optional<bool> light(const std::string&) { return lit; }
    bool toggleLight(const std::string&) { ++toggles; lit=!lit; return true; }
};
struct Run {
    Controller c{123};
    Frame f{{2,-7},2};
    World w;
    Run() { step(0); }
    Outcome step(double dt,bool shot=false) {
        f.shot=shot;
        return c.tick(w,f,dt);
    }
    void prepare() {
        c.ghost={9,-7};
        step(2,true);
        CHECK(c.shots==1 && c.gap==7);
        step(0.8,true);
        CHECK(c.state==State::Approach);
    }
    void contact() {
        prepare();
        c.ghost={2.5,-7};
        step(0);
        CHECK(c.state==State::Chase);
        step(0.99);
        CHECK(c.state==State::Chase);
        step(0.01);
        CHECK(c.state==State::Contact);
    }
};

void photos() {
    Run moving;
    moving.prepare();
    moving.step(0.25);
    moving.f.player.x+=0.15;
    moving.step(0.05);
    CHECK(moving.c.state==State::Watch && std::abs(moving.c.ghost.x-8.6)<1e-6);
    Run a;
    a.step(1.99,true);
    CHECK(!a.c.shots);
    a.step(0.01,true);
    CHECK(a.c.shots==1);
    a.step(0.79,true);
    CHECK(a.c.shots==1);
    a.step(0.01,true);
    CHECK(a.c.shots==2);
    a.step(0.25,true);
    CHECK(a.c.shots==2 && std::abs(a.c.gap-5.1)<1e-6);
    a.f.player.x+=0.26;
    a.step(0.01,true);
    CHECK(a.c.state==State::Watch && a.c.shots==0 && a.c.alert);
    CHECK(std::abs(a.c.ghost.x-7.1)<1e-6);
    a.step(2,true);
    CHECK(a.c.shots==1 && a.c.state==State::Watch);
    a.step(0.8,true);
    CHECK(a.c.state==State::Approach);
    for (double interval:{8.,8.01}) {
        Run b;
        b.step(2,true);
        b.step(interval,true);
        CHECK(b.c.shots==(interval==8 ? 2 : 1));
    }
    Run b;
    b.prepare();
    b.step(0.8);
    CHECK(b.c.state==State::Watch && std::abs(b.c.gap-5.9)<1e-6);
    b.step(0,true);
    b.step(1);
    CHECK(b.c.state==State::Disturb && std::abs(b.c.gap-4.525)<1e-6);
    b.step(1,true);
    CHECK(b.c.shots==3 && b.c.state==State::Watch);
    b.step(0,true);
    b.step(1);
    CHECK(b.c.state==State::Chase && std::abs(b.c.gap-3)<1e-6);
    b.step(1.5);
    CHECK(std::abs(b.c.gap-1.9)<1e-6);
}

void deaths() {
    Run r;
    r.contact();
    r.step(0.34);
    r.f.paused=true;
    r.step(10,true);
    r.f.paused=false;
    r.step(1);
    CHECK(r.step(0.01)==Outcome::Memory);
    CHECK(r.step(1)==Outcome::None && r.c.state==State::Dead);
    r.f.retry=true;
    r.step(0);
    r.f.retry=false;
    r.step(2.99);
    CHECK(r.c.state==State::Hidden);
    r.step(0.02);
    r.contact();
    CHECK(r.step(0.35)==Outcome::Retry);
    for (int i=0;i<4;++i) {
        Run b;
        b.contact();
        b.step(0.34);
        if (i==0) b.f.safe=true;
        if (i==1) b.f.chapter=1;
        if (i==2) b.w.blocked=true;
        if (i==3) b.f.cinematic=true;
        CHECK(b.step(0.1)==Outcome::None && b.c.state!=State::Dead);
        if (i<2) CHECK(b.c.state==State::Hidden);
        if (i==2) CHECK(b.c.state==State::Watch);
    }
    Run t;
    t.contact();
    t.f.player.x=3.5;
    t.step(0.35);
    CHECK(t.c.state==State::Chase);
    t.w.blocked=true;
    t.step(2);
    CHECK(!t.c.alert && t.c.state==State::Watch);
    t.step(5);
    CHECK(t.c.state==State::Hidden);
    Run far;
    far.contact();
    far.c.ghost={10,-7};
    far.step(0); // Contact ends first; the next tick starts chase escape timing.
    far.step(3);
    CHECK(!far.c.alert && far.c.state==State::Watch);
}

void chaptersAndRoutes() {
    Controller near(9);
    World constrained;
    constrained.nearOnly=true;
    Frame f{{3,-7},2};
    near.tick(constrained,f,0);
    constrained.nearOnly=false;
    near.tick(constrained,f,0.99);
    CHECK(near.state==State::Hidden);
    near.tick(constrained,f,0.01);
    CHECK(near.state==State::Watch && near.gap>=4);
    Run priority;
    priority.f.chapter=3;
    priority.f.player={11,-6.6};
    priority.step(0);
    priority.step(0);
    priority.step(1.5,true);
    priority.step(0.8,true);
    CHECK(priority.c.state==State::Approach);
    priority.f.player.x=12.5;
    priority.step(1);
    CHECK(priority.c.state==State::Chase && priority.c.gap==4 && priority.w.toggles==0);
    priority.step(1);
    CHECK(priority.c.gap==4);
    priority.f.player.x=12;
    priority.step(0.5);
    CHECK(std::abs(priority.c.gap-3.1)<1e-6);
    Run r;
    r.w.spawn=false;
    r.f.chapter=1;
    r.step(0);
    r.step(0);
    r.w.spawn=true;
    r.step(0.99);
    CHECK(r.c.state==State::Hidden);
    r.step(0.01);
    CHECK(r.c.state==State::Watch);
    r.step(3,true);
    r.c.ghost={2.3,-7};
    r.step(1,true);
    CHECK(r.c.state==State::Watch && r.c.gap<0.31);
    r.f.chapter=3;
    r.f.player={10,-6.6};
    r.step(0);
    r.step(0);
    r.step(1.5,true);
    r.step(0.8,true);
    r.step(1);
    CHECK(r.c.state==State::Disturb);
    r.c.ghost={10.3,-6.6};
    r.step(0);
    r.step(1.01);
    r.f.sacrifice=true;
    CHECK(r.step(0.35)==Outcome::Ending);
    r.f.retry=true;
    r.step(0);
    CHECK(r.c.state==State::Dead);
    World w;
    Run wall;
    wall.contact();
    wall.f.player={2,-7.9};
    wall.c.ghost={2,-8.1};
    wall.step(0.35);
    CHECK(wall.c.state==State::Watch && !wall.c.alert);
    CHECK(route({7,-7.8},{7,-8.2},2,w).length==infinity);
    w.doors.insert("ARCH_Door_Bedroom_35");
    auto path=route({7,-7.8},{7,-8.2},2,w);
    CHECK(path.direct && std::abs(path.length-0.4)<1e-6);
    CHECK(route({7,-7.8},{7,-8.2},1,w).length==infinity);
    Point p{7,-7.8};
    path.walk(p,0.3);
    CHECK(std::abs(p.z+8.1)<1e-6);
}

void disturbances() {
    World w;
    Effects e(1);
    CHECK(e.trigger(w,1,{6,-7},{3,-7},0,15)==Cue::Light && w.lit);
    e.restore(w);
    CHECK(!w.lit);
    CHECK(e.trigger(w,1,{6,-7},{3,-7},16,15)==Cue::None);
    e.trigger(w,1,{6,-7},{3,-7},21,15);
    e.touched("CEIL_Fixture_Corridor_B_75",22);
    e.restore(w);
    CHECK(w.toggles==3);
    w.lamps=false;
    w.safe=false;
    CHECK(e.trigger(w,2,{3,-7},{12,-7},42,10)==Cue::None);
    w.safe=true;
    CHECK(e.trigger(w,2,{3,-7},{12,-7},52,10)==Cue::Door && w.doors.size()==1);
    CHECK(e.trigger(w,2,{3,-7},{12,-7},83,10)==Cue::Door && w.doors.empty());
    Dialogue d;
    d.say(Cue::Photo,0);
    d.say(Cue::Door,1);
    CHECK(d.visible==Cue::Photo);
    d.dismiss();
    d.say(Cue::Photo,22);
    CHECK(d.visible==Cue::None);
    d.newChapter();
    d.enqueue=[](Dialogue::Request) { return true; };
    std::optional<Dialogue::Reply> reply;
    d.poll=[&]{return reply;};
    d.say(Cue::Warning,0);
    CHECK(d.pending);
    auto old=d.pending->id;
    d.newChapter();
    d.say(Cue::Warning,0);
    reply=Dialogue::Reply{old,"1"};
    d.update(0.1);
    CHECK(d.visible==Cue::None && d.pending);
    d.update(1.5);
    CHECK(d.visible==Cue::Warning && d.failures==1);
    d.say(Cue::Light,22);
    reply=Dialogue::Reply{d.pending.value().id,"open door"};
    d.update(22.2);
    CHECK(d.visible==Cue::Light && !d.alternate && d.failures==2);
    d.newChapter();
    d.say(Cue::Warning,23);
    reply=Dialogue::Reply{d.pending.value().id,"1"};
    d.update(23.2);
    CHECK(d.alternate && d.failures==0);
}

int main() {
    try {
        photos();
        deaths();
        chaptersAndRoutes();
        disturbances();
        std::cout<<"All haunt behavior checks passed.\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
