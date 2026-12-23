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
//#define CAMERA_P
void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void processInput(GLFWwindow *window);
unsigned int loadTexture(const char *path);

// settings
enum class IntMODE 
{
    ON,
    OFF,
    KEEP
};

// camera
Camera camera(glm::vec3(4.2f, 1.5f, -1.0f), glm::vec3(0, 1, 0), -65.0f, -7.0f);
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
bool firstMouse = true;
bool debuggerMouseMode = true;
constexpr char DEBUGGER_FONT_PATH[] = "C:/Windows/Fonts/msyh.ttc";
constexpr float DEBUGGER_FONT_SIZE = 24.0f;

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
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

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

void processInput_p(GLFWwindow *window)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        playercam->ProcessKeyboard(FORWARD);
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        playercam->ProcessKeyboard(BACKWARD);
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        playercam->ProcessKeyboard(LEFT);
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        playercam->ProcessKeyboard(RIGHT);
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

void mouse_callback_p(GLFWwindow* window, double xposIn, double yposIn)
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

    playercam->ProcessMouseMovement(xoffset, yoffset);
}

// glfw: whenever the mouse scroll wheel scrolls, this callback is called
// ----------------------------------------------------------------------
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    if (debuggerMouseMode)
        return;
    camera.ProcessMouseScroll(static_cast<float>(yoffset));
}

void scroll_callback_p(GLFWwindow* window, double xoffset, double yoffset)
{
    if (debuggerMouseMode)
        return;
    playercam->ProcessMouseScroll(static_cast<float>(yoffset));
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
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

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

void drawDebugger(Loader& loader)
{
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    ImGui::Begin("物体调试器", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    ImGui::TextUnformatted(debuggerMouseMode ? "F1  进入场景移动模式" : "F1  返回面板编辑");
    ImGui::TextUnformatted("WASD  移动    鼠标  转向    Esc  退出");
    ImGui::Separator();

    auto config = loader.selectedDebugTransform();
    const Node* selectedNode = loader.selectedDebugNode;
    if (config == nullptr || selectedNode == nullptr)
    {
        ImGui::TextUnformatted("准星未选中可调试的家具或道具");
        ImGui::End();
        return;
    }

    ImGui::Text("物体名称：%s", selectedNode->name.c_str());
    bool changed = false;
    changed |= ImGui::SliderFloat3("平移", glm::value_ptr(config->translation), -5.0f, 5.0f);
    changed |= ImGui::SliderFloat3("旋转", glm::value_ptr(config->rotation), -180.0f, 180.0f);
    changed |= ImGui::SliderFloat3("缩放", glm::value_ptr(config->scale), 0.1f, 3.0f);

    if (changed)
        loader.getGlobalMatrix(loader.rootnode);

    ImGui::Separator();
    ImGui::TextUnformatted("模型矩阵");
    const auto& matrix = selectedNode->modelMatrix;
    for (int row = 0; row < 4; ++row)
    {
        ImGui::Text(
            "% .3f  % .3f  % .3f  % .3f",
            matrix[0][row], matrix[1][row], matrix[2][row], matrix[3][row]
        );
    }

    static std::string saveStatus;
    if (ImGui::Button("保存模型矩阵"))
    {
        std::ofstream output("result.txt", std::ios::app);
        if (output)
        {
            output << selectedNode->name << '\n';

            const float* values = glm::value_ptr(matrix);
            output << std::setprecision(9);
            for (int line = 0; line < 4; ++line)
            {
                for (int column = 0; column < 4; ++column)
                {
                    if (column != 0)
                        output << ' ';
                    output << values[line * 4 + column];
                }
                output << '\n';
            }
        }
        output.close();
        saveStatus = output ? "已追加到 result.txt" : "无法写入 result.txt";
    }
    if (!saveStatus.empty()) ImGui::TextUnformatted(saveStatus.c_str());

    ImGui::End();
}

int render1()
{
    // glfw: initialize and configure
    // ------------------------------
    if (!glfwInit()) throw std::runtime_error("GLFW initialization failed");
    if (desktop::smoke) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    desktop::Layout layout(true, SCR_WIDTH, SCR_HEIGHT);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    // ask for stencil
    glfwWindowHint(GLFW_STENCIL_BITS, 8);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    // glfw window creation
    // --------------------
    GLFWwindow* window = glfwCreateWindow(layout.width, layout.height, "公寓场景 · 调试预览", NULL, NULL);
    if (window == NULL)
    {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }

    glfwSetWindowPos(window, layout.x, layout.y);
    glfwSetWindowAspectRatio(window, 5, 3);
    #ifndef CAMERA_P
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    #else
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback_p);
    glfwSetScrollCallback(window, scroll_callback_p);
    #endif
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);


    // glad: load all OpenGL function pointers
    // ---------------------------------------
    if (!gladLoadGL((glfwGetProcAddress)))
    {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return -1;
    }    

    GLFWwindow* debuggerWindow = glfwCreateWindow(layout.panel, layout.height, "物体调试器", nullptr, window);
    if (debuggerWindow == nullptr)
    {
        std::cerr << "Failed to create debugger window" << std::endl;
        glfwTerminate();
        return -1;
    }

    glfwSetWindowPos(debuggerWindow, layout.x + layout.width + 24, layout.y);
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    ImFont* debuggerFont = io.Fonts->AddFontFromFileTTF(
        DEBUGGER_FONT_PATH,
        DEBUGGER_FONT_SIZE,
        nullptr,
        io.Fonts->GetGlyphRangesChineseFull()
    );
    if (debuggerFont == nullptr)
    {
        std::cerr << "Failed to load debugger font: " << DEBUGGER_FONT_PATH << std::endl;
        ImGui::DestroyContext();
        glfwDestroyWindow(debuggerWindow);
        glfwTerminate();
        return -1;
    }

    io.FontDefault = debuggerFont;
    glfwMakeContextCurrent(debuggerWindow);
    if (!ImGui_ImplGlfw_InitForOpenGL(debuggerWindow, true))
    {
        std::cerr << "Failed to initialize ImGui GLFW backend" << std::endl;
        ImGui::DestroyContext();
        glfwDestroyWindow(debuggerWindow);
        glfwTerminate();
        return -1;
    }
    if (!ImGui_ImplOpenGL3_Init("#version 330"))
    {
        std::cerr << "Failed to initialize ImGui OpenGL backend" << std::endl;
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        glfwDestroyWindow(debuggerWindow);
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    //global opengl config
    glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
    glEnable(GL_DEPTH_TEST);


    initSceneFBO();

    auto loader = std::make_unique<Loader>("free_abandoned_apartment.glb",playercam);
    unsigned int skyboxVAO = loadSkyBox();
    unsigned int textureId = loadSkyboxTexture(skyboxpaths);

    //Shader initialize
    Shader skyshader("glsl/skybox.vs","glsl/skybox.fs");
    skyshader.use();
    skyshader.setInt("skybox", 0);

    Shader shader("glsl/load_cube.vs","glsl/load_cube.fs");

    shader.use();
    shader.setFloat("amblightIntensity", 0.3f);
    shader.setFloat("spotLight.constant", 1.0f);
    shader.setFloat("spotLight.linear", 0.09f);
    shader.setFloat("spotLight.quadratic", 0.032f);

    shader.setFloat(
        "spotLight.cutOff",
        glm::cos(glm::radians(10.0f))
    );

    shader.setFloat(
        "spotLight.outerCutOff",
        glm::cos(glm::radians(20.0f))
    );

    Shader crossShader("glsl/cross.vs","glsl/cross.fs","glsl/cross.gs");
    Shader outlineShader("glsl/outline.vs","glsl/outlne.fs");
    // render loop
    // -----------

    std::string currentInteract = "";


    unsigned int emptyVAO;
    glGenVertexArrays(1, &emptyVAO);

    glfwSwapInterval(1);
    lastFrame = static_cast<float>(glfwGetTime());
    int testFrames = 0;
    while (!glfwWindowShouldClose(window) && !glfwWindowShouldClose(debuggerWindow))
    {
        const bool f1Pressed = glfwGetKey(window, GLFW_KEY_F1) == GLFW_PRESS || glfwGetKey(debuggerWindow, GLFW_KEY_F1) == GLFW_PRESS;
        static bool f1WasPressed = false;
        if (f1Pressed && !f1WasPressed)
        {
            debuggerMouseMode = !debuggerMouseMode;
            if (!debuggerMouseMode) glfwFocusWindow(window);
            glfwSetInputMode(
                window,
                GLFW_CURSOR,
                debuggerMouseMode ? GLFW_CURSOR_NORMAL : GLFW_CURSOR_DISABLED
            );
            firstMouse = true;
        }
        f1WasPressed = f1Pressed;

        //Time record
        float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = desktop::smoke ? 1.0f / 60.0f : std::clamp(currentFrame - lastFrame, 0.0001f, 0.05f);
        lastFrame = currentFrame;
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS || glfwGetKey(debuggerWindow, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, true);

        if (!debuggerMouseMode)
        {
            #ifdef CAMERA_P
            processInput_p(window);
            #else
            processInput(window);
            #endif
        }

        glfwMakeContextCurrent(debuggerWindow);
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        glfwMakeContextCurrent(window);

        // render
        // ------
        int outputWidth, outputHeight;
        glfwGetFramebufferSize(window, &outputWidth, &outputHeight);
        glBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);

        glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);

        glEnable(GL_DEPTH_TEST);

        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);

        glClear(
            GL_COLOR_BUFFER_BIT |
            GL_DEPTH_BUFFER_BIT |
            GL_STENCIL_BUFFER_BIT
        );
        
        #ifndef CAMERA_P
        // view/projection transformations
        glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100.0f);
        glm::mat4 view = camera.GetViewMatrix();
        shader.use();
        shader.setFloat("amblightIntensity", 0.3f);
        shader.setMat4("projection", projection);
        shader.setMat4("view", view);
        shader.setVec3("spotLight.position",camera.Position);
        shader.setBool("spotLightEnabled", flash_open);
        shader.setVec3("spotLight.direction",camera.Front);

        outlineShader.use();
        outlineShader.setMat4("projection", projection);
        outlineShader.setMat4("view", view);

        shader.use();
        //std::cout<<"Current:"<<currentInteract<<std::endl;
        if (doormode != IntMODE::KEEP)
            loader->interacts[currentInteract] = doormode == IntMODE::ON ? 1 : 0;
        loader->update(currentFrame);

        JPH::RayCastResult debugHit;
        glm::vec3 rayDirection = camera.Front;
        if (loader->phymachine.ray_cast(camera.Position, rayDirection, 100.0f, debugHit))
        {
            auto hitName = loader->phymachine.StaticMap.find(debugHit.mBodyID);
            if (hitName != loader->phymachine.StaticMap.end())
            {
                loader->selectDebugObject(hitName->second);
            }
            else
            {
                auto dynamicHit = loader->phymachine.DynamicMap.find(debugHit.mBodyID);
                loader->selectDebugObject(
                    dynamicHit == loader->phymachine.DynamicMap.end()
                        ? ""
                        : dynamicHit->second.first
                );
            }
        }
        else
        {
            loader->selectDebugObject("");
        }

        loader->getGlobalMatrix(loader->rootnode);
        drawDebugger(*loader);
        loader->draw(shader,outlineShader,camera);


//         JPH::RayCastResult hit;
//         if (loader->phymachine.ray_cast(
//             camera.Position,
//             camera.Front,
//             10.0f,
//             hit))
//         {
//             auto it  =loader->phymachine.map.find(hit.mBodyID);
//             std::cout << "Hit Body ID: "
//                     << it->second
  
//  << "     Hit distance fraction: "
//                     << hit.mFraction
//                     << "\r";
//         }

        //std::cout<<"X: "<<camera.Position.x <<" Y :"<<camera.Position.y<<" Z: "<<camera.Position.z<<"\r";

        if (loader->choosenNode != nullptr && loader->choosenNode->tag == CONF_TAG::DOOR)
            currentInteract = loader->choosenNode->name;
        skyshader.use();
        drawSkyBox(skyshader, skyboxVAO, textureId,view, projection);

        //渲染FBO到主主窗口
        glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneFBO);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);

        glBlitFramebuffer(
            0, 0, SCR_WIDTH, SCR_HEIGHT,
            0, 0, outputWidth, outputHeight,
            GL_COLOR_BUFFER_BIT,
            GL_NEAREST
        );
        #else
        // view/projection transformations
        glm::mat4 projection = glm::perspective(glm::radians(playercam->Zoom), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100.0f);
        glm::mat4 view = playercam->GetViewMatrix();
        shader.use();
        shader.setFloat("amblightIntensity", 0.3f);
        shader.setMat4("projection", projection);
        shader.setMat4("view", view);
        shader.setVec3("spotLight.position",playercam->Position);
        shader.setBool("spotLightEnabled", flash_open);
        shader.setVec3("spotLight.direction",playercam->Front);

        outlineShader.use();
        outlineShader.setMat4("projection", projection);
        outlineShader.setMat4("view", view);

        shader.use();
        //std::cout<<"Current:"<<currentInteract<<std::endl;
        if (doormode != IntMODE::KEEP)
            loader->interacts[currentInteract] = doormode == IntMODE::ON ? 1 : 0;
        loader->update(currentFrame);
        loader->phymachine.update(deltaTime);
        loader->getGlobalMatrix(loader->rootnode);
        loader->draw(shader,outlineShader,*playercam);


        //         JPH::RayCastResult hit;
        //         if (loader->phymachine.ray_cast(
        //             playercam->Position,
        //             playercam->Front,
        //             10.0f,
        //             hit))
        //         {
        //             auto it  =loader->phymachine.map.find(hit.mBodyID);
        //             std::cout << "Hit Body ID: "
        //                     << it->second
        
        //  << "     Hit distance fraction: "
        //                     << hit.mFraction
        //                     << "\r";
        //         }

        //std::cout<<"X: "<<playercam->Position.x <<" Y :"<<playercam->Position.y<<" Z: "<<playercam->Position.z<<"\r";

        if (loader->choosenNode != nullptr && loader->choosenNode->tag == CONF_TAG::DOOR)
            currentInteract = loader->choosenNode->name;
        skyshader.use();
        drawSkyBox(skyshader, skyboxVAO, textureId,view, projection);

        //渲染FBO到主主窗口
        glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneFBO);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);

        glBlitFramebuffer(
            0, 0, SCR_WIDTH, SCR_HEIGHT,
            0, 0, outputWidth, outputHeight,
            GL_COLOR_BUFFER_BIT,
            GL_NEAREST
        );
        #endif
        // ============================
        // 3. 绘制准星
        // ============================

        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        glViewport(0, 0, outputWidth, outputHeight);

        glDisable(GL_DEPTH_TEST);

        glUseProgram(crossShader.ID);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneColorTexture);

        glUniform1i(
            glGetUniformLocation(crossShader.ID, "screenTexture"),
            0
        );

        glBindVertexArray(emptyVAO);

        glDrawArrays(GL_POINTS, 0, 1);

        glBindVertexArray(0);

        // 恢复深度测试
        glEnable(GL_DEPTH_TEST);
        ImGui::Render();
        if (desktop::smoke && ++testFrames == 12)
        {
            desktop::checkFrame(window);
            auto transform = loader->selectedDebugTransform();
            if (!transform) throw std::runtime_error("No object selected in preview");
            std::cout << "Selected: " << loader->selectedDebugNode->name << std::endl;
            auto original = loader->selectedDebugNode->modelMatrix;
            transform->translation.x += 0.1f;
            loader->getGlobalMatrix(loader->rootnode);
            if (original == loader->selectedDebugNode->modelMatrix)
                throw std::runtime_error("Object edit did not update its matrix");
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        }
        glfwSwapBuffers(window);

        glfwMakeContextCurrent(debuggerWindow);
        int debuggerWidth = 0;
        int debuggerHeight = 0;
        glfwGetFramebufferSize(debuggerWindow, &debuggerWidth, &debuggerHeight);
        glViewport(0, 0, debuggerWidth, debuggerHeight);
        glDisable(GL_DEPTH_TEST);
        glClearColor(0.10f, 0.10f, 0.10f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        if (desktop::smoke && testFrames == 12) desktop::checkFrame(debuggerWindow);
        glfwSwapBuffers(debuggerWindow);

        glfwMakeContextCurrent(window);
        glfwPollEvents();
        //std::cout<<camera.Position.x<<" "<<camera.Position.y<<" "<<camera.Position.z<<"\r";
        //mode clear here
        
        flash_open = false;
        doormode = IntMODE::KEEP;
        playercam->movdir = glm::vec3{0.0f};
    }

    loader.reset();
    glfwMakeContextCurrent(debuggerWindow);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwMakeContextCurrent(window);
    glfwDestroyWindow(debuggerWindow);
    glDeleteVertexArrays(1, &emptyVAO);
    // glfw: terminate, clearing all previously allocated GLFW resources.
    // ------------------------------------------------------------------
    glfwTerminate();
    return 0;
}


int main(int argc, char** argv)
{
    try
    {
        desktop::prepare(argc, argv);
        return render1();
    }
    catch (const std::exception& e)
    {
        std::cerr << "ERROR::" << e.what() << std::endl;
        glfwTerminate();
        return 1;
    }
}
