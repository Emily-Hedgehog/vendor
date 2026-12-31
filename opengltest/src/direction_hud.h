#pragma once

#include "direction/direction_system.h"
#include "direction/mission.h"
#include "haunt_guidance.h"
#include <cmath>
#include <cstdio>
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <algorithm>
#include <filesystem>
#include <stdexcept>

// Draw only. No GLFW backend, input callbacks or changes to the engine font.
class DirectionHud {
public:
    DirectionHud()
    {
        ImGui::CreateContext();
        auto& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        for (auto path : {"C:/Windows/Fonts/msyh.ttc", "C:/Windows/Fonts/simsun.ttc",
                          "C:/Windows/Fonts/simhei.ttf"}) {
            if (std::filesystem::exists(path) && io.Fonts->AddFontFromFileTTF(path, 26.f))
                break;
        }
        auto optionalFont = [&](const char* path, ImFont* fallback) {
            if (std::filesystem::exists(path))
                if (auto* font = io.Fonts->AddFontFromFileTTF(path,26.f)) return font;
            return fallback;
        };
        if (!io.Fonts->Fonts.empty()) {
            body = io.Fonts->Fonts[0];
            title = optionalFont("C:/Windows/Fonts/simsun.ttc",body);
            script = optionalFont("C:/Windows/Fonts/simkai.ttf",title);
        }
        if (io.Fonts->Fonts.empty() || !ImGui_ImplOpenGL3_Init("#version 330")) {
            ImGui::DestroyContext();
            throw std::runtime_error("Chinese font or OpenGL HUD backend unavailable");
        }
        // Reuse one feather mask in the font atlas, without another GL resource.
        constexpr int side=96;
        ImFontAtlasRect rect;
        mask = io.Fonts->AddCustomRect(side,side,&rect);
        if (mask != ImFontAtlasRectId_Invalid) {
            auto* tex=io.Fonts->TexData;
            auto weight=[side](int i) {
                const float t=std::abs(2.f*i/(side-1)-1.f);
                return 1.f-t*t*(3.f-2.f*t);
            };
            for (int y=0;y<side;++y)
                for (int x=0;x<side;++x) {
                    auto* pixel=static_cast<unsigned char*>(tex->GetPixelsAt(rect.x+x,rect.y+y));
                    std::fill_n(pixel,tex->BytesPerPixel-1,255);
                    pixel[tex->BytesPerPixel-1]=static_cast<unsigned char>(255*weight(x)*weight(y));
                }
        }
    }
    DirectionHud(const DirectionHud&) = delete;
    DirectionHud& operator=(const DirectionHud&) = delete;
    ~DirectionHud()
    {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui::DestroyContext();
    }

    void draw(const direction::Hints& hints, float dt, float width, float height)
    {
        drawMission(hints, {}, dt, width, height);
    }

    void drawMission(const direction::Hints& hints, const direction::MissionPanel& panel,
                     float dt, float width, float height)
    {
        drawFrame(hints, panel, {}, dt, width, height);
    }

    void drawFrame(const direction::Hints& hints, const direction::MissionPanel& panel,
                   const haunt::Overlay& overlay, float dt, float width, float height)
    {
        auto& io = ImGui::GetIO();
        io.DisplaySize = {width, height};
        io.DeltaTime = std::max(dt, 0.001f);
        ImGui_ImplOpenGL3_NewFrame();
        ImGui::NewFrame();
        canvas = ImGui::GetForegroundDrawList();
        w = width;
        h = height;
        if (overlay.photoNumber) photoPrint(overlay.photoNumber);
        else if (overlay.suspended()) intermission(overlay);
        else if (overlay.danger()) danger(overlay.title, hints.interaction);
        else {
            if (!panel.chapter.empty()) objective(panel, hints.progress);
            if (!panel.destination.empty()) bearing(panel);
            if (!overlay.status.empty()) presence(overlay.status);
            if (!hints.interaction.empty()) {
                const float y = .555f*h;
                const auto extent = measure(body,29,hints.interaction);
                shade(w*.5f,y+14,extent.x*.5f+14,19,.75f);
                text(body,29,w*.5f,y,hints.urgent ? vermilion : paper,hints.interaction,.5f);
            }
            if (!hints.tutorial.empty()) {
                const float y = h-139;
                shade(121,y+56,310,84);
                text(body,28,76,y,paper,hints.tutorial);
                text(body,22,76,y+44,ash,"F1   隐藏教学");
            }
            if (!overlay.subtitle.empty()) {
                shade(w*.5f,h*.80f,260,24);
                text(title,32,w*.5f,h*.80f-16,paper,overlay.subtitle,.5f);
            }
            if (!hints.notice.empty()) {
                const float y = h*.35f;
                shade(100,y+14,350,32,hints.opacity);
                text(body,24,76,y,tint(paper,hints.opacity),hints.notice,0,550);
            }
        }
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }

private:
    ImFont *body = nullptr, *title = nullptr, *script = nullptr;
    ImFontAtlasRectId mask = ImFontAtlasRectId_Invalid;
    ImDrawList* canvas = nullptr;
    float w = 0, h = 0;
    static constexpr ImU32 paper = IM_COL32(255,249,230,255);
    static constexpr ImU32 ash = IM_COL32(218,215,201,255);
    static constexpr ImU32 copper = IM_COL32(239,183,117,255);
    static constexpr ImU32 vermilion = IM_COL32(255,133,101,255);
    static constexpr ImU32 clear = IM_COL32(3,3,3,0);

    static ImU32 tint(ImU32 c, float opacity)
    {
        return (c & ~IM_COL32_A_MASK) | (ImU32(255*std::clamp(opacity,0.f,1.f)) << IM_COL32_A_SHIFT);
    }

    static ImVec2 measure(ImFont* font, float size, const std::string& value, float wrap = 0)
    {
        return font->CalcTextSizeA(size,FLT_MAX,wrap,value.c_str());
    }

    float text(ImFont* font, float size, float x, float y, ImU32 ink,
               const std::string& value, float align = 0, float wrap = 0)
    {
        if (value.empty()) return 0;
        const auto extent = measure(font,size,value,wrap);
        x = std::round(x-align*extent.x);
        y = std::round(y);
        const auto alpha = (ink & IM_COL32_A_MASK) >> IM_COL32_A_SHIFT;
        canvas->AddText(font,size,{x-1,y-1},IM_COL32(0,0,0,alpha/2),value.c_str(),nullptr,wrap);
        canvas->AddText(font,size,{x+1,y+2},IM_COL32(0,0,0,alpha*4/5),value.c_str(),nullptr,wrap);
        canvas->AddText(font,size,{x,y},ink,value.c_str(),nullptr,wrap);
        return extent.y;
    }

    // Feather black over the scene to preserve its hue and black level.
    void shade(float x,float y,float rx,float ry,float opacity=1)
    {
        auto* atlas=ImGui::GetIO().Fonts;
        ImFontAtlasRect rect;
        if (mask==ImFontAtlasRectId_Invalid || !atlas->GetCustomRect(mask,&rect)) return;
        const float dx=rx*1.4f+165, dy=ry*1.4f+105;
        canvas->AddImage(atlas->TexRef,{x-dx,y-dy},{x+dx,y+dy},
                         rect.uv0,rect.uv1,tint(IM_COL32(0,0,0,0),.50f*opacity));
    }

    // The engine blits the unscaled photograph over the centre after the HUD.
    void photoPrint(unsigned number)
    {
        const float x = (w - PHOTO_WIDTH) * .5f, y = (h - PHOTO_HEIGHT) * .5f;
        const float right = w - x, bottom = h - y;
        const float rim = 22, foot = 54;
        const ImVec2 a{x-rim,y-rim}, b{right+rim,bottom+foot};
        canvas->AddRectFilled({0,0},{w,h},IM_COL32(5,4,3,183));
        for (int i=12;i>0;--i)
            canvas->AddRectFilled({a.x-i,a.y-i+5},{b.x+i,b.y+i+5},IM_COL32(0,0,0,15),3);
        const auto light=IM_COL32(246,241,225,255), dark=IM_COL32(220,211,192,255);
        canvas->AddRectFilledMultiColor(a,b,light,IM_COL32(237,231,216,255),dark,light);
        canvas->AddRect(a,b,IM_COL32(255,251,240,160));
        canvas->AddRectFilled({x-2,y-2},{right+2,bottom+2},IM_COL32(58,52,43,255));

        // Small print number on the paper, outside the exposed image.
        char stamp[32];
        std::snprintf(stamp,sizeof(stamp),"No.  %03u",number);
        const auto ink=IM_COL32(94,73,54,220);
        const float left=right-measure(body,21,stamp).x;
        canvas->AddText(body,21,{left,bottom+16},ink,stamp);
        canvas->AddTriangleFilled({left-24,bottom+21},{left-24,bottom+33},{left-14,bottom+27},ink);
    }

    // A short piece of exposed film, with a break between negatives.
    void negative(float x,float y)
    {
        canvas->AddRectFilled({x,y},{x+47,y+26},copper);
        for (int i=0;i<6;++i) {
            float start = x+3+i*7.3f;
            for (float row : {y+1,y+21})
                canvas->AddRectFilled({start,row},{start+4,row+4},IM_COL32(35,29,22,255));
        }
        for (float start : {x+2,x+24})
            canvas->AddRectFilled({start,y+6},{start+20,y+20},IM_COL32(40,30,18,255));
    }

    void objective(const direction::MissionPanel& p, const std::string& extra)
    {
        const float x=76, y=76, wrap=w*.28f;
        const float detail=measure(body,25,p.detail,wrap).y;
        const float help=measure(body,23,p.help,wrap).y;
        const float bottom=y+96+detail+help+(!p.detail.empty() ? 12 : 0);
        shade(156,bottom*.5f,wrap-70,bottom*.5f+65);
        negative(x,y);
        text(title,26,x+63,y,copper,p.chapter);
        text(title,36,x,y+43,paper,p.title);
        float next = y+96;
        if (!p.detail.empty()) next += text(body,25,x,next,ash,p.detail,0,wrap)+12;
        text(body,23,x,next,ash,p.help,0,wrap);
        if (!extra.empty()) {
            shade(w-130,h-86,110,27);
            text(body,22,w-76,h-100,ash,extra,1);
        }
    }

    void bearing(const direction::MissionPanel& p)
    {
        const float x=w-118, y=125;
        shade(w-155,y,305,76);
        text(title,29,x-72,y-36,paper,p.destination,1);
        char distance[32];
        std::snprintf(distance,sizeof(distance),"%.1f m",p.distance);
        text(body,24,x-72,y+7,copper,distance,1);
        // Index marks stay fixed. Only the split needle follows the target.
        for (int i=0;i<36;++i) {
            const float a=i*.174532925f;
            auto at=[&](float length) { return ImVec2{x+std::sin(a)*length,y-std::cos(a)*length}; };
            canvas->AddLine(at(i%9 ? 40.f : 35.f),at(45.f),i%9 ? tint(paper,.55f) : paper,i%9 ? 1.f : 2.f);
        }
        const float dx=std::sin(p.angle),dy=-std::cos(p.angle);
        auto point=[&](float along,float across) {
            return ImVec2{x+dx*along-dy*across,y+dy*along+dx*across};
        };
        canvas->AddTriangleFilled(point(33,0),point(-5,9),point(-1,0),copper);
        canvas->AddTriangleFilled(point(33,0),point(-5,-9),point(-1,0),paper);
        canvas->AddLine(point(-5,0),point(-27,0),ash,2);
    }

    void presence(const std::string& status)
    {
        const float x=w*.5f,y=91;
        shade(x,60,168,70);
        for (float side : {-1.f,1.f})
            canvas->AddBezierCubic({x-25,y},{x-6,y+side*18},{x+6,y+side*14},{x+25,y},paper,2);
        canvas->AddCircle({x,y},8,copper,20,2);
        canvas->AddCircleFilled({x,y},4,paper);
        for (int i=-2;i<=2;++i)
            canvas->AddLine({x+i*8.f,y-16+std::abs(i)*3},{x+i*11.f,y-25+std::abs(i)*4},copper,1.5f);
        text(body,25,x,y+24,paper,status,.5f);
    }

    void danger(const std::string& warning,const std::string& instruction)
    {
        const auto leak = IM_COL32(110,10,4,162);
        canvas->AddRectFilledMultiColor({0,0},{w*.17f,h},leak,clear,clear,leak);
        canvas->AddRectFilledMultiColor({w*.83f,0},{w,h},clear,leak,leak,clear);
        shade(w*.5f,h*.75f,230,66);
        text(script,50,w*.5f,h*.75f-53,vermilion,warning,.5f);
        text(body,25,w*.5f,h*.75f+17,paper,instruction,.5f);
    }

    void intermission(const haunt::Overlay& o)
    {
        const auto dark=IM_COL32(8,7,6,241);
        const auto light=IM_COL32(11,9,8,85);
        canvas->AddRectFilledMultiColor({0,0},{w,h},dark,light,light,dark);
        const auto accent=o.death ? vermilion : copper;
        const auto edge=IM_COL32(12,10,8,247);
        // The scene remains visible between the two rows of sprocket holes.
        const float pitch=w/32.f;
        for (float y : {0.f,h-88}) {
            canvas->AddRectFilled({0,y},{w,y+88},edge);
            for (int i=0;i<32;++i) {
                const float x=pitch*(i+.5f);
                canvas->AddRectFilled({x-14,y+25},{x+14,y+63},tint(ash,.36f),4);
            }
        }
        for (float x : {w*.68f,w*.684f,w*.919f})
            canvas->AddLine({x,88},{x-5,h-88},tint(paper,.065f));
        const float x=w*.10f, y=h*.385f;
        negative(x,y);
        canvas->AddLine({x+62,y+13},{x+181,y+13},tint(accent,.6f),1.5f);
        const float size=std::min(84.f,72.f*w*.64f/measure(script,72,o.title).x);
        text(script,size,x-4,y+58,o.death ? accent : paper,o.title);
        text(body,28,x,y+190,ash,o.action);
    }
};
