#pragma once
#include "editor_scene.h"
namespace studio {
using V=ImVec2;
using Col=ImU32;
using std::string;
using std::to_string;
namespace I=ImGui;
inline float u=1;
inline ImFont *regular=nullptr,*semibold=nullptr,*mono=nullptr;
constexpr Col rgb(int c,int a=255){return IM_COL32((c>>16)&255,(c>>8)&255,c&255,a);}
constexpr Col bg=rgb(0x15181e),bar=rgb(0x191d24),panel=rgb(0x1d222a),line=rgb(0x323942),
    ink=rgb(0xf0f3fa),muted=rgb(0xa8b4c4),dim=rgb(0x8190a4),field=rgb(0x12171e),edge=rgb(0x37404c),
    mint=rgb(0x60e2c3),deep=rgb(0x10332f),sea=rgb(0x20413f),hover=rgb(0x2c343f),
    axis[3]={rgb(0xff7e87),rgb(0x89df99),rgb(0x78aeff)};
inline V pt(float x,float y){return {roundf(x*u),roundf(y*u)};}
inline ImDrawList* dl(){return I::GetWindowDrawList();}
inline void rect(float x,float y,float w,float h,Col c,float rad=0){dl()->AddRectFilled(pt(x,y),pt(x+w,y+h),c,rad*u);}
inline void stroke(float x,float y,float w,float h,Col c,float rad=5){dl()->AddRect(pt(x,y),pt(x+w,y+h),c,rad*u,u);}
inline void seg(float x,float y,float xx,float yy,Col c,float thick=1){dl()->AddLine(pt(x,y),pt(xx,yy),c,thick*u);}
inline void dot(float x,float y,float r,Col c){dl()->AddCircleFilled(pt(x,y),r*u,c,24);}
inline float tw(const string& s,float size,ImFont* f=nullptr){return (f?f:regular)->CalcTextSizeA(roundf(size*u),FLT_MAX,0,s.c_str()).x/u;}
inline void txt(float x,float y,const string& s,Col c=ink,float size=16,ImFont* f=nullptr,float align=0){
    if(align)x-=align*tw(s,size,f);
    dl()->AddText(f?f:regular,roundf(size*u),pt(x,y-size*.51f),c,s.c_str());
}
inline void at(float x,float y){I::SetCursorScreenPos(pt(x,y));}
inline void hint(const char* s){if(I::IsItemHovered(ImGuiHoveredFlags_DelayNormal))I::SetTooltip("%s",s);}
enum Icon {Cube,Folder,Search,Open,Save,Reset,Undo,Redo,Move,Rotate,Scale,Focus,Home,Copy,Export,Layers,Sliders,Grid,Eye,Close,Sun,Target,Light,Door,Link,Screen,Down,Right,More};
inline void icon(Icon type,float x,float y,Col c,float size=18){
    auto p=[&](float a,float b){return V((x+a*size/20)*u,(y+b*size/20)*u);};
    float th=std::max(1.f,size*.085f*u);
    auto l=[&](float a,float b,float d,float e){dl()->AddLine(p(a,b),p(d,e),c,th);};
    auto box=[&](float a,float b,float d,float e){dl()->AddRect(p(a,b),p(d,e),c,1.7f*u,th);};
    auto cir=[&](float a,float b,float r){dl()->AddCircle(p(a,b),r*u*size/20,c,20,th);};
    switch(type){
    case Cube:case Layers:
        l(0,-8,-7,-4);l(-7,-4,0,0);l(0,0,7,-4);l(7,-4,0,-8);
        if(type==Cube){l(-7,-4,-7,4);l(7,-4,7,4);l(0,0,0,8);}
        else{l(-7,0,0,4);l(0,4,7,0);}
        l(-7,4,0,8);l(0,8,7,4);break;
    case Folder:case Open:l(-8,-5,-2,-5);l(-2,-5,0,-3);l(0,-3,8,-3);l(8,-3,8,6);l(8,6,-8,6);l(-8,6,-8,-5);if(type==Open)l(-8,0,8,0);break;
    case Search:cir(-2,-2,5);l(2,2,7,7);break;
    case Save:box(-7,-7,7,7);box(-4,1,4,7);l(-3,-7,-3,-3);l(-3,-3,3,-3);l(3,-3,3,-7);break;
    case Undo:case Redo:case Reset:case Rotate:{
        float s=type==Redo?-1.f:1.f;
        if(type==Undo||type==Redo){l(-8*s,-2,1*s,-2);l(-8*s,-2,-4*s,-6);l(-8*s,-2,-4*s,2);dl()->AddBezierCubic(p(1*s,-2),p(8*s,-2),p(8*s,6),p(4*s,6),c,th);}
        else {dl()->PathArcTo(p(0,0),6*size*u/20,-2.42f,2.75f,28);dl()->PathStroke(c,th);l(-5,-8,-5,-3);l(-5,-3,0,-3);}break;}
    case Move:l(-8,0,8,0);l(0,-8,0,8);for(int z:{-1,1}){l(8*z,0,5*z,3);l(8*z,0,5*z,-3);l(0,8*z,3,5*z);l(0,8*z,-3,5*z);}break;
    case Scale:box(-7,1,-1,7);l(-1,1,7,-7);l(1,-7,7,-7);l(7,-7,7,-1);break;
    case Focus:for(int a:{-1,1})for(int b:{-1,1}){l(7*a,7*b,7*a,3*b);l(7*a,7*b,3*a,7*b);}cir(0,0,2);break;
    case Home:l(-8,0,0,-7);l(0,-7,8,0);l(-6,-1,-6,7);l(-6,7,6,7);l(6,7,6,-1);break;
    case Copy:box(-3,-3,7,7);l(-7,3,-7,-7);l(-7,-7,3,-7);break;
    case Export:l(0,-8,0,3);l(-4,-1,0,3);l(0,3,4,-1);l(-7,2,-7,7);l(-7,7,7,7);l(7,7,7,2);break;
    case Sliders:for(int a:{-1,1}){l(-8,4*a,3*a-2,4*a);cir(3*a,4*a,2);l(3*a+2,4*a,8,4*a);}break;
    case Grid:for(int a:{-6,0,6}){l(a,-6,a,6);l(-6,a,6,a);}break;
    case Close:l(-5,-5,5,5);l(-5,5,5,-5);break;
    case Sun:case Light:cir(0,-1,4);if(type==Light){l(-3,5,3,5);l(-2,8,2,8);}else for(int k=0;k<8;++k){float a=k*.7854f;l(6*cosf(a),6*sinf(a)-1,8*cosf(a),8*sinf(a)-1);}break;
    case Screen:box(-8,-6,8,5);l(-4,8,4,8);break;
    case Door:box(-6,-8,6,8);l(2,0,4,0);break;
    case Link:cir(-4,0,4);cir(4,0,4);l(-4,0,4,0);break;
    case Down:l(-4,-2,0,2);l(0,2,4,-2);break;
    case Right:l(-2,-4,2,0);l(2,0,-2,4);break;
    default:cir(0,0,7);cir(0,0,2);break;
    }
}
inline bool btn(const char* id,float x,float y,float w,float h,Icon ic,const char* label="",int kind=0,const char* tip=nullptr,bool enabled=true){
    at(x,y);I::BeginDisabled(!enabled);bool pressed=I::InvisibleButton(id,pt(w,h));bool hot=I::IsItemHovered();
    Col color=!enabled?rgb(0x586572):kind==2?deep:kind==3?mint:hot||kind?ink:muted;
    if(hot)I::SetMouseCursor(ImGuiMouseCursor_Hand);
    if(kind||hot)rect(x,y,w,h,kind==2?(hot?rgb(0x89efd6):mint):kind==3?sea:hot?hover:rgb(0x272e37),6);
    if(kind==1)stroke(x,y,w,h,hot?dim:edge,6);
    float cx=x+w/2,cy=y+h/2;
    if(*label){float left=cx-(tw(label,16)+25)/2;icon(ic,left+9,cy,color,18);txt(left+25,cy,label,color,16);}
    else icon(ic,cx,cy,color,19);
    if(tip)hint(tip);
    I::EndDisabled();return pressed;
}
inline bool has(const string& s,const string& q){return s.find(q)!=string::npos;}
inline string lower(string s){for(char& c:s)if(c>='A'&&c<='Z')c+='a'-'A';return s;}
inline string num(float n){char buf[48];snprintf(buf,sizeof(buf),"%.3f",std::abs(n)<.0005f?0.f:n);return buf;}

struct UI {
    Scene& scene;
    GLFWwindow* window;
    float W=0,H=0,L=249,R=356,X=0,Y=112,B=0,VW=0,VH=0;
    char search[160]{};
    std::set<string> expanded{"客厅"};
    int tool=0,drag=-1;
    bool linked=false,reveal=false,closing=false;
    V dragStart{},direction{};
    float perPixel=0;
    Values prior;
    const char* operation[3]={"平移","旋转","缩放"};
    const char* labels[3]={"X","Y","Z"};
    const Icon modes[3]={Move,Rotate,Scale};
    UI(Scene& s,GLFWwindow* w):scene(s),window(w){}
    void layout(){
        V size=I::GetIO().DisplaySize;
        u=std::clamp(std::min(size.x/1430.f,size.y/860.f),.73f,1.65f);
        W=size.x/u;H=size.y/u;X=W-R;B=H-34;VW=X-L;VH=B-Y;
        scene.loader.viewportAspect=VW/VH;
    }
    void home(){camera=Camera({4.2f,2.25f,-1.f},{0,1,0},-65.f,-15.f);}
    void focus(){
        if(!scene.active())return;
        auto b=scene.box();float radius=std::max(.25f,glm::length(b.hi-b.lo)*.5f);
        camera.Position=b.center()-camera.Front*std::min(6.f,radius*2.2f/std::min(1.f,scene.loader.viewportAspect));
        camera.Zoom=45;
    }
    void save(bool as){
        try{
            auto file=(as||scene.current.empty())?chooseFile(window,true):scene.current;
            if(!file.empty())scene.writeScene(file);
        }catch(...){scene.note("保存失败，请检查文件路径及写入权限",true);}
    }
    void load(){
        try{auto path=chooseFile(window,false);if(!path.empty())scene.readScene(path);}
        catch(...){scene.note("载入失败，请检查场景、物体名称和参数范围",true);}
    }
    void top(){
        rect(0,0,W,64,bar);seg(0,63,W,63,line);
        icon(Cube,32,32,mint,32);txt(56,31,"VENDOR",ink,21,semibold);
        seg(162,21,162,43,edge);txt(184,31,"场景调试器",ink,18,semibold);
        txt(299,31,"/",dim,18);txt(322,31,"废弃公寓",muted,17);
        if(btn("undo",W-416,13,38,38,Undo,"",0,"撤销  Ctrl+Z",!scene.undoStack.empty()))scene.undo();
        if(btn("redo",W-374,13,38,38,Redo,"",0,"重做  Ctrl+Y",!scene.redoStack.empty()))scene.undo(true);
        seg(W-322,21,W-322,43,edge);
        if(btn("load",W-302,13,128,38,Open,"载入 JSON",1,"打开变换配置  Ctrl+O"))load();
        if(btn("save",W-162,13,142,38,Save,"保存 JSON",2,"保存  Ctrl+S    另存为  Ctrl+Shift+S"))save(I::GetIO().KeyShift);
    }
    void tree(){
        rect(0,64,L,B-64,panel);icon(Layers,25,88,mint,20);txt(46,88,"场景层级",ink,17,semibold);
        txt(L-19,88,to_string(scene.objects.size()),dim,15,mono,1);
        seg(0,111,L,111,line);seg(L-1,64,L-1,B,line);
        rect(14,127,L-28,36,field,6);stroke(14,127,L-28,36,edge,6);icon(Search,31,145,dim);
        at(45,130);I::PushStyleColor(ImGuiCol_FrameBg,IM_COL32(0,0,0,0));I::SetNextItemWidth((L-89)*u);
        I::PushStyleVar(ImGuiStyleVar_FramePadding,pt(2,6));I::InputTextWithHint("##filter","搜索物体或 ID",search,sizeof(search));
        I::PopStyleVar();I::PopStyleColor();
        if(search[0]&&btn("clear",L-44,131,26,27,Close))search[0]=0;
        auto query=lower(search);
        at(1,176);I::BeginChild("objects",pt(L-2,B-177),0,ImGuiWindowFlags_NoBackground);
        float y=176-I::GetScrollY()/u;int count=0;
        for(string group:{"客厅","厨房","卧室","浴室","走廊","楼梯间","设备间","地下室","其他"}){
            std::vector<int> rows;
            for(int i=0;i<(int)scene.objects.size();i++){auto& o=scene.objects[i];
                if(o.group==group&&(query.empty()||has(lower(o.id+o.title+o.group),query)))rows.push_back(i);}
            if(rows.empty())continue;
            count+=int(rows.size());
            bool open=expanded.count(group)||!query.empty();float mid=y+18;
            at(9,y);if(I::InvisibleButton(group.c_str(),pt(L-23,35))&&query.empty()){
                if(open)expanded.erase(group);else expanded.insert(group);
            }
            if(I::IsItemHovered())rect(9,y,L-23,35,hover,5);
            icon(open?Down:Right,23,mid,muted,16);icon(Folder,46,mid,open?mint:muted,19);
            txt(65,mid,group,ink,16,semibold);txt(L-25,mid,to_string(rows.size()),dim,14,mono,1);y+=37;
            if(!open)continue;
            for(int i:rows){
                auto& o=scene.objects[i];at(10,y);I::PushID(i);
                if(I::InvisibleButton("node",pt(L-24,32)))scene.select(i);
                bool hot=I::IsItemHovered(),sel=i==scene.selected;
                if(hot&&I::IsMouseDoubleClicked(0)){scene.select(i);focus();}
                if(sel&&reveal){I::SetScrollHereY(.42f);reveal=false;}
                if(hot||sel)rect(10,y,L-24,32,sel?sea:hover,5);
                if(sel)rect(10,y+5,3,22,mint,1);
                seg(29,y,29,y+33,sel?rgb(0x39605b):edge);
                auto sym=has(o.id,"TV_CRT")?Screen:has(o.id,"Door_")?Door:has(o.id,"Lamp")||has(o.id,"Fixture")?Light:Cube;
                icon(sym,48,y+16,sel?mint:dim,16);
                dl()->PushClipRect(pt(63,y),pt(L-31,y+32),true);
                txt(65,y+16,o.title,sel?mint:hot?ink:muted,15.5f);
                dl()->PopClipRect();
                if(!(o.read()==Values{}))dot(L-26,y+16,3,mint);
                if(hot&&I::IsItemHovered(ImGuiHoveredFlags_DelayNormal))I::SetTooltip("%s\n双击聚焦",o.id.c_str());
                y+=33;I::PopID();
            }
            y+=6;
        }
        if(!count)txt(22,200,"没有匹配的物体",dim);
        at(10,y+4);I::Dummy(pt(1,1));I::EndChild();
    }

    void inspector(){
        const float a=X+21,w=R-42;
        rect(X,64,R,B-64,panel);seg(X,64,X,B,line);seg(X,111,W,111,line);
        icon(Sliders,X+26,88,mint,19);txt(X+47,88,"物体属性",ink,17,semibold);
        auto* obj=scene.active();
        if(!obj){icon(Cube,X+R/2,246,dim,40);txt(X+R/2,292,"请在场景中选择物体",muted,16,regular,.5f);return;}
        if(btn("allzero",W-110,73,94,30,Reset,"重置",0,"重置该物体的所有变换")){
            auto prev=scene.snapshot();obj->write({});scene.remember(prev);
        }
        rect(a,131,43,43,sea,9);icon(Cube,a+21.5f,152,mint,26);
        dl()->PushClipRect(pt(a+55,117),pt(W-15,184),true);
        txt(a+56,139,obj->title,ink,19,semibold);
        txt(a+56,165,obj->id,muted,13.5f,mono);
        dl()->PopClipRect();
        if(I::IsMouseHoveringRect(pt(a+56,126),pt(W-12,177))&&tw(obj->id,13.5f,mono)>w-56)I::SetTooltip("%s",obj->id.c_str());
        seg(X,194,W,194,line);
        txt(a,219,"局部变换",ink,17,semibold);
        txt(W-21,219,"拖动数值或双击输入",dim,14,regular,1);
        auto& cfg=*obj->cfg;
        for(int r=0;r<3;r++){
            I::PushID(r+3000);
            float y=250+83*r;
            icon(modes[r],a+8,y,muted,16);txt(a+24,y,operation[r],muted,15);
            if(r==1)txt(a+61,y,"(°)",dim,15);
            if(r==2&&btn("lock",W-88,y-13,29,26,Link,"",linked?3:0,"联动三个缩放轴"))linked=!linked;
            glm::vec3& data=r==0?cfg.translation:r==1?cfg.rotation:cfg.scale;
            if(btn("zero",W-48,y-13,27,26,Reset,"",0,"重置这一行")){
                auto prev=scene.snapshot();data=glm::vec3(r==2?1.f:0.f);scene.remember(prev);
            }
            float c=(w-16)/3.f;
            for(int j=0;j<3;j++){
                I::PushID(j);float x=a+(c+8)*j;
                float lo=r==0?-5:r==1?-180:.1f,hi=r==0?5:r==1?180:3;
                rect(x,y+18,c,35,field,6);txt(x+14,y+35,labels[j],axis[j],15,semibold,.5f);
                at(x+24,y+19); I::SetNextItemWidth((c-26)*u);
                I::PushStyleVar(ImGuiStyleVar_FramePadding,pt(2,8));
                I::PushStyleColor(ImGuiCol_FrameBg,field);
                I::PushFont(mono,17*u);
                auto prev=data;
                bool edited=I::DragFloat("##axis",&data[j],r==1?.5f:.01f,lo,hi,r==1?"%.1f":"%.3f",ImGuiSliderFlags_AlwaysClamp);
                I::PopFont();I::PopStyleColor();I::PopStyleVar();
                stroke(x,y+18,c,35,I::IsItemActive()?axis[j]:I::IsItemHovered()?dim:edge,6);
                if(I::IsItemActivated()){auto tmp=data;data=prev;scene.before=scene.snapshot();data=tmp;tool=r;}
                if(edited){
                    if(!std::isfinite(data[j]))data[j]=prev[j];
                    if(linked&&r==2)for(int k=0;k<3;k++)if(k!=j)data[k]=std::clamp(prev[k]*data[j]/prev[j],lo,hi);
                }
                if(I::IsItemDeactivatedAfterEdit())scene.remember(scene.before);
                I::PopID();
            }
            I::PopID();
        }
        scene.loader.getGlobalMatrix(scene.loader.rootnode);
        seg(X,492,W,492,line);
        txt(a,519,"模型矩阵",ink,17,semibold);txt(a+83,519,"4 × 4",dim,15);
        if(btn("clip",W-113,504,94,30,Copy,"复制",0,"复制节点名与列主序矩阵")){
            I::SetClipboardText(scene.matrixText().c_str());scene.note("矩阵已复制，按列排列");
        }
        rect(a,545,w,133,field,8);
        for(float x:{a+12,a+w-12}){float d=x<a+40?6:-6;
            seg(x,561,x,662,dim,1.4);seg(x,561,x+d,561,dim,1.4);seg(x,662,x+d,662,dim,1.4);}
        auto& m=obj->node->modelMatrix;
        for(int r=0;r<4;r++)for(int c=0;c<4;c++){
            string s=num(m[c][r]);float sz=s.size()>6?14:16;
            txt(a+20+(w-40)*(c+1)/4-5,571+r*27,s,c==3&&r<3?mint:muted,sz,mono,1);
        }
        if(btn("export",a,698,w,40,Export,"导出模型矩阵",1,"追加至调试器目录中的 result.txt，保留原有列主序格式"))
            scene.exportMatrix();
        txt(a+w/2,761,"世界坐标系   /   按列追加至 result.txt",dim,14,regular,.5f);
    }
    void viewportBar(){
        rect(L,64,VW,48,panel);seg(L,111,X,111,line);
        for(int k=0;k<3;k++){
            if(btn(operation[k],L+12+85*k,72,79,31,modes[k],operation[k],tool==k?3:0))tool=k;
        }
        seg(L+276,77,L+276,99,edge);
        if(btn("focus",L+286,72,35,31,Focus,"",0,"聚焦选中物体  F",scene.active()!=nullptr))focus();
        if(btn("home",L+325,72,35,31,Home,"",0,"回到初始视角  Home"))home();
        if(btn("light",L+365,72,35,31,Sun,"",illuminate?3:0,"切换场景补光"))illuminate=!illuminate;
        if(VW>560) {
            dot(X-104,88,3.5,mint);txt(X-89,88,"实时预览",muted,15);
        }
    }
    bool illuminate=false;
    void viewport(glm::mat4 vp){
        dl()->AddImage((ImTextureID)sceneColorTexture,pt(L,Y),pt(X,B),V(0,1),V(1,0));
        dl()->PushClipRect(pt(L,Y),pt(X,B),true);
        auto& io=I::GetIO();
        float mx=io.MousePos.x/u,my=io.MousePos.y/u;
        bool inside=I::IsMouseHoveringRect(pt(L,Y),pt(X,B))&&!I::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId);
        auto project=[&](glm::vec3 point){auto p=vp*glm::vec4(point,1);return V(L+VW*(.5f+.5f*p.x/p.w),Y+VH*(.5f-.5f*p.y/p.w));};
        const float dx=L+VW/2,dy=Y+VH/2;
        rect(L+16,Y+16,119,32,rgb(0x0d1319,215),6);
        icon(Screen,L+33,Y+32,ink,16);txt(L+49,Y+32,"透视",ink,14);
        txt(L+125,Y+32,to_string((int)camera.Zoom)+"°",muted,14,regular,1);
        auto view=camera.GetViewMatrix();
        float ex=X-53,ey=Y+55;
        dot(ex,ey,39,rgb(0x10151b,142));
        for(int i=2;i>=0;i--){
            float radius=28.f/std::max(.08f,hypotf(view[i].x,view[i].y));
            float x=ex+view[i].x*radius,y=ey-view[i].y*radius;
            seg(ex,ey,x,y,axis[i],2);dot(x,y,8,axis[i]);txt(x,y,labels[i],field,12,semibold,.5f);
        }
        int hot=-1;
        auto* obj=scene.active();
        if(!debuggerMouseMode){
            seg(dx-9,dy,dx+9,dy,ink,1.5);seg(dx,dy-9,dx,dy+9,ink,1.5);
        }else if(obj){
            auto center=scene.box().center();
            if((vp*glm::vec4(center,1)).w>.1f){
                auto p=project(center);float dist=glm::length(center-camera.Position);
                for(int k=2;k>=0;k--){
                    glm::vec3 basis=glm::vec3(obj->node->modelMatrix[k])/obj->cfg->scale[k];
                    float step=std::max(.0001f,dist*.015f);
                    V q=project(center+step*basis);
                    float vx=q.x-p.x,vy=q.y-p.y;
                    float length=hypotf(vx,vy);if(length<.04f)continue;
                    vx/=length;vy/=length;
                    float along=(mx-p.x)*vx+(my-p.y)*vy;
                    bool near=inside&&along>30&&along<92&&std::abs((mx-p.x)*vy-(my-p.y)*vx)<9;
                    if(near){hot=k;I::SetMouseCursor(ImGuiMouseCursor_Hand);}
                    if(near&&drag==-1&&I::IsMouseClicked(0)){
                        drag=k;prior=obj->read();dragStart={mx,my};direction={vx,vy};
                        perPixel=step/length;scene.before=scene.snapshot();
                    }
                    Col color=(near||drag==k)?ink:axis[k];
                    float ax=p.x+vx*76,ay=p.y+vy*76;
                    seg(p.x,p.y,ax,ay,rgb(0x0d1016,145),5);seg(p.x,p.y,ax,ay,color,2.6);
                    if(tool==0)dl()->AddTriangleFilled(pt(ax+vx*9,ay+vy*9),pt(ax-4*vx-5*vy,ay-4*vy+5*vx),pt(ax-4*vx+5*vy,ay-4*vy-5*vx),color);
                    else if(tool==1)dot(ax,ay,6,color);else rect(ax-5,ay-5,10,10,color,1);
                    txt(ax+vx*20,ay+vy*20,labels[k],color,15,semibold,.5f);
                }
                dot(p.x,p.y,5,ink);dot(p.x,p.y,2,field);
            }
        }
        if(drag>=0&&obj){
            int k=drag;float delta=direction.x*(mx-dragStart.x)+direction.y*(my-dragStart.y);
            Values a=prior;
            if(tool==0)a.t[k]=std::clamp(a.t[k]+delta*perPixel,-5.f,5.f);
            if(tool==1)a.r[k]=std::clamp(a.r[k]+delta*.6f,-180.f,180.f);
            if(tool==2)for(int j=0;j<3;j++)if(linked||j==k)a.s[j]=std::clamp(a.s[j]*(1+delta*.01f),.1f,3.f);
            obj->write(a);
            if(!I::IsMouseDown(0)){scene.remember(scene.before);drag=-1;}
        }else if(inside&&debuggerMouseMode&&!I::IsAnyItemActive()){
            if(I::IsMouseClicked(0)&&hot<0){
                glm::vec4 target=glm::inverse(vp)*glm::vec4((mx-L)*2/VW-1,1-(my-Y)*2/VH,1,1);
                int i=scene.pick(camera.Position,glm::normalize(glm::vec3(target)/target.w-camera.Position));
                scene.select(i);
                if(i>=0){expanded.insert(scene.active()->group);search[0]=0;reveal=true;}
            }
            if(io.MouseWheel)camera.Zoom=std::clamp(camera.Zoom-io.MouseWheel*2,15.f,76.f);
            if(I::IsMouseDragging(1))camera.ProcessMouseMovement(io.MouseDelta.x,-io.MouseDelta.y);
        }
        string help=debuggerMouseMode?"单击选择    右键环视    滚轮缩放    F1 漫游":"WASD 移动     E 手电筒     F1 返回编辑";
        float hw=tw(help,14)+36;
        rect(dx-hw/2,B-52,hw,34,rgb(0x10151b,220),7);txt(dx,B-35,help,ink,14,regular,.5f);
        dl()->PopClipRect();
    }
    void footer(){
        rect(0,B,W,34,bar);seg(0,B,W,B,line);
        bool dirty=!(scene.snapshot()==scene.saved);
        dot(20,B+17,3.6,dirty?rgb(0xf6c269):mint);
        txt(32,B+17,dirty?"有未保存的修改":scene.current.empty()?"场景就绪":"已保存",muted,14);
        seg(151,B+10,151,B+24,edge);
        string file=scene.current.empty()?"free_abandoned_apartment.glb":scene.current.filename().u8string();
        dl()->PushClipRect(pt(163,B),pt(W*.43f,H),true);txt(169,B+17,file,dim,14,mono);dl()->PopClipRect();
        if(glfwGetTime()-scene.statusTime<5)txt(W*.54f,B+17,scene.status,scene.error?axis[0]:mint,14,regular,.5f);
        txt(W-164,B+17,"已调整 "+to_string(scene.snapshot().size())+" 个物体",muted,14,regular,1);
        seg(W-145,B+10,W-145,B+24,edge);txt(W-20,B+17,to_string((int)roundf(I::GetIO().Framerate))+" FPS",muted,14,mono,1);
    }
};
}

