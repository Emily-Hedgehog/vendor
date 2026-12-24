#include <assimp/mesh.h>
#include "shader.h"
#include<glad/gl.h>
#include <GLFW/glfw3.h>
#include "desktop.h"
#include <glm/fwd.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <fstream>
#include <iomanip>
#include <memory>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#define STB_IMAGE_IMPLEMENTATION
#include<loader.h>
#include<skybox.h>
#include<imgui.h>
#include<imgui_impl_glfw.h>
#include<imgui_impl_opengl3.h>

void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void processInput(GLFWwindow *window);


// settings
enum class IntMODE 
{
    ON,
    OFF,
    KEEP
};

// camera
Camera camera(glm::vec3(4.2f, 2.25f, -1.0f), glm::vec3(0, 1, 0), -65.0f, -15.0f);
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
bool firstMouse = true;
bool debuggerMouseMode = true;
constexpr char DEBUGGER_FONT_PATH[] = "C:/Windows/Fonts/msyh.ttc";


//Player camera
std::shared_ptr<playerCamera> playercam(std::make_shared<playerCamera>((glm::vec3(
    -0.76212f,2.29275f,-7.0
))));

// timing
float deltaTime = 0.0f;
float lastFrame = 0.0f;

// lighting
glm::vec3 lightPos(1.2f, 1.0f, 2.0f);

//skybox 
std::vector<std::string> skyboxpaths = 
{
    "skybox/right.png",
    "skybox/left.png",
    "skybox/up.png",
    "skybox/bottom.png",
    "skybox/front.png",
    "skybox/behind.png"
};

//controller
static bool flash_open = false;
static IntMODE doormode = IntMODE::KEEP;

// process all input: query GLFW whether relevant keys are pressed/released this frame and react accordingly
// ---------------------------------------------------------------------------------------------------------
void processInput(GLFWwindow *window)
{


    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        camera.ProcessKeyboard(FORWARD, deltaTime);
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        camera.ProcessKeyboard(BACKWARD, deltaTime);
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        camera.ProcessKeyboard(LEFT, deltaTime);
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        camera.ProcessKeyboard(RIGHT, deltaTime);
    if (glfwGetKey(window,GLFW_KEY_E) == GLFW_PRESS)
        flash_open = true;
    if (glfwGetKey(window, GLFW_KEY_F) == GLFW_PRESS)
        doormode = IntMODE::ON;
    if (glfwGetKey(window, GLFW_KEY_G) == GLFW_PRESS)
        doormode = IntMODE::OFF;
}

// glfw: whenever the window size changed (by OS or user resize) this callback function executes
// ---------------------------------------------------------------------------------------------
void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    // make sure the viewport matches the new window dimensions; note that width and 
    // height will be significantly larger than specified on retina displays.
    glViewport(0, 0, width, height);
}

// glfw: whenever the mouse moves, this callback is called
// -------------------------------------------------------
void mouse_callback(GLFWwindow* window, double xposIn, double yposIn)
{
    if (debuggerMouseMode)
        return;

    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    if (firstMouse)
    {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos; // reversed since y-coordinates go from bottom to top

    lastX = xpos;
    lastY = ypos;

    camera.ProcessMouseMovement(xoffset, yoffset);
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    if (debuggerMouseMode)
        return;
    camera.ProcessMouseScroll(static_cast<float>(yoffset));
}

GLuint sceneFBO;
GLuint sceneColorTexture;
GLuint sceneDepthRBO;

void initSceneFBO()
{
    // 创建 FBO
    glGenFramebuffers(1, &sceneFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);

    // 创建颜色纹理
    glGenTextures(1, &sceneColorTexture);
    glBindTexture(GL_TEXTURE_2D, sceneColorTexture);

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        SCR_WIDTH, SCR_HEIGHT,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        nullptr
    );

    // 纹理参数
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // 将颜色纹理绑定到 FBO 的颜色附件
    glFramebufferTexture2D(
        GL_FRAMEBUFFER,
        GL_COLOR_ATTACHMENT0,
        GL_TEXTURE_2D,
        sceneColorTexture,
        0
    );

    // 创建深度模板渲染缓冲区
    glGenRenderbuffers(1, &sceneDepthRBO);
    glBindRenderbuffer(GL_RENDERBUFFER, sceneDepthRBO);

    glRenderbufferStorage(
        GL_RENDERBUFFER,
        GL_DEPTH24_STENCIL8,
        SCR_WIDTH, SCR_HEIGHT
    );

    // 绑定到深度模板附件
    glFramebufferRenderbuffer(
        GL_FRAMEBUFFER,
        GL_DEPTH_STENCIL_ATTACHMENT,
        GL_RENDERBUFFER,
        sceneDepthRBO
    );

    // 检查 FBO
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        throw std::runtime_error("Scene FBO is incomplete");
    }

    // 解绑
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}


#include <chrono>
#include "editor_ui.h"

namespace studio {
void configureUI(GLFWwindow* window){
    IMGUI_CHECKVERSION();
    I::CreateContext();
    auto& io=I::GetIO();
    io.IniFilename=nullptr;
    regular=io.Fonts->AddFontFromFileTTF(DEBUGGER_FONT_PATH,16);
    semibold=io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/msyhbd.ttc",16);
    mono=io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/consola.ttf",16);
    if(!regular)throw std::runtime_error("Microsoft YaHei not found");
    if(!semibold)semibold=regular;
    if(!mono)mono=regular;
    io.FontDefault=regular;
    auto& st=I::GetStyle();
    st.FrameRounding=5;st.WindowRounding=8;st.ScrollbarSize=7;st.ScrollbarRounding=5;
    st.WindowPadding={16,14};st.FramePadding={10,7};st.ItemSpacing={8,8};st.WindowBorderSize=0;
    auto color=[&](ImGuiCol i,Col c){st.Colors[i]=I::ColorConvertU32ToFloat4(c);};
    color(ImGuiCol_WindowBg,panel);color(ImGuiCol_Text,ink);color(ImGuiCol_TextDisabled,dim);
    color(ImGuiCol_FrameBg,field);color(ImGuiCol_FrameBgHovered,hover);color(ImGuiCol_FrameBgActive,sea);
    color(ImGuiCol_Button,edge);color(ImGuiCol_ButtonHovered,sea);color(ImGuiCol_ButtonActive,deep);
    color(ImGuiCol_ScrollbarBg,panel);color(ImGuiCol_ScrollbarGrab,edge);color(ImGuiCol_ScrollbarGrabHovered,dim);
    color(ImGuiCol_TextSelectedBg,rgb(0x206052));color(ImGuiCol_NavCursor,mint);
    if(!ImGui_ImplGlfw_InitForOpenGL(window,true)||!ImGui_ImplOpenGL3_Init("#version 330"))
        throw std::runtime_error("ImGui startup failed");
}

void smokeTest(Scene& scene,UI& ui){
    if(!scene.active()||scene.pick(camera.Position,camera.Front)!=scene.selected)throw std::runtime_error("Center picking failed");
    auto initial=scene.snapshot();auto& obj=*scene.active();auto m=obj.node->modelMatrix;
    auto path=fs::temp_directory_path()/fs::u8path("Vendor-位置测试-"+to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".json");
    if(fs::exists(path))throw std::runtime_error("File already exists");
    auto testPoint=scene.box().center();
    obj.write({{.225f,.134f,-.02f},{20,45,-5},{1.1f,.7f,1.04f}});
    scene.loader.getGlobalMatrix(scene.loader.rootnode);scene.remember(initial);
    auto after=scene.snapshot();auto changed=obj.node->modelMatrix;
    if(m==changed||initial==after)throw std::runtime_error("No change in matrix");
    std::istringstream in(scene.matrixText());string id;in>>id;
    if(id!=obj.id)throw std::runtime_error("Bad matrix ID");
    for(int c=0;c<4;c++)for(int r=0;r<4;r++){
        float t=0;if(!(in>>t)||t!=changed[c][r])throw std::runtime_error("Matrix export differs");
    }
    scene.undo();if(scene.snapshot()!=initial)throw std::runtime_error("Undo failed");
    scene.undo(true);scene.writeScene(path);scene.apply(initial);scene.readScene(path);
    if(scene.snapshot()!=after||changed!=obj.node->modelMatrix)throw std::runtime_error("JSON mismatch");
    {std::ofstream out(path);out<<"{\"version\":1,\"model\":\"free_abandoned_apartment.glb\",\"transforms\":{\"bad\":{}}}";}
    bool rejected=false;try{scene.readScene(path);}catch(...){rejected=true;}
    fs::remove(path);
    if(!rejected||scene.snapshot()!=after)throw std::runtime_error("Invalid file not rejected");
    scene.apply(initial);
    std::cout<<"Editor OK: "<<scene.objects.size()<<" editable objects; selected "<<obj.id
             <<"; transform, matrices, history, JSON and rejection passed."<<std::endl;
}

int run(){
    if(!glfwInit())throw std::runtime_error("GLFW initialization failed");
    int x,y,w,h;glfwGetMonitorWorkarea(glfwGetPrimaryMonitor(),&x,&y,&w,&h);
    int width=std::min(1720,w-54),height=std::min(1030,h-95);
    if(desktop::smoke){width=1500;height=900;
        if(std::getenv("VENDOR_COMPACT")){width=1080;height=650;}
        glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_STENCIL_BITS,8);
    GLFWwindow* window=glfwCreateWindow(width,height,"Vendor   /   场景调试器",nullptr,nullptr);
    if(!window)throw std::runtime_error("OpenGL 3.3 required");
    glfwSetWindowSizeLimits(window,1024,620,GLFW_DONT_CARE,GLFW_DONT_CARE);
    glfwSetWindowPos(window,x+(w-width)/2,y+(h-height)/2+12);
    glfwMakeContextCurrent(window);glfwSwapInterval(1);
    glfwSetCursorPosCallback(window,mouse_callback);glfwSetScrollCallback(window,scroll_callback);
    if(!gladLoadGL(glfwGetProcAddress))throw std::runtime_error("GLAD failed");
    configureUI(window);
    initSceneFBO();
    auto loader=std::make_unique<Loader>("free_abandoned_apartment.glb",playercam);
    auto skyboxVAO=loadSkyBox(),textureId=loadSkyboxTexture(skyboxpaths);
    Shader skyshader("glsl/skybox.vs","glsl/skybox.fs");skyshader.use();skyshader.setInt("skybox",0);
    Shader shader("glsl/load_cube.vs","glsl/load_cube.fs");
    shader.use();
    shader.setFloat("spotLight.constant",1);shader.setFloat("spotLight.linear",.09f);shader.setFloat("spotLight.quadratic",.032f);
    shader.setFloat("spotLight.cutOff",glm::cos(glm::radians(10.f)));shader.setFloat("spotLight.outerCutOff",glm::cos(glm::radians(20.f)));
    Shader outline("glsl/outline.vs","glsl/outlne.fs");
    Scene scene(*loader);UI ui(scene,window);
    auto& io=I::GetIO();int frames=0;
    lastFrame=float(glfwGetTime());
    auto changeMode=[&]{
        debuggerMouseMode=!debuggerMouseMode;
        glfwSetInputMode(window,GLFW_CURSOR,debuggerMouseMode?GLFW_CURSOR_NORMAL:GLFW_CURSOR_DISABLED);
        firstMouse=true;
    };
    for(;;){
        glfwPollEvents();
        int fw,fh;glfwGetFramebufferSize(window,&fw,&fh);
        if(fw==0||fh==0){if(glfwWindowShouldClose(window))break;glfwWaitEventsTimeout(.15);continue;}
        float now=float(glfwGetTime());deltaTime=std::clamp(now-lastFrame,.0001f,.05f);lastFrame=now;
        ImGui_ImplOpenGL3_NewFrame();ImGui_ImplGlfw_NewFrame();I::NewFrame();ui.layout();
        auto key=[](ImGuiKey k){return I::IsKeyPressed(k,false);};
        if(!io.WantTextInput&&!ui.closing&&ui.drag<0){
            if(key(ImGuiKey_F1))changeMode();
            if(key(ImGuiKey_Escape)){if(!debuggerMouseMode)changeMode();else glfwSetWindowShouldClose(window,true);}
            if(debuggerMouseMode){
                if(key(ImGuiKey_Home))ui.home();
                if(key(ImGuiKey_F))ui.focus();
                if(io.KeyCtrl&&key(ImGuiKey_Z))scene.undo(io.KeyShift);
                if(io.KeyCtrl&&key(ImGuiKey_Y))scene.undo(true);
                if(io.KeyCtrl&&key(ImGuiKey_S))ui.save(io.KeyShift);
                if(io.KeyCtrl&&key(ImGuiKey_O))ui.load();
                if(key(ImGuiKey_1))ui.tool=0;
                if(key(ImGuiKey_2))ui.tool=1;
                if(key(ImGuiKey_3))ui.tool=2;
            }
        }
        const bool wasClosing=ui.closing;
        if(glfwWindowShouldClose(window)){
            if(scene.snapshot()==scene.saved){I::EndFrame();break;}
            glfwSetWindowShouldClose(window,false);ui.closing=true;
            if(!debuggerMouseMode)changeMode();
        }
        loader->update(now);loader->getGlobalMatrix(loader->rootnode);
        if(!debuggerMouseMode){
            processInput(window);
            if(I::IsMouseClicked(0)||doormode!=IntMODE::KEEP){
                scene.select(scene.pick(camera.Position,camera.Front));
                if(auto* o=scene.active()){
                    if(doormode!=IntMODE::KEEP&&o->node->tag==CONF_TAG::DOOR)loader->interacts[o->id]=doormode==IntMODE::ON;
                    ui.expanded.insert(o->group);ui.reveal=true;ui.search[0]=0;
                }
            }
        }
        I::PushFont(regular,16*u);I::SetNextWindowPos({0,0});I::SetNextWindowSize(io.DisplaySize);
        I::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});I::PushStyleVar(ImGuiStyleVar_WindowRounding,0);
        I::Begin("##editor",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoScrollWithMouse);
        I::PopStyleVar(2);
        ui.top();ui.tree();ui.viewportBar();
        auto view=camera.GetViewMatrix();
        auto projection=glm::perspective(glm::radians(camera.Zoom),loader->viewportAspect,.1f,100.f);
        ui.viewport(projection*view);ui.inspector();ui.footer();
        if(ui.closing){
            I::OpenPopup("##exit");I::SetNextWindowPos(pt(ui.W/2,ui.H/2),ImGuiCond_Always,{.5,.5});
            if(I::BeginPopupModal("##exit",nullptr,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoTitleBar)){
                I::TextUnformatted("还有未保存的变换，退出前是否保存？");
                I::Spacing();
                if(I::Button("保存并退出")){ui.save(false);if(scene.saved==scene.snapshot())glfwSetWindowShouldClose(window,true);else ui.closing=false;}
                I::SameLine();
                if(I::Button("放弃修改")){scene.apply(scene.saved);glfwSetWindowShouldClose(window,true);}
                I::SameLine();
                if(I::Button("取消")||(wasClosing&&key(ImGuiKey_Escape)))ui.closing=false;
                if(!ui.closing)I::CloseCurrentPopup();
                I::EndPopup();
            }
        }
        I::End();I::PopFont();I::Render();
        glBindFramebuffer(GL_FRAMEBUFFER,sceneFBO);glViewport(0,0,SCR_WIDTH,SCR_HEIGHT);
        glEnable(GL_DEPTH_TEST);glClearColor(.08f,.085f,.10f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
        shader.use();shader.setFloat("amblightIntensity",ui.illuminate?1.25f:.56f);
        shader.setMat4("projection",projection);shader.setMat4("view",view);
        shader.setVec3("spotLight.position",camera.Position);shader.setBool("spotLightEnabled",flash_open);shader.setVec3("spotLight.direction",camera.Front);
        outline.use();outline.setMat4("projection",projection);outline.setMat4("view",view);
        shader.use();loader->draw(shader,outline,camera);
        skyshader.use();drawSkyBox(skyshader,skyboxVAO,textureId,view,projection);
        glBindFramebuffer(GL_FRAMEBUFFER,0);glViewport(0,0,fw,fh);
        glDisable(GL_DEPTH_TEST);glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(I::GetDrawData());
        if(desktop::smoke&&++frames==12){
            desktop::checkFrame(window);smokeTest(scene,ui);break;
        }
        glfwSwapBuffers(window);
        flash_open=false;doormode=IntMODE::KEEP;
    }
    loader.reset();
    ImGui_ImplOpenGL3_Shutdown();ImGui_ImplGlfw_Shutdown();I::DestroyContext();
    glfwDestroyWindow(window);glfwTerminate();return 0;
}
}

int main(int argc,char** argv){
    try{desktop::prepare(argc,argv);return studio::run();}
    catch(const std::exception& e){std::cerr<<"ERROR::"<<e.what()<<std::endl;glfwTerminate();return 1;}
}
