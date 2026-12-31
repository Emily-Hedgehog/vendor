#pragma once
#include "json.h"
#include "exploration/exploration_system.h"
#include "basement/anomaly_system.h"

namespace story {
inline std::string quotedId(const std::string& id) {
    if(id.empty() || id.size()>64 || id.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::string::npos)
        throw std::runtime_error("Invalid story ID");
    return "\"" + id + "\"";
}
inline std::string snapshot(const exploration::ExplorationService& items,
                            const basement::BasementAnomalySystem& room) {
    std::string growth, memories, steps;
    for(const auto& item:items.inventory().entries()) {
        auto& list=item.group==exploration::ItemGroup::GrowthMaterial ? growth : memories;
        if(!list.empty()) list+=',';
        list+=quotedId(item.itemId);
    }
    for(const auto& def:room.config().anomalies) {
        const auto count=room.state(def.id)->completedSteps.size();
        if(count) {
            if(!steps.empty()) steps+=',';
            steps+=quotedId(def.id)+":"+std::to_string(count);
        }
    }
    return std::string("{\"chapter\":")+(room.entered()?"2":"1")+
        ",\"growth\":["+growth+"],\"memories\":["+memories+"],\"steps\":{"+steps+"}}";
}

// Rebuild progress through the same inventory and puzzle rules as ordinary play.
// A fresh scene owns the services. A failed restore discards that scene.
inline void restore(const std::string& raw, exploration::ExplorationService& items,
                    basement::BasementAnomalySystem& room) {
    const auto saved=Json::parseText(raw);
    const auto require=[](bool pass){ if(!pass) throw std::runtime_error("Incompatible story save"); };
    for(const auto& id:saved["growth"].array()) {
        exploration::InteractionCandidate choice;
        choice.itemId=id.string();
        choice.interactableId="restore:"+choice.itemId;
        require(items.pickUp(choice).succeeded());
    }
    const auto chapter=saved["chapter"].number();
    require(chapter==1 || chapter==2);
    if(chapter==2) {
        require(items.progress().basementUnlocked);
        room.enterBasement();
    }
    const auto& steps=saved["steps"].object();
    require(chapter==2 || steps.empty());
    for(const auto& [id,count]:steps) {
        auto def=room.definition(id);
        require(def && count.number()>=1 && count.number()<=def->steps.size());
    }
    // A configured prerequisite may appear later in the file than its dependent.
    for(size_t pass=0;pass<steps.size();++pass) {
        for(const auto& [id,count]:steps) {
            auto state=room.state(id);
            if(state->status!=basement::AnomalyStatus::Active) continue;
            const auto& definition=*room.definition(id);
            for(size_t i=state->completedSteps.size();i<count.number();++i) {
                const auto& step=definition.steps.at(i);
                require(room.perform({id,step.action,step.key,step.value}).progressed());
            }
        }
    }
    for(const auto& [id,count]:steps) require(room.state(id)->completedSteps.size()==count.number());
    for(const auto& id:saved["memories"].array()) require(items.inventory().contains(id.string()));
    require(items.inventory().entries().size()==saved["growth"].array().size()+saved["memories"].array().size());
    items.drainEvents();
    room.drainEvents();
}
}
