#pragma once
// Pure chapter logic. The adapter supplies a snapshot of public gameEngine queries.
#include "basement/anomaly_system.h"
#include <cmath>
#include <algorithm>
#include <set>
#include <string>
#include <stdexcept>

namespace repairs {
using namespace basement;
using Type = PuzzleActionType;
constexpr const char* defaults="../gameplay/repairs/defaults.json";
constexpr const char* custom="resources/clues/repairs.json";
struct Point {float x{},y{},z{};};
struct Anchor {const char *node,*label,*room; int zone; Point p;};
inline constexpr Anchor anchors[]={
#include "targets.inc"
};
inline const Anchor* locate(const std::string& name){
    for(const auto& a:anchors) if(name==a.node) return &a;
    return nullptr;
}
struct Input {
    Point eye,forward;
    int zone=0; // 1 hall, 2 workshop, 3 storage, 4 electrical, 5 corridor
    float dt=0;
    bool press=false,down=false,back=false;
    int digit=-1;
};
struct MotionPort {
    virtual ~MotionPort()=default;
    virtual void setFault(const std::string& node,bool active)=0;
};
struct SoundPort {
    virtual ~SoundPort()=default;
    virtual void play(const std::string& rewardId,const std::string& cue)=0;
    virtual void stop()=0;
};
inline BasementConfig load(const char* file){
    auto config=load_basement_config_file(file);
    const auto valid=[](bool ok){if(!ok)throw std::runtime_error("Invalid chapter 2 repair configuration");};
    std::set<std::string> targets,ids,done;
    valid(config.anomalies.size()==11 && config.taskRequiredAnomalies.size()==11);
    for(const auto& d:config.anomalies){
        valid(ids.insert(d.id).second && (d.steps.size()==1 || d.steps.size()==2));
        const auto& s=d.steps.back();
        valid(locate(s.id) && targets.insert(s.id).second);
        if(d.steps.size()==2){
            const auto& first=d.steps.front();
            valid(locate(first.id) && first.action==Type::CollectPart && s.action==Type::InstallPart &&
                  first.id!=s.id && first.key==s.key && s.prerequisites==std::vector<std::string>{first.id});
        }else valid(s.action==Type::UnlockCode || s.action==Type::PlaceObject);
        if(s.action==Type::UnlockCode)
            valid(s.key.size()>=2 && s.key.size()<=8 && s.key.find_first_not_of("0123456789")==std::string::npos);
        else valid(s.value>=.5 && s.value<=15);
        if(d.id=="confession_tape"){
            const auto& need=d.trigger.requiredCompleted;
            valid(std::set<std::string>(need.begin(),need.end()).size()==10 && d.rewardItemId=="sound_confession_tape");
        }
    }
    valid(ids.count("confession_tape"));
    for(size_t pass=0;pass<ids.size();pass++){
        for(const auto& d:config.anomalies){
            const auto& req=d.trigger.requiredCompleted;
            if(done.size()>=d.trigger.minimumResolvedAnomalies &&
              std::all_of(req.begin(),req.end(),[&](const auto& x){return done.count(x)!=0;})) done.insert(d.id);
        }
    }
    valid(done==ids);
    return config;
}
struct Target {
    const AnomalyDefinition* def=nullptr;
    const PuzzleStepDefinition* step=nullptr;
    const Anchor* place=nullptr;
    float distance=0;
    bool aimed=false;
};
struct Display {
    std::string detail,help,action,notice;
    const Anchor* place=nullptr;
    float distance=0;
};
class Controller {
    std::string token, digits;
    float elapsed=0;
    bool waitRelease=false;
    MotionPort* motion=nullptr;
    std::set<std::string> activeEffects;
public:
    Display ui;
    void bindMotion(MotionPort* output){motion=output;}
    void interrupt(){token.clear();digits.clear();elapsed=0;waitRelease=true;ui={};}
    // No raycast or access to physical objects. Use the nearest eligible
    // anchor in the view cone, otherwise guide the player to the next one.
    Target select(const BasementAnomalySystem& system,const Input& input) const {
        Target best;
        float rank=-1.e9f;
        for(const auto& d:system.config().anomalies){
            const auto* state=system.state(d.id);
            if(!state || state->status!=AnomalyStatus::Active)continue;
            const auto index=std::min(state->completedSteps.size(),d.steps.size()-1);
            const auto& s=d.steps[index];
            auto* a=locate(s.id);
            if(!a)continue;
            const auto v=input.forward;
            const float x=a->p.x-input.eye.x, y=a->p.y-input.eye.y, z=a->p.z-input.eye.z;
            const float dist=std::sqrt(x*x+y*y+z*z);
            const float cosine=(x*v.x+y*v.y+z*v.z)/std::max(.001f,dist);
            const bool here=input.zone==a->zone;
            const bool aimed=here && dist<=3.2f && cosine>=.9063f;
            const float score=aimed?100.f+cosine*10.f-dist*.05f:(here?40.f:0.f)-dist;
            if(score>rank){rank=score;best={&d,&s,a,dist,aimed};}
        }
        return best;
    }
    void update(BasementAnomalySystem& system,const Input& input){
        ui={};
        if(!input.zone || !system.entered() || system.taskComplete()){interrupt();return;}
        if(motion)for(const auto& d:system.config().anomalies){
            const auto& node=d.steps.back().id;
            const bool active=system.state(d.id)->status==AnomalyStatus::Active;
            if(active && activeEffects.insert(node).second)motion->setFault(node,true);
            if(!active && activeEffects.erase(node))motion->setFault(node,false);
        }
        if(!input.down) waitRelease=false;
        const auto target=select(system,input);
        if(!target.def){interrupt();return;}
        const auto& d=*target.def;
        const auto& s=*target.step;
        const auto& a=*target.place;
        const auto key=d.id+"/"+s.id;
        if(!target.aimed || key!=token){digits.clear();elapsed=0;token=key;}
        ui.place=&a;
        ui.distance=target.distance;
        ui.detail=std::string(a.room)+" · "+a.label+"  /  "+d.description;
        ui.help=s.hint;
        if(!target.aimed){
            if(input.press)ui.notice="靠近标记的物品，准星对准它再操作。";
            return;
        }
        bool submit=false;
        auto payload=s.key;
        const bool retry=system.state(d.id)->completedSteps.size()==d.steps.size();
        if(retry){
            ui.action="[T] 重新收录声音";
            submit=input.press;
        }else if(s.action==Type::CollectPart){
            ui.action="[T] 取走"+s.key;
            submit=input.press;
        }else if(s.action==Type::UnlockCode){
            if(input.back && !digits.empty())digits.pop_back();
            if(input.digit>=0 && input.digit<=9 && digits.size()<8)digits+=char('0'+input.digit);
            ui.action="密码  "+(digits.empty()?std::string("_"):digits)+"   [T] 确认";
            ui.help+="  数字键输入，退格键删除。";
            submit=input.press;
            payload=digits;
        }else{
            if(input.down && !waitRelease)elapsed+=std::clamp(input.dt,0.f,.15f);
            else elapsed=0;
            const int percent=std::min(100,int(elapsed*100/s.value));
            ui.action=std::string("按住 [T] ")+(s.action==Type::InstallPart?"安装"+s.key:"修复")+"  "+std::to_string(percent)+"%";
            submit=elapsed+.00001f>=s.value;
        }
        if(!submit)return;
        const auto result=retry?system.retryReward(d.id):system.perform({d.id,s.action,payload,0.});
        elapsed=0;digits.clear();waitRelease=true;
        if(result.resolved()){
            ui.action.clear();ui.notice=d.name+"已修复，声音已收录";
            if(motion && activeEffects.erase(a.node))motion->setFault(a.node,false);
        }else if(result.progressed()) ui.notice="已找到"+s.key+"，返回"+d.name+"安装。";
        else if(result.status==ActionStatus::WrongAction)ui.notice="密码不对，请再检查物品。";
        else ui.notice=result.message;
    }
};
} // namespace repairs
