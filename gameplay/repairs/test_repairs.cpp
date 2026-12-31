#ifdef NDEBUG
#undef NDEBUG // The tests use assertions even in Release builds.
#endif
// Run from the project root, with two optional paths: catalog and repairs.
#include "adapter.h"
#include <cassert>
#include <iostream>
using namespace repairs;
struct Sound : SoundPort {
    int plays{},stops{};
    void play(const std::string&,const std::string&) override {++plays;}
    void stop() override {++stops;}
};
struct Motion : MotionPort {
    std::set<std::string> active;
    void setFault(const std::string& node,bool on) override {
        if(on)active.insert(node);else active.erase(node);
    }
};
Input aim(const Anchor& a) {
    Input i;
    i.zone=a.zone;i.dt=.1f;
    i.eye={a.p.x,a.p.y,a.p.z+1};
    i.forward={0,0,-1};
    return i;
}
int main(int argc,char** argv){
    exploration::ExplorationService inventory(exploration::load_config_file(
        argc>1?argv[1]:"exploration/config/collectibles.json"));
    BasementAnomalySystem game(load(argc>2?argv[2]:"gameplay/repairs/defaults.json"),inventory);
    Controller control;
    Motion motion;
    Sound sound;
    Playback voice;voice.bind(&sound);
    control.bindMotion(&motion);
    game.enterBasement();
    int completed=0,steps=0;
    while(!game.taskComplete()){
        assert(steps++<40);
        if(completed<10)assert(game.state("confession_tape")->status==AnomalyStatus::Locked);
        Input any; any.zone=1;
        const auto next=control.select(game,any);
        assert(next.place);
        Input i=aim(*next.place);
        auto target=control.select(game,i);
        assert(target.aimed);
        auto& s=*target.step;
        auto& d=*target.def;
        const auto before=game.state(d.id)->completedSteps.size();
        const auto same=[&](){assert(game.state(d.id)->completedSteps.size()==before);};
        Input wrong=i;wrong.zone=0;wrong.press=true;wrong.down=true;
        control.update(game,wrong);same();
        wrong=i;wrong.eye.z+=10;wrong.press=true;wrong.down=true;
        control.update(game,wrong);same();
        wrong=i;wrong.forward={0,0,1};wrong.down=true;control.update(game,wrong);same();
        control.update(game,i);
        if(s.action==Type::CollectPart){
            i.down=i.press=true;control.update(game,i);
            assert(!inventory.inventory().contains(d.rewardItemId));
        }else if(s.action==Type::UnlockCode){
            i.digit=7;i.press=true;control.update(game,i);same();
            i.press=false;i.digit=1;control.update(game,i);
            i.digit=-1;i.back=true;control.update(game,i);i.back=false;
            for(char c:s.key){i.digit=c-'0';control.update(game,i);}
            i.digit=-1;i.press=true;control.update(game,i);
        }else{
            i.down=true;control.update(game,i);same();
            i.down=false;control.update(game,i);same();
            control.interrupt();
            i.down=true;
            for(int a=0;a<160;a++)control.update(game,i);
            same();
            i.down=false;control.update(game,i);i.down=true;
            for(int a=0;a<155&&game.state(d.id)->status==AnomalyStatus::Active;a++)control.update(game,i);
        }
        assert(game.state(d.id)->completedSteps.size()==before+1);
        if(game.state(d.id)->status==AnomalyStatus::Resolved){
            assert(inventory.inventory().contains(d.rewardItemId));
            const auto* info=inventory.catalog().find(d.rewardItemId);
            voice.play(*info);assert(!voice.subtitle.empty());
            for(int t=0;t<125;++t)voice.tick(.1f);
            assert(voice.subtitle.empty());
            voice.stop();voice.stop();
            ++completed;
        }
        assert(int(game.resolvedCount())==completed);
    }
    assert(completed==11 && sound.plays==11 && sound.stops==11 && motion.active.empty());
    assert(inventory.progress().clueCollected==11);
    assert(game.attemptEscape(true).succeeded());
    std::cout<<steps<<" steps, 11 distinct memories, all repairs and escape passed\n";
}
