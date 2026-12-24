#pragma once
#include <filesystem>
#include <map>
#include <set>
#include <sstream>
#include <algorithm>
#include <limits>
#include <glm/gtx/intersect.hpp>
#include "../../opengltest/include/json.h"

namespace studio {
namespace fs = std::filesystem;
fs::path chooseFile(GLFWwindow* owner, bool save);
void replaceFile(const fs::path& tmp, const fs::path& dest);

struct Values {
    glm::vec3 t{}, r{}, s{1};
    bool operator==(const Values& b) const {return t==b.t && r==b.r && s==b.s;}
};
using Snapshot = std::map<std::string,Values>;
struct Object {
    std::string id, title, group;
    Node* node;
    debug_transform_config* cfg;
    Values read() const {return {cfg->translation,cfg->rotation,cfg->scale};}
    void write(const Values& v) const {cfg->translation=v.t; cfg->rotation=v.r; cfg->scale=v.s;}
};

inline std::string room(const std::string& s) {
    if(s.find("BSMT_")==0) return "地下室";
    for(auto [key,name]:std::map<std::string,std::string>{{"Living","客厅"},{"Kitchen","厨房"},{"Bedroom","卧室"},{"Bath","浴室"},{"Corridor","走廊"},{"Utility","设备间"},{"Hall","楼梯间"}})
        if(s.find(key)!=std::string::npos)return name;
    return "其他";
}
inline std::string displayName(std::string s){
    static const std::map<std::string,std::string> cn={
        {"TV_CRT","老式电视机"},{"TVUnit","电视柜"},{"Sofa","沙发"},{"CoffeeTable","茶几"},{"Rug","地毯"},{"DiningTable","餐桌"},
        {"FloorLamp","落地灯"},{"Chair_1","餐椅 01"},{"Chair_2","餐椅 02"},{"Chair_3","餐椅 03"},{"Chair_West","西侧餐椅"},{"Chair_Fallen","倒地的餐椅"},
        {"Pendant","吊灯"},{"Bookcase","书架"},{"Sideboard","餐边柜"},{"Papers","散落的纸张"},{"Books_Floor","地上的书"},
        {"Nightstand_A","床头柜 A"},{"Nightstand_B","床头柜 B"},{"Bed","床"},{"Dresser","梳妆台"},{"Suitcase","行李箱"},{"Wardrobe","衣柜"},
        {"Door","房门"},{"Chair","椅子"},{"Clock","挂钟"},{"Fridge","冰箱"},{"Table","餐桌"},{"Dishes","餐具"},{"Stove","炉灶"},{"Hood","抽油烟机"},
        {"Basin","洗手台"},{"Toilet","坐便器"},{"Shower","淋浴器"},{"MirrorCabinet","镜柜"},{"Console","玄关柜"},{"CoatHooks","衣帽钩"},
        {"BreakerBox","配电箱"},{"WaterHeater","热水器"},{"Pipes","管道"},{"Shelf","置物架"},{"MopBucket","拖把桶"}};
    if(s.find("ARCH_Door_")==0)return room(s)=="其他"?s.substr(10,s.rfind('_')-10)+" 门":room(s)+"门";
    if(s.rfind('_')!=std::string::npos)s.resize(s.rfind('_'));
    for(auto key:{"_Living_","_Kitchen_","_Bedroom_","_Bathroom_","_Utility_","_Corridor_","_StairHall_","BSMT_"}){
        auto i=s.find(key);if(i!=std::string::npos){s=s.substr(i+strlen(key));break;}
    }
    if(cn.count(s))return cn.at(s);
    std::replace(s.begin(),s.end(),'_',' ');return s;
}
struct Bounds {
    glm::vec3 lo{1e9f},hi{-1e9f};
    void add(glm::vec3 v){lo=glm::min(lo,v);hi=glm::max(hi,v);}
    glm::vec3 center()const{return (lo+hi)*.5f;}
};
class Scene {
public:
    Loader& loader;
    std::vector<Object> objects;
    std::map<std::string,int> ids;
    std::vector<Snapshot> undoStack,redoStack;
    Snapshot saved, before;
    fs::path current;
    int selected=-1;
    std::string status;
    double statusTime=0;
    bool error=false;
    explicit Scene(Loader& l):loader(l){
        // Keep the parent label for cabinets mapped to an editable child mesh.
        std::map<Node*,std::string> alias;
        for(const auto& pair:l.editableNodes())
            if(!alias.count(pair.second)||pair.second->name!=pair.first)alias[pair.second]=pair.first;
        for(const auto& p:l.editableTransforms()){
            auto* node=l.editableNodes().at(p.first);
            auto label=alias.at(node);
            objects.push_back({p.first,displayName(label),room(label),node,p.second.get()});
        }
        std::sort(objects.begin(),objects.end(),[](const Object& a,const Object& b){
            auto rank=[](const Object& o){
                auto i=o.id.rfind('_');return i==std::string::npos?9999:atoi(o.id.c_str()+i+1);
            };
            return rank(a)!=rank(b)?rank(a)<rank(b):a.id<b.id;
        });
        for(int i=0;i<(int)objects.size();i++)ids[objects[i].id]=i;
        select(ids.at("FURN_Living_TV_CRT_91"));
    }
    Object* active(){return selected<0?nullptr:&objects[selected];}
    void select(int i){selected=i;loader.selectedDebugNode=i<0?nullptr:objects[i].node;}
    Snapshot snapshot()const{
        Snapshot result;
        for(auto& o:objects){auto v=o.read();if(!(v==Values{}))result[o.id]=v;}
        return result;
    }
    void apply(const Snapshot& s){
        for(auto& o:objects){auto i=s.find(o.id);o.write(i==s.end()?Values{}:i->second);}
        loader.getGlobalMatrix(loader.rootnode);
    }
    void remember(const Snapshot& old){
        if(old==snapshot())return;
        if(undoStack.size()==100)undoStack.erase(undoStack.begin());
        undoStack.push_back(old);redoStack.clear();
    }
    void undo(bool redo=false){
        auto& src=redo?redoStack:undoStack;auto& dst=redo?undoStack:redoStack;
        if(src.empty())return;
        dst.push_back(snapshot());apply(src.back());src.pop_back();
        note(redo?"已重做":"已撤销");
    }
    void note(std::string s,bool bad=false){status=s;statusTime=glfwGetTime();error=bad;}
    void bounds(const Node& n,Bounds& b)const {
        for(auto i:n.meshIndices){
            const auto& box=loader.geometry()[i].aabb;
            for(int k=0;k<8;k++)b.add(glm::vec3(n.modelMatrix*glm::vec4((k&1)?box.max.x:box.min.x,(k&2)?box.max.y:box.min.y,(k&4)?box.max.z:box.min.z,1)));
        }
        for(auto& child:n.children)bounds(*child,b);
    }
    Bounds box(){Bounds b;bounds(*active()->node,b);if(b.lo.x>b.hi.x)b.add(glm::vec3(active()->node->modelMatrix[3]));return b;}
    // Test rendered triangles in world space so transformed objects remain pickable.
    int pick(glm::vec3 eye,glm::vec3 ray)const{
        float nearest=100;int result=-1;
        auto visit=[&](auto&& self,const Node& n,int parent)->void{
            auto it=ids.find(n.name);if(it!=ids.end())parent=it->second;
            for(auto index:n.meshIndices){
                const auto& m=loader.geometry()[index];
                auto inv=glm::inverse(n.modelMatrix);
                glm::vec3 o=glm::vec3(inv*glm::vec4(eye,1)),d=glm::vec3(inv*glm::vec4(ray,0));
                float a=0,b=nearest;
                for(int k=0;k<3;k++){
                    if(std::abs(d[k])<1e-8f){if(o[k]<m.aabb.min[k]||o[k]>m.aabb.max[k])b=-1;continue;}
                    float q=(m.aabb.min[k]-o[k])/d[k],t=(m.aabb.max[k]-o[k])/d[k];
                    a=std::max(a,std::min(q,t));b=std::min(b,std::max(q,t));
                }
                if(a>b+0.0001f)continue;
                auto v=[&](int k){return m.vertices[m.indices[k]].position;};
                for(int j=0;j+2<(int)m.indices.size();j+=3){
                    float distance;glm::vec2 uv;
                    if(glm::intersectRayTriangle(o,d,v(j),v(j+1),v(j+2),uv,distance)&&distance>.1f&&distance<nearest){
                        nearest=distance;result=parent;
                    }
                }
            }
            for(auto& c:n.children)self(self,*c,parent);
        };
        visit(visit,*loader.rootnode,-1);return result;
    }
    std::string matrixText(){
        auto* o=active();if(!o)return {};
        std::ostringstream out;out<<o->id<<'\n'<<std::setprecision(9);
        for(int c=0;c<4;c++)for(int r=0;r<4;r++)out<<o->node->modelMatrix[c][r]<<(r==3?'\n':' ');
        return out.str();
    }
    void exportMatrix(){
        std::ofstream out("result.txt",std::ios::app);out<<matrixText();out.close();
        if(out)note("已追加到 result.txt");else note("无法写入 result.txt",true);
    }
    static std::string escape(const std::string& s){
        std::string res;for(char c:s){if(c=='"'||c=='\\')res+='\\';res+=c;}return res;
    }
    static std::string encode(const Snapshot& s){
        std::ostringstream out;out<<std::setprecision(9);
        out<<"{\n  \"version\": 1,\n  \"model\": \"free_abandoned_apartment.glb\",\n  \"transforms\": {";
        bool first=true;
        auto vec=[&](const glm::vec3& v){out<<"["<<v.x<<", "<<v.y<<", "<<v.z<<"]";};
        for(auto& [id,v]:s){
            if(!first)out<<",";first=false;
            out<<"\n    \""<<escape(id)<<"\": {\"translation\": ";vec(v.t);
            out<<", \"rotation\": ";vec(v.r);out<<", \"scale\": ";vec(v.s);out<<"}";
        }
        out<<"\n  }\n}\n";return out.str();
    }
    Snapshot decode(const fs::path& file){
        if(fs::file_size(file)>4*1024*1024)throw std::runtime_error("配置文件太大");
        std::ifstream f(file,std::ios::binary);std::ostringstream text;text<<f.rdbuf();
        std::string str=text.str();
        if(str.compare(0,3,"\xef\xbb\xbf")==0)str.erase(0,3);
        auto data=Json::parseText(str);
        if(data["version"].number()!=1||data["model"].string()!="free_abandoned_apartment.glb"||data.object().size()!=3)
            throw std::runtime_error("配置版本或场景不匹配");
        Snapshot s;
        auto vec=[](const Json& j,float lo,float hi){
            if(j.array().size()!=3)throw std::runtime_error("需要三轴坐标");
            glm::vec3 v;
            for(int i=0;i<3;i++){v[i]=j[i].floatValue();if(!std::isfinite(v[i])||v[i]<lo||v[i]>hi)throw std::runtime_error("参数超出范围");}
            return v;
        };
        for(auto& [id,j]:data["transforms"].object()){
            if(!ids.count(id)||j.object().size()!=3)throw std::runtime_error("未知物体或字段");
            Values v{vec(j["translation"],-5,5),vec(j["rotation"],-180,180),vec(j["scale"],.1f,3)};
            if(!(v==Values{}))s[id]=v;
        }
        return s;
    }
    void writeScene(const fs::path& file){
        auto state=snapshot();fs::path tmp=file;tmp+=L".vendor-"+std::to_wstring((long long)(glfwGetTime()*1e6))+L".tmp";
        if(fs::exists(tmp))throw std::runtime_error("冲突");
        try {
            std::ofstream out(tmp,std::ios::binary);
            out<<encode(state);out.close();
            if(!out||!(decode(tmp)==state))throw std::runtime_error("写入失败");
            replaceFile(tmp,file);
        }catch(...){std::error_code ec;fs::remove(tmp,ec);throw;}
        saved=state;current=file;note("场景配置已保存");
    }
    void readScene(const fs::path& file){
        auto state=decode(file);auto prev=snapshot();apply(state);remember(prev);
        saved=state;current=file;note("已载入场景配置");
    }
};
} // namespace studio

