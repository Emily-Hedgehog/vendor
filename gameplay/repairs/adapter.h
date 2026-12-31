#pragma once
#include "controller.h"
#include <fstream>
#include <iostream>
#include <filesystem>
namespace repairs {
// Only high-level public queries. The host converts room and key constants.
template<class Engine>
Input sample(Engine& engine,int zone,int actionKey,int eraseKey,int firstDigit,int keypad){
    const auto eye=engine.getCameraPosition();
    const auto forward=engine.getCameraForward();
    Input i;
    i.eye={eye.x,eye.y,eye.z};i.forward={forward.x,forward.y,forward.z};
    i.zone=zone;i.dt=engine.getDeltaTime();
    i.down=engine.getKeyPressed(actionKey);i.press=engine.getKeyPressedThisMoment(actionKey);
    i.back=engine.getKeyPressedThisMoment(eraseKey);
    for(int n=0;n<=9;n++)
        if(engine.getKeyPressedThisMoment(firstDigit+n)||engine.getKeyPressedThisMoment(keypad+n))i.digit=n;
    return i;
}
// File-based notification for a separately enabled editor preview. The game
// never opens an audio device or invokes the editor. IDs only, no user data.
class Playback {
    SoundPort* native=nullptr;
    unsigned serial=0;
    float remaining=0;
    bool linked=false, playbackRequested=false;
    void emit(const std::string& id){
        if(!linked)return;
        std::ofstream out("repair-events.txt",std::ios::trunc);
        if(out) out<<"REPAIR1 "<<++serial<<" "<<id<<"\n";
    }
public:
    std::string subtitle;
    void bind(SoundPort* output){native=output;}
    void enablePreview(){linked=true;emit("stop");}
    void tick(float dt){
        remaining-=std::clamp(dt,0.f,.15f);
        if(remaining<=0)subtitle.clear();
    }
    void stop(){
        // Some WAVs outlast their 12-second subtitle. Pause must still stop them.
        if(playbackRequested){if(native)native->stop();emit("stop");}
        playbackRequested=false;
        remaining=0;subtitle.clear();
    }
    void play(const exploration::ItemDefinition& item){
        if(item.category!=exploration::ItemCategory::MemoryClue)return;
        playbackRequested=true;
        remaining=12;subtitle="「"+item.name+"」  "+item.viewText;
        if(native) native->play(item.id,item.audioCue);
        else emit(item.id);
    }
};
} // namespace repairs
