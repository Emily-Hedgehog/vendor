#pragma once

#include "direction/mission.h"
#include "exploration/exploration_system.h"
#include <gameEngine.h>
#include <cmath>
#include <limits>
#include <vector>
#include <algorithm>
#include <unordered_map>

namespace mission_scene {
struct Prop {
    std::string node, id, room;
    glm::vec3 local;
};

// Mesh-local aiming points. Several paper piles are spread across a room,
// leaving the transform origin in empty space between sheets.
inline std::vector<Prop> props = {
    {"PROP_Corridor_Photo_3_147", "photo_childhood", "走廊", {0,.19f,0}},
    {"PROP_Corridor_Photo_2_146", "photo_school_gate", "走廊", {0,.19f,0}},
    {"PROP_Corridor_Photo_1_145", "photo_old_house", "走廊", {0,.19f,0}},
    {"PROP_Corridor_Papers_148", "paper_drawing", "走廊", {4.94f,-.001f,-.06f}},
    {"PROP_Living_Papers_156", "paper_letter_home", "客厅", {.098f,.001f,-.947f}},
    {"PROP_Living_Books_Floor_157", "book_picture_book", "客厅", {.06f,.04f,0}},
    {"PROP_Living_Photo_A_152", "photo_family_dinner", "客厅", {0,.1f,0}},
    {"PROP_Bedroom_Papers_165", "book_father_diary", "卧室", {1.62f,.001f,.64f}},
    {"PROP_Bedroom_Photo_A_161", "paper_report_card", "卧室", {0,.1f,0}},
    {"PROP_Bedroom_LoosePhotos_164", "paper_movie_ticket", "卧室", {1.45f,.001f,-1.3f}},
    {"PROP_Kitchen_Papers_158", "book_recipe", "厨房", {.60f,.374f,.39f}},
    {"PROP_StairHall_Papers_167", "book_textbook", "楼梯厅", {.328f,-.001f,-1.735f}},
};

class Locations {
    std::unordered_map<std::string, glm::vec3> points;
public:
    void load(gameEngine& engine)
    {
        points.clear();
        for (const auto& [body, entry] : engine.loader->phymachine.DynamicMap)
            for (const auto& prop : props)
                if (entry.first == prop.node && entry.second)
                    points[prop.id] = glm::vec3(*entry.second * glm::vec4(prop.local, 1.f));
    }

    // Prefer missing mandatory items, then the nearest remaining material.
    const Prop* select(direction::MissionState& s, const exploration::ExplorationService& service,
                const exploration::ProgressSummary& p, glm::vec3 eye) const
    {
        for (const auto& id : p.missingRequiredItems) {
            if (!s.missing.empty()) s.missing += "、";
            const auto* item = service.catalog().find(id);
            s.missing += item ? item->name : id;
        }
        const Prop* selected = nullptr;
        float best = std::numeric_limits<float>::infinity();
        for (const auto& prop : props) {
            const auto it = points.find(prop.id);
            const auto* item = service.catalog().find(prop.id);
            if (!item || it == points.end() || service.inventory().contains(prop.id)) continue;
            const auto& missing = p.missingRequiredItems;
            if (!missing.empty() && std::find(missing.begin(), missing.end(), prop.id) == missing.end())
                continue;
            const auto& pos = it->second;
            const float distance = glm::distance(pos, eye);
            if (distance >= best) continue;
            best = distance;
            selected = &prop;
            s.item = direction::Target{item->name, prop.room, {pos.x,pos.y,pos.z}};
        }
        return selected;
    }

    // Check the same collision bodies used by getFocusedObject, including
    // the sheet offset and the custom transform on the childhood photo.
    void verify(gameEngine& engine, const exploration::ExplorationService& service) const
    {
        auto& physics = engine.loader->phymachine;
        if (points.size() != service.progress().growthTotal)
            std::cerr << "ERROR::Incomplete growth material mapping\n";
        for (const auto& prop : props) {
            if (!points.count(prop.id) || !service.catalog().find(prop.id)) {
                std::cerr << "ERROR::Missing objective " << prop.node << '\n';
                continue;
            }
            const auto pos = points.at(prop.id);
            bool found = false;
            for (int i = 0; i < 16 && !found; ++i) {
                const float a = i * .392699f;
                glm::vec3 from{pos.x + std::cos(a), 1.3f, pos.z + std::sin(a)};
                auto ray = pos - from;
                JPH::RayCastResult hit;
                if (!physics.ray_cast(from, ray, 10.f, hit)) continue;
                const auto body = physics.DynamicMap.find(hit.mBodyID);
                found = body != physics.DynamicMap.end() && body->second.first == prop.node;
            }
            if (!found) std::cerr << "ERROR::Unreachable objective " << prop.node
                                  << " at " << pos.x << "," << pos.y << "," << pos.z << '\n';
        }
    }
};
}
