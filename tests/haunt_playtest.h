#pragma once
#include <fstream>
#include <stdexcept>

namespace haunt {
// Runs on the real game thread, with the loaded apartment, camera, Jolt
// character and framebuffers. Only key snapshots and gameplay dt are scripted.
class Playtest {
    Session& s;
    gameEngine& e;
    Controller& c;
    std::vector<std::function<bool()>> actions;
    size_t index=0;
    int frame=0, age=0;
    double doorTime=0;
    bool manualLight=false, autoDoor=false;
    std::ofstream log;
    unsigned char photoBackground[20 * 20 * 4]{};
    void check(bool ok,const std::string& message) {
        if (!ok) throw std::runtime_error(message);
    }
    void tick(double dt=0.1,int key=0,int held=0) {
        State before=c.state;
        const double previousShotTime=c.last;
        auto previousLight=c.effects.temporary;
        bool workshop=e.loader->doorMap.at("BSMT_Door_Workshop_235");
        auto p=e.getPos();
        s.apply([=](int k){return k==key;},[=](int k){return k==held || k==key;},dt);
        const char* event="";
        if (workshop!=e.loader->doorMap.at("BSMT_Door_Workshop_235")) {
            event=workshop ? "E4" : "E3";
            if (c.state==State::Disturb && c.chapter==3 && !workshop) autoDoor=true;
        }
        if (previousLight!=c.effects.temporary) {
            if (!c.effects.temporary.empty()) event=c.effects.expected ? "E2" : "E1";
            else event=key==GLFW_KEY_Q ? "manual" : "restore";
        }
        const char* shot="";
        if (key==GLFW_KEY_K)
            shot=s.paused ? "paused" : c.last!=previousShotTime ? "accepted" :
                before!=State::Watch ? "state" : "timing";
        log<<frame<<','<<index<<','<<c.now<<','<<key<<','<<c.chapter<<','<<label(before)<<','
           <<label(c.state)<<','<<p.x<<','<<p.y<<','<<p.z<<','<<c.ghost.x<<','<<c.ghost.z
           <<','<<c.gap<<','<<c.still<<','<<c.shots<<','<<c.completed<<','<<c.remaining
           <<','<<c.alert<<','<<c.effects.temporary<<','<<int(c.outcome)<<','
           <<e.getFocusedObject().value_or("")<<','<<event<<','<<shot<<','<<held<<'\n';
        if (before!=c.state || key)
            std::cout<<index<<" Ch"<<c.chapter<<" "<<label(c.state)<<" D="<<c.gap
                     <<" still="<<c.still<<" n="<<c.shots<<" lamp="<<c.effects.temporary<<std::endl;
    }
    void once(std::function<void()> fn) {
        actions.push_back([fn]{fn(); return true;});
    }
    void wait(double dt,int key=0,int held=0) {
        once([=]{tick(dt,key,held);});
    }
    void look(float x,float y,float z) {
        glm::vec3 d=glm::normalize(glm::vec3(x,y,z)-e.getPos());
        auto& cam=*e.playercam;
        cam.Yaw=glm::degrees(std::atan2(d.z,d.x));
        cam.Pitch=glm::degrees(std::asin(d.y));
        cam.ProcessMouseMovement(0,0);
    }
    void aim(float x,float y,float z) {
        once([=]{
            look(x,y,z);
            tick();
        });
    }
    void walk(double x,double z,double tolerance=0.08) {
        actions.push_back([=]{
            auto p=e.getPos();
            double d=distance({p.x,p.z},{x,z});
            if (d<tolerance) { tick(0.05); return true; }
            check(age<160,"blocked walking to "+std::to_string(x)+","+std::to_string(z));
            auto& cam=*e.playercam;
            cam.Yaw=glm::degrees(float(std::atan2(z-p.z,x-p.x)));
            cam.Pitch=0;
            cam.ProcessMouseMovement(0,0);
            cam.ProcessKeyboard(FORWARD);
            double dt=std::min(0.05,d/3);
            e.loader->phymachine.update(float(dt));
            e.loader->getRay(cam);
            tick(dt);
            return false;
        });
    }
    void door(std::string id,float x,float y,float z) {
        aim(x,y,z);
        once([=]{
            check(e.getFocusedObject()==id,"door not focused: "+id);
            tick(0.1,GLFW_KEY_F);
            check(!s.open(id),"animated door marked open");
            doorTime=e.getRunTime();
        });
        actions.push_back([=]{
            tick(e.getDeltaTime());
            check(c.state!=State::Dead && e.getRunTime()-doorTime<8,"interrupted while waiting for door "+id);
            return e.getRunTime()-doorTime>2.3 && s.open(id);
        });
    }
    void hunt(Outcome expected) {
        actions.push_back([=]{
            check(age<180,"chase did not finish");
            const std::string lamp="CEIL_Fixture_Corridor_B_75";
            if (expected==Outcome::Memory && c.effects.temporary==lamp) {
                check(s.light(lamp)==true,"disturbance did not turn on lamp");
                look(10.8f,1.2f,-7.934f);
                e.loader->getRay(*e.playercam);
                tick(0.1,GLFW_KEY_Q);
                check(s.light(lamp)==false && c.effects.temporary.empty(),"switch did not override ghost");
                manualLight=true;
                return false;
            }
            bool fire=c.state==State::Watch && c.still>=chapters[c.chapter-1].wait && age%10==0;
            tick(0.1,fire ? GLFW_KEY_K : 0);
            return c.state==State::Contact;
        });
        wait(0.34);
        wait(0,GLFW_KEY_P);
        wait(10,GLFW_KEY_K);
        wait(0,GLFW_KEY_P);
        once([=]{
            check(c.state==State::Contact,"pause changed contact");
            if (expected==Outcome::Memory)
                check(manualLight && s.light("CEIL_Fixture_Corridor_B_75")==false,"manual light overwritten");
            tick(0.01);
            check(c.outcome==expected && c.state==State::Dead,"wrong death branch");
        });
        wait(0.1,GLFW_KEY_K);
        if (expected!=Outcome::Ending) {
            wait(0,GLFW_KEY_R);
            wait(2.99);
            once([=]{
                check(c.state==State::Hidden,"missing retry protection");
                tick(0.02);
            });
        }
    }
public:
    explicit Playtest(Session& session):s(session),e(s.engine),c(s.ai),
        log("../build/haunt-playtest.csv") {
        log<<"frame,step,time,key,chapter,before,after,x,y,z,gx,gz,D,still,n,k,remaining,alert,lamp,outcome,focus,event,shot,held\n";
        c.effects.rng.seed(123);
        for (int i=0;i<6;++i) wait(0.05);
        door("ARCH_Door_Entrance_32",0,1,-7);
        walk(2,-7);
        aim(7.5,1,-7);
        once([=]{
            // Read the same 20x20 patch before adding the portrait. The scene
            // brightness depends on the current lighting, even in the corridor.
            GLint previous=0;
            glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&previous);
            glBindFramebuffer(GL_READ_FRAMEBUFFER,e.sceneFBO);
            glReadPixels((SCR_WIDTH-PHOTO_WIDTH)/2+PHOTO_WIDTH/2-65,
                         (SCR_HEIGHT-PHOTO_HEIGHT)/2+PHOTO_HEIGHT/2+150,
                         20,20,GL_BGRA,GL_UNSIGNED_BYTE,photoBackground);
            glBindFramebuffer(GL_READ_FRAMEBUFFER,previous);
            tick(3,GLFW_KEY_K);
        });
        once([=]{
            std::vector<unsigned char> pixels(PHOTO_WIDTH*PHOTO_HEIGHT*4);
            glBindTexture(GL_TEXTURE_2D,e.Scenephoto);
            glGetTexImage(GL_TEXTURE_2D,0,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
            glBindTexture(GL_TEXTURE_2D,0);
            // At this fixed camera angle the forehead is left of centre.
            // Check the supplied blue-black texture and the transparent area
            // above it. The previous solid black quad must fail this check.
            int forehead=0,background=0;
            for (int y=0;y<20;++y) for (int x=0;x<20;++x) {
                auto sample=[&](int u,int v) {
                    return &pixels[4*((PHOTO_HEIGHT/2+v+y)*PHOTO_WIDTH+PHOTO_WIDTH/2+u+x)];
                };
                auto face=sample(-65,65);
                auto gap=sample(-65,150);
                if (face[0]>=13 && face[0]<=19 && face[1]>=9 && face[1]<=15 &&
                    face[2]>=8 && face[2]<=14) ++forehead;
                const auto* scene=&photoBackground[4*(y*20+x)];
                if (gap[0]==scene[0] && gap[1]==scene[1] && gap[2]==scene[2]) ++background;
            }
            check(forehead>320,"portrait forehead color mismatch: "+std::to_string(forehead)+"/400");
            check(background>320,"portrait obscured background: "+std::to_string(background)+"/400 unchanged");
            tick(0.4,0,GLFW_KEY_K);
        });
        wait(0.2,0,GLFW_KEY_TAB);
        once([=]{
            check(c.chapter==1 && c.shots==1,"first shot or held key");
            tick(0.2,GLFW_KEY_K);
            check(c.state==State::Approach,"second shot");
        });
        wait(0.5);
        wait(0.4,GLFW_KEY_K);
        wait(0.7);
        once([=]{
            check(c.state==State::Disturb,"chapter 1 disturbance");
            tick(1);
        });
        walk(5.4,-7);
        wait(3.1,GLFW_KEY_K);
        wait(0.81,GLFW_KEY_K);
        once([=]{
            check(c.gap<0.4 && c.state==State::Watch,"chapter 1 nonlethal contact");
            tick();
        });
        walk(5,-7,0.001);
        aim(6.55f,2.227f,-7.8f);
        once([=]{
            check(e.getFocusedObject()=="PROP_Corridor_Photo_3_147","old photo not focused");
            tick(0.1,GLFW_KEY_Q);
            check(c.chapter==2 && c.state==State::Hidden,"old photo did not reset chapter 2");
        });
        aim(12,1,-7);
        once([=]{
            check(std::abs(c.gap-7)<0.001,"chapter 2 start distance");
            const char* corridorA="CEIL_Fixture_Corridor_A_74";
            const char* corridorB="CEIL_Fixture_Corridor_B_75";
            const char* kitchen="CEIL_Fixture_Kitchen_79";
            const auto a=s.light(corridorA), b=s.light(corridorB), other=s.light(kitchen);
            check(a && b && other,"missing corridor or kitchen fixture");
            tick(0,GLFW_KEY_Z);
            check(s.light(corridorA)==!*a && s.light(corridorB)==!*b,
                  "Z did not toggle both corridor lights");
            check(s.light(kitchen)==other,"corridor switch changed kitchen light");
            // The following hunt must start with B off so the ghost can turn it on.
            // Release and press Z again if the corridor started dark.
            if (!*b) {
                tick(0);
                tick(0,GLFW_KEY_Z);
                check(s.light(corridorA)==a && s.light(corridorB)==b,
                      "second Z press did not restore corridor lights");
                check(s.light(kitchen)==other,"second Z press changed kitchen light");
            }
        });
        once([=]{
            tick(1.99,GLFW_KEY_K);
            check(c.shots==0,"early picture accepted");
        });
        wait(0.01,GLFW_KEY_K);
        wait(0.79,GLFW_KEY_K);
        once([=]{
            check(c.shots==1,"debounce failed");
            tick(0.01,GLFW_KEY_K);
            check(c.state==State::Approach,"0.80s picture rejected");
        });
        wait(0.7);
        once([=]{
            check(std::abs(c.gap-5.9)<0.001,"chapter 2 step one");
            tick(0.1,GLFW_KEY_K);
        });
        wait(0.9);
        once([=]{
            check(c.state==State::Disturb && std::abs(c.gap-4.525)<0.001,"chapter 2 step two");
            tick(0.05);
        });
        hunt(Outcome::Memory);
        hunt(Outcome::Retry);
        wait(2,GLFW_KEY_K);
        wait(0.8,GLFW_KEY_K);
        wait(0.25);
        walk(5.26,-7,0.001);
        once([=]{
            check(c.state==State::Watch && c.shots==0 && c.alert &&
                std::abs(c.ghost.x-11.6)<0.001,"movement did not stop approach");
            tick();
        });
        wait(2,GLFW_KEY_K);
        wait(8.01,GLFW_KEY_K);
        once([=]{
            check(c.state==State::Watch && c.shots==1,"stale shot continued an expired round");
            tick(8,GLFW_KEY_K);
            check(c.state==State::Approach,"eight second boundary rejected");
        });
        walk(1.4,-7);
        once([=]{
            check(c.state==State::Hidden && !c.alert,"entrance did not clear alert");
            tick();
        });
        walk(12,-7);
        door("ARCH_Door_HallDoor_38",14,1,-7);
        walk(16,-7);
        walk(16,-1.75);
        door("ARCH_Door_Basement_39",16,-1.7f,-1.1f);
        walk(16,-0.65);
        walk(14.5,-0.65);
        walk(14.5,-5.8);
        walk(12,-6.5);
        once([=]{check(c.chapter==3,"basement not reached");tick();});
        hunt(Outcome::Retry);
        walk(16.5,-6.5);
        walk(16.5,-7.8);
        door("BSMT_Door_Electrical_237",16,-1.7f,-8.8f);
        walk(16,-10);
        wait(0.1,GLFW_KEY_Y);
        walk(16,-7.8);
        walk(9,-7.8);
        hunt(Outcome::Ending);
        wait(0,GLFW_KEY_R);
        once([=]{
            check(c.outcome==Outcome::Ending,"ending lost");
            check(autoDoor,"workshop door event missing");
            tick();
        });
    }
    bool failed=false;
    void run() {
        ++frame;
        ++age;
        try {
            check(age<8000 && frame<35000,"playtest timeout");
            if (actions.at(index)()) { ++index; age=0; }
            if (index<actions.size()) return;
            std::cout<<"PASS: three chapters, "<<frame<<" rendered frames\n";
        } catch (const std::exception& ex) {
            auto p=e.getPos();
            std::cerr<<"ERROR::step "<<index<<" "<<ex.what()<<" at "<<p.x<<","<<p.y<<","<<p.z
                     <<" focused "<<e.getFocusedObject().value_or("-")<<"\n";
            failed=true;
        }
        glfwSetWindowShouldClose(e.window,true);
    }
};
}
