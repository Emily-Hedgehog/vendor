#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace haunt {
struct Point { double x, z; };
inline double distance(Point a, Point b) { return std::hypot(a.x-b.x, a.z-b.z); }
inline Point towards(Point a, Point b, double step) {
    double length = distance(a,b);
    if (step >= length) return b;
    return {a.x+(b.x-a.x)*step/length, a.z+(b.z-a.z)*step/length};
}
constexpr double infinity = std::numeric_limits<double>::infinity();
enum Room { Outside, Corridor, Living, Kitchen, Bedroom, Hall, Main, Passage, Store, Shop, Power };
inline Room room(Point p, int chapter) {
    if (!(p.x>0 && p.x<18 && p.z<0 && p.z>-14)) return Outside;
    if (chapter==3) {
        if (p.z > -7) return Main;
        if (p.z >= -8.8) return Passage;
        return p.x < 8.5 ? Store : (p.x < 14 ? Shop : Power);
    }
    if (p.x>=14) return chapter==2 && p.z<=-6 ? Hall : Outside;
    if (p.z>=-8 && p.z<=-6) return p.x<=1.5 ? Outside : Corridor;
    if (p.z>-6) return p.x<9 ? Living : (chapter==2 ? Kitchen : Outside);
    return chapter==2 && p.x<8 ? Bedroom : Outside;
}

// World-space door frame centres in free_abandoned_apartment.glb.
struct Portal { Point at; Room a,b; const char* id; };
inline constexpr Portal portals[] = {
    {{4.2,-6}, Corridor,Living,"ARCH_Door_Living_33"},
    {{10,-6}, Corridor,Kitchen,"ARCH_Door_Kitchen_34"},
    {{7,-8}, Corridor,Bedroom,"ARCH_Door_Bedroom_35"},
    {{14,-7}, Corridor,Hall,"ARCH_Door_HallDoor_38"},
    {{9,-3}, Living,Kitchen,""},
    {{7,-7}, Main,Passage,"BSMT_Door_P1_MainCorridor_231"},
    {{16.5,-7}, Main,Passage,""},
    {{4,-8.8}, Passage,Store,"BSMT_Door_Storage_233"},
    {{11.25,-8.8}, Passage,Shop,"BSMT_Door_Workshop_235"},
    {{16,-8.8}, Passage,Power,"BSMT_Door_Electrical_237"}
};
inline bool allowed(Room r, int chapter) {
    if (chapter==3) return r>=Main;
    return r>=Corridor && r<=(chapter==1 ? Living : Hall);
}
struct Route {
    double length = infinity;
    std::vector<Point> points;
    bool direct = false;
    double walk(Point& p, double budget) const {
        double used=0;
        for (auto q: points) {
            double n=std::min(distance(p,q), budget-used);
            p=towards(p,q,n);
            used+=n;
            if (used>=budget) break;
        }
        return used;
    }
};

// A portal belongs to both neighbouring rooms only while open. Recompute
// visibility against the live scene so a moving door invalidates old routes.
template<class World>
Route route(Point start, Point goal, int chapter, World& world) {
    Room a=room(start,chapter), b=room(goal,chapter);
    if (!a || !b) return {};
    if (a==b && world.clear(start,goal))
        return {distance(start,goal),{goal},true};
    struct Node { Point p; Room r,s; double cost=infinity; int prev=-1; bool done=false; };
    std::vector<Node> nodes{{start,a,a,0},{goal,b,b}};
    for (auto& gate:portals)
        if (allowed(gate.a,chapter) && allowed(gate.b,chapter) &&
            (!*gate.id || world.open(gate.id)))
            nodes.push_back({gate.at,gate.a,gate.b});
    // Alternate bends around interior furniture and the basement boiler.
    for (Point p: std::array<Point,13>{{{3,-7},{8,-7},{12,-7},{4.2,-4.8},
        {7,-3},{7,-9.5},{10,-4.5},{7,-6.2},{7,-7.9},{13,-7.9},
        {16.5,-4},{13,-5.7},{4,-5}}}) {
        Room r=room(p,chapter);
        if (r) nodes.push_back({p,r,r});
    }
    for (;;) {
        int best=-1;
        for (int i=0;i<int(nodes.size());++i)
            if (!nodes[i].done && nodes[i].cost<infinity &&
                (best<0 || nodes[i].cost<nodes[best].cost)) best=i;
        if (best<0) return {};
        if (best==1) break;
        auto& from=nodes[best];
        from.done=true;
        for (auto& to:nodes) {
            if (to.done || (from.r!=to.r && from.r!=to.s && from.s!=to.r && from.s!=to.s)) continue;
            double cost=from.cost+distance(from.p,to.p);
            if (cost<to.cost && world.clear(from.p,to.p)) {
                to.prev=best;
                to.cost=cost;
            }
        }
    }
    Route result;
    result.length=nodes[1].cost;
    for (int i=1;i!=0;i=nodes[i].prev) result.points.push_back(nodes[i].p);
    std::reverse(result.points.begin(),result.points.end());
    result.direct=result.length<=0.65 && world.clear(start,goal);
    return result;
}

inline constexpr Point anchors[3][4] = {
    {{7.5,-7},{8,-1.5},{12,-7},{2,-7}},
    {{4,-11},{7.5,-7},{12,-7},{2,-7}},
    {{16.5,-6.6},{4,-11},{3,-7.9},{7,-5.8}}
};
} // namespace haunt
