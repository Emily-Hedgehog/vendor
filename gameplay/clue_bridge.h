#pragma once
// This adapter has no dependency on the renderer, scene loader or physics.
// Matrix is a value type supplied by the game. Engine must expose only the
// three methods exercised below. All disk paths are relative to opengltest/.
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <string>
#include <vector>

namespace clues {
struct Entry {
    std::string id, node;
    int pickup{}, zoom{}, normal{}, alternate{}, trigger{}, overrideTransform{};
    std::array<float,16> matrix{}; // column-major
    std::string key(bool alt) const { return "clue_" + id + (alt ? "_alt" : ""); }
    std::string path(bool alt) const { return "resources/clues/" + key(alt) + ".png"; }
};
struct Progress { bool entered, changed, complete; };

// Inspection belongs to this play session and to one clue, not the whole room.
class Inspection {
    std::unordered_set<std::string> seen;
    std::string preview;
    float until = 0.f;
public:
    bool inspected(const std::string& id) const { return seen.count(id) != 0; }
    void begin(const std::string& id, float now) {
        seen.insert(id);
        preview = id;
        until = now + 1.5f;
    }
    void close() { preview.clear(); }
    bool visible(const std::string& id, bool held, float now) {
        if (preview != id || (!held && now >= until)) close();
        return !preview.empty();
    }
};

// A one-off glimpse never changes the story flags used by Bridge::show.
class PickupPreview {
    std::string key_;
    float until_ = 0.f;
public:
    void clear() { key_.clear(); }
    void start(const Entry* entry, float now) {
        clear();
        if (!entry || !entry->pickup || !entry->zoom || !entry->alternate) return;
        key_ = entry->key(true);
        until_ = now + 1.5f;
    }
    template<class Engine>
    bool show(Engine& engine) {
        if (key_.empty()) return false;
        if (engine.getRunTime() >= until_) {
            clear();
            return false;
        }
        // The public image window lasts one frame. Do not close other views.
        engine.changeStateofSubWindow(key_, true);
        return true;
    }
};

// Future surface-material API. A preview image must never be silently treated
// as an engine material. No implementation is enabled in the current game.
struct SurfacePort {
    virtual ~SurfacePort() = default;
    virtual bool attach(const std::string& node, const std::string& asset) = 0;
};
class Bridge {
    std::unordered_map<std::string,Entry> entries;
    std::unordered_map<std::string,std::string> nodes;
    static void check(bool ok) {
        if (!ok) throw std::runtime_error("Invalid clue package. Export the complete package again.");
    }
public:
    static constexpr auto catalog = "resources/clues/catalog.json";
    bool active() const { return !entries.empty(); }
    const Entry* find(const std::string& id) const {
        const auto it=entries.find(id);
        return it==entries.end()?nullptr:&it->second;
    }
    const Entry* atNode(const std::string& node) const {
        const auto it=nodes.find(node);
        return it==nodes.end()?nullptr:find(it->second);
    }
    template<class Props>
    void read(std::istream& file, Props& props) {
        Bridge next;
        Props mapped;
        std::string magic;
        int count=0;
        check(bool(file>>magic>>count) && magic=="CLUES1" && count>0 && count<=128);
        for(int i=0;i<count;i++) {
            Entry e;
            check(bool(file>>e.id>>e.node>>e.pickup>>e.zoom>>e.normal>>e.alternate>>e.trigger>>e.overrideTransform));
            check(e.id.size()<=64 && e.id.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==std::string::npos);
            for(int flag:{e.pickup,e.zoom,e.normal,e.alternate,e.overrideTransform}) check(flag==0 || flag==1);
            check(e.trigger>=0 && e.trigger<=2);
            for(float& value:e.matrix) check(bool(file>>value) && std::isfinite(value) && std::abs(value)<=10000);
            if(e.node!="-") {
                auto p=std::find_if(props.begin(),props.end(),[&](const auto& x){return x.node==e.node;});
                auto updated=typename Props::value_type{};
                if(p!=props.end()) updated=*p;
                else {
                    check(e.node=="BSMT_Prop_Workshop_Toolbox_279");
                    updated.node=e.node;
                    updated.room="地下室";
                    updated.local={0.f,0.f,0.f};
                }
                check(next.nodes.emplace(e.node,e.id).second);
                updated.id=e.id;
                if(e.pickup) mapped.push_back(updated);
            } else check(!e.overrideTransform);
            for(bool alt:{false,true})
                if(alt?e.alternate:e.normal) check(std::filesystem::is_regular_file(e.path(alt)));
            check(next.entries.emplace(e.id,e).second);
        }
        std::string extra;
        check(!(file>>extra));
        const auto* first=next.atNode("PROP_Corridor_Photo_3_147");
        check(first && first->id=="photo_childhood" && first->pickup);
        *this=std::move(next);
        props=std::move(mapped);
    }
    template<class Matrix,class Engine>
    void configure(Engine& engine) const {
        for(const auto& pair:entries) {
            const auto& e=pair.second;
            if(!e.overrideTransform) continue;
            Matrix m{};
            for(int j=0;j<16;j++) m[j/4][j%4]=e.matrix[j];
            engine.setInitialNodeModelMatrix(e.node,m);
        }
    }
    template<class Engine> void start(Engine& engine) const {
        for(const auto& pair:entries) {
            const auto& e=pair.second;
            if(!e.zoom) continue;
            if(e.normal) engine.loadPhotoTexture(e.key(false),e.path(false).c_str());
            if(e.alternate) engine.loadPhotoTexture(e.key(true),e.path(true).c_str());
        }
    }
    template<class Engine>
    bool show(Engine& engine,const Entry* e,Progress p) const {
        if(!e || !e->zoom) return false;
        const bool alt=e->alternate && (e->trigger==0?p.entered:e->trigger==1?p.changed:p.complete);
        if(!alt && !e->normal) return false;
        engine.changeStateofSubWindow(e->key(alt),true);
        return true;
    }
};
} // namespace clues
