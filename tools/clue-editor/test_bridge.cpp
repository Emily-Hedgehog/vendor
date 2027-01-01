#ifdef NDEBUG
#undef NDEBUG // The tests use assertions even in Release builds.
#endif
// Build with a C++17 compiler. Only the gameEngine facade is represented.
#include "../../gameplay/clue_bridge.h"
#include <cassert>
#include <sstream>
struct Prop {
    std::string node,id,room;
    std::array<float,3> local;
};
using Matrix=std::array<std::array<float,4>,4>;
struct TestEngine {
    std::string key;
    float time = 0.f;
    float getRunTime() const { return time; }
    Matrix matrix;
    std::vector<std::string> images;
    void loadPhotoTexture(const std::string& k,const char*) {images.push_back(k);}
    void changeStateofSubWindow(const std::string& k,bool visible) {assert(visible);key=k;}
    void setInitialNodeModelMatrix(const std::string&,Matrix m) {matrix=m;}
};
int main(){
    TestEngine engine;
    clues::Bridge bridge;
    std::vector<Prop> props{{"PROP_Corridor_Photo_3_147","photo_childhood","corridor",{}}};
    std::istringstream config("CLUES1 1\nphoto_childhood PROP_Corridor_Photo_3_147 1 1 0 0 1 1 "
                              "1 0 0 0 0 1 0 0 0 0 1 0 6.54 2 -7 1");
    bridge.read(config,props);
    bridge.configure<Matrix>(engine);
    assert(engine.matrix[3][0]==6.54f);
    auto entry=*bridge.atNode(props[0].node);
    assert(!bridge.show(engine,&entry,{true,true,true}));
    clues::Inspection inspection;
    assert(!inspection.inspected(entry.id));
    const auto allowedBeforeI = inspection.inspected(entry.id);
    inspection.begin(entry.id, 1.f);
    assert(!allowedBeforeI && inspection.inspected(entry.id));
    assert(!inspection.inspected("book_recipe"));
    assert(inspection.visible(entry.id, false, 2.49f));
    assert(!inspection.visible(entry.id, false, 2.5f));
    assert(inspection.inspected(entry.id));
    inspection.begin(entry.id, 3.f);
    assert(inspection.visible(entry.id, true, 6.f));
    assert(!inspection.visible("book_recipe", true, 6.f));
    assert(!inspection.inspected("book_recipe"));
    inspection.begin("book_recipe", 7.f);
    inspection.close();
    assert(!inspection.visible("book_recipe", true, 7.1f));
    assert(inspection.inspected(entry.id) && inspection.inspected("book_recipe"));
    assert(!clues::Inspection{}.inspected(entry.id));

    clues::PickupPreview preview;
    preview.start(nullptr, engine.time);
    assert(!preview.show(engine));
    entry.normal=1;
    preview.start(&entry, engine.time);
    assert(!preview.show(engine));
    entry.normal=entry.alternate=1;
    for(int trigger=0;trigger<3;trigger++){
        entry.trigger=trigger;
        engine.time=10.f;
        preview.start(&entry, engine.time);
        assert(preview.show(engine) && engine.key==entry.key(true));
        engine.time=11.49f;
        assert(preview.show(engine) && engine.key==entry.key(true));
        engine.time=11.5f;
        assert(!preview.show(engine));
        preview.start(&entry,engine.time);
        preview.clear();
        assert(!preview.show(engine));
        for(int mask=0;mask<8;mask++){
            const clues::Progress p{bool(mask&1),bool(mask&2),bool(mask&4)};
            assert(bridge.show(engine,&entry,p));
            assert(engine.key==entry.key(bool(mask&(1<<trigger))));
        }
    }
    entry.pickup=0;
    preview.start(&entry,engine.time);
    assert(!preview.show(engine));
    entry.pickup=1;
    entry.zoom=0;
    preview.start(&entry,engine.time);
    assert(!preview.show(engine));
    assert(!bridge.show(engine,&entry,{true,true,true}));
    std::istringstream broken("CLUES1 1\nbad");
    try { bridge.read(broken, props); assert(false); } catch(const std::runtime_error&) {}
    assert(bridge.atNode(props[0].node));
}
