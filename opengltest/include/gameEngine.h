#pragma  once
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
#include <memory>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include<loader.h>
#include<skybox.h>
#include<textrender.h>
#include<bitset>
#include<optional>
#include<string>
#include<vector>
#include<unordered_map>
#define CAMERA_P

// settings
enum class IntMODE 
{
    ON,
    OFF,
    KEEP
};

// camera


//controller

// process all input: query GLFW whether relevant keys are pressed/released this frame and react accordingly
// ---------------------------------------------------------------------------------------------------------


class gameEngine;

class gameConfig
{
    public:
    virtual ~gameConfig() = default;
    virtual void onUpdate(gameEngine& engine) {}
    virtual void onStart(gameEngine& engine) {}
    virtual void loadConfig(gameEngine& engine) {}
};

class gameEngine
{
    public:
    bool getKeyPressedThisMoment(int key)//help to detect if a key is pressed for the first time in this frame
    {
        return Keypressedthismoment[key];
    }

    bool getKeyPressed(int key)//help to detect if a key is pressed
    {
        return Keypressed[key];
    }

    bool getKeyReleased(int key)
    {
        return Keyreleasedthismoment[key];
    }

    float getRunTime() // Elapsed simulation time in seconds, excluding pauses.
    {
        return currentFrame;
    }

    float getDeltaTime() const
    {
        return deltaTime;
    }

    std::optional<std::string> FocusedObj()//get choosed object,use for interact
    {
        if (loader->rayChoosenName == "#Empty")return std::nullopt;

        return std::optional<std::string>(loader->rayChoosenName);
    }

    std::optional<std::string> getFocusedObject()
    {
        return FocusedObj();
    }

    void toggleFlashlight()//change mode of spot light
    {
        flash_controller = !flash_controller;
        shader->use();
        shader->setBool("spotLightEnabled", flash_controller);
    }

    void setFlashlight(bool enabled)
    {
        flash_controller = enabled;
        shader->use();
        shader->setBool("spotLightEnabled", flash_controller);
    }

    bool flashlightEnabled() const
    {
        return flash_controller;
    }

    void text(const std::string& text, float screen_X, float screen_Y, const float scale, const glm::vec3 & color = glm::vec3(0.9f,0.9f,0.9f))
    {
        textrender->render(*textshader,text, color, screen_X, screen_Y, scale);
    }

    std::vector<std::string> getInteractList()
    {
        return loader->getInteractList();
    }

    void setInitialNodeModelMatrix(
        const std::string& nodeName,
        const glm::mat4& modelMatrix
    )
    {
        initialNodeModelMatrixMap[nodeName] = modelMatrix;
    }

    void change_door(const std::string& doorname, IntMODE targetMode)
    {
        loader->setDoorState(doorname, targetMode == IntMODE::ON);
    }

    void setDoorOpen(const std::string& doorname, bool open)
    {
        loader->setDoorState(doorname, open);
    }

    bool toggleDoor(const std::string& doorname)
    {
        return loader->toggleDoorState(doorname);
    }

    void change_red()
    {
        loader->change_red(*shader);
    }

    glm::vec3 getPos()//get player's position
    {
        return playercam->Position;
    }

    glm::vec3 getCameraPosition() const
    {
        return playercam->Position;
    }

    glm::vec3 getCameraForward() const
    {
        return playercam->Front;
    }

    void change_light()
    {
        if (!loader->lightCollection.sorter.empty())
            loader->lightCollection.change_mode(playercam->Position);
    }

    bool toggleLight(const std::string& lightName)
    {
        auto found = loader->lightCollection.controller.find(lightName);
        if (found == loader->lightCollection.controller.end())
            return false;
        found->second.second = !found->second.second;
        return true;
    }

    bool get_obj(float distance)
    //Use after 'FocusedObj()'
    //when got it successfully,return true;return false when the object is too far from the camera,
    //the max distance is configured by arg.
    {
        JPH::RayCastResult result;
        if (!loader->phymachine.ray_cast(playercam->Position, playercam->Front, distance,result))
            return false;
        auto iter = loader->phymachine.DynamicMap.find(result.mBodyID);
        if (iter == loader->phymachine.DynamicMap.end())
        {
            std::cout<<"Error:"<< "Choosen object is not allowed for getting,name:"<<loader->phymachine.StaticMap[result.mBodyID]<<std::endl;
            return false;
        }

        if (!loader->setShowState(iter->second.first, true))
            return false;
        return true;
    }

    bool setMoveMode(float distance)
    {
        JPH::RayCastResult result;
        if (!loader->phymachine.ray_cast(playercam->Position, playercam->Front, distance,result))
            return false;
        auto iter = loader->phymachine.DynamicMap.find(result.mBodyID);
        if (iter == loader->phymachine.DynamicMap.end())
        {
            std::cout<<"Error:"<< "Choosen object is not allowed for getting,name:"<<loader->phymachine.StaticMap[result.mBodyID]<<std::endl;
            return false;
        }
        loader->setMoveState(iter->second.first);
        return true;
    }
    private:
    std::bitset<512> Keypressed;
    std::bitset<512> Keypressedthismoment;//在此帧第一次被按下
    std::bitset<512> Keyreleasedthismoment;
    //回调函数指针
    void (*pframebuffer_size_callback)(GLFWwindow* window, int width, int height);
    void (*pmouse_callback)(GLFWwindow* window, double xpos, double ypos);
    void (*pscroll_callback)(GLFWwindow* window, double xoffset, double yoffset);
    std::unordered_map<std::string, glm::mat4> initialNodeModelMatrixMap;

    inline static gameEngine* instance = nullptr;

    static void framebuffer_size_callback_static(GLFWwindow* window, int width, int height)
    {
        if (instance)
            instance->framebuffer_size_callback(window, width, height);
    }

    static void mouse_callback_static(GLFWwindow* window, double xpos, double ypos)
    {
        if (instance)
            instance->mouse_callback(window, xpos, ypos);
    }

    static void scroll_callback_static(GLFWwindow* window, double xoffset, double yoffset)
    {
        if (instance)
            instance->scroll_callback(window, xoffset, yoffset);
    }

    static void mouse_callback_p_static(GLFWwindow* window, double xpos, double ypos)
    {
        if (instance)
            instance->mouse_callback_p(window, xpos, ypos);
    }

    static void scroll_callback_p_static(GLFWwindow* window, double xoffset, double yoffset)
    {
        if (instance)
            instance->scroll_callback_p(window, xoffset, yoffset);
    }

    void processInput(GLFWwindow *window);
    unsigned int loadTexture(const char *path);
    void framebuffer_size_callback(GLFWwindow* window, int width, int height);
    void processInput_p(GLFWwindow *window);
    bool paused = false;
    void togglePause();
    void presentScene(int width, int height);
    void drawPausePanel(int width, int height);
    void high_level_processInput(GLFWwindow *window);
    void applyMovementInput(const std::bitset<512>& keys);
    void mouse_callback(GLFWwindow* window, double xposIn, double yposIn);
    void scroll_callback_p(GLFWwindow* window, double xoffset, double yoffset);
    void mouse_callback_p(GLFWwindow* window, double xposIn, double yposIn);
    void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);

    public:
    
    Camera camera = Camera(glm::vec3(0.0f, 0.0f, 3.0f));
    float lastX = SCR_WIDTH / 2.0f;
    float lastY = SCR_HEIGHT / 2.0f;
    bool firstMouse = true;

    //window pointer
    GLFWwindow* window;

    //Player camera
    std::shared_ptr<playerCamera> playercam = std::make_shared<playerCamera>(glm::vec3(-1.25f, 1.4f, -7.0f), glm::vec3(0, 1, 0), 0.0f);

    // timing
    float deltaTime = 0.0f;
    double lastFrame = 0.0;
    float currentFrame = 0.0f;

    //射线检测命中的物体
    std::string currentInteract = "";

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

    //FBO
    GLuint sceneFBO;
    GLuint sceneColorTexture;
    GLuint sceneDepthRBO;

    //textrender
    unsigned int emptyVAO;
    std::unique_ptr<textRender> textrender;

    //shaders
    std::unique_ptr<Shader> skyshader;
    std::unique_ptr<Shader> shader;
    std::unique_ptr<Shader> textshader;
    std::unique_ptr<Shader> crossShader;
    std::unique_ptr<Shader> outlineShader;

    //Loader
    std::unique_ptr<Loader> loader = nullptr;
    
    //VAOs:
    unsigned int skyboxVAO;
    unsigned int textureId;

    //Controller:
    bool flash_controller = false;

    ~gameEngine()
    {
        loader.reset();
        glDeleteVertexArrays(1, &emptyVAO);
        if (instance == this)
            instance = nullptr;
        // glfw: terminate, clearing all previously allocated GLFW resources.
        // ------------------------------------------------------------------
        glfwTerminate();
    }

    void staticShaderConfig()
    {
        skyshader->use();
        skyshader->setInt("skybox", 0);

        shader->use();
        shader->setFloat("spotLight.constant", 1.0f);
        shader->setFloat("spotLight.linear", 0.09f);
        shader->setFloat("spotLight.quadratic", 0.032f);
        shader->setFloat("amblightIntensity", 0.3f);
        shader->setVec3("lightIntensity", 0.1f,0.1f,0.1f);
        shader->setFloat(
            "spotLight.cutOff",
            glm::cos(glm::radians(10.0f))
        );

        shader->setFloat(
            "spotLight.outerCutOff",
            glm::cos(glm::radians(20.0f))
        );
        shader->setBool("red_only", false);
        textshader->use();
        //正交矩阵
        glm::mat4 projection = glm::ortho(0.0f, (float)SCR_WIDTH, 0.0f, (float)SCR_HEIGHT);
        glUniformMatrix4fv(glGetUniformLocation(textshader->ID, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        textshader->setInt("text", 0);
    }

    gameEngine(unsigned int scr_width = SCR_WIDTH, unsigned int scr_height = SCR_HEIGHT)
    {
        instance = this;
        pframebuffer_size_callback = framebuffer_size_callback_static;
        pmouse_callback = mouse_callback_static;
        pscroll_callback = scroll_callback_static;

        //initialize engine
        if (!glfwInit()) throw std::runtime_error("GLFW initialization failed");
        if (desktop::smoke) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        desktop::Layout layout(false, scr_width, scr_height);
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
        GLFWwindow* pwindow = glfwCreateWindow(layout.width, layout.height, "公寓场景 · 引擎", NULL, NULL);
        window = pwindow;
        if (pwindow == NULL)
        {
            std::cout << "Failed to create GLFW window" << std::endl;
            glfwTerminate();
            throw std::runtime_error("OpenGL 3.3 initialization failed");
        }

        glfwSetWindowPos(window, layout.x, layout.y);
        glfwSetWindowAspectRatio(window, 5, 3);
        #ifndef CAMERA_P
        
        glfwMakeContextCurrent(window);
        glfwSetFramebufferSizeCallback(window, pframebuffer_size_callback);
        glfwSetCursorPosCallback(window, pmouse_callback);
        glfwSetScrollCallback(window, pscroll_callback);
        #else
        pmouse_callback = mouse_callback_p_static;
        pscroll_callback = scroll_callback_p_static;
        glfwMakeContextCurrent(pwindow);
        glfwSetFramebufferSizeCallback(pwindow, pframebuffer_size_callback);
        glfwSetCursorPosCallback(pwindow, pmouse_callback);
        glfwSetScrollCallback(pwindow, pscroll_callback);
        #endif
            // tell GLFW to capture our mouse
        if (!desktop::smoke) glfwSetInputMode(pwindow, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

        // glad: load all OpenGL function pointers
        // ---------------------------------------
        if (!gladLoadGL((glfwGetProcAddress)))
        {
            std::cout << "Failed to initialize GLAD" << std::endl;
            throw std::runtime_error("OpenGL 3.3 initialization failed");
        }

        skyshader = std::make_unique<Shader>(
            "glsl/skybox.vs",
            "glsl/skybox.fs"
        );
        shader = std::make_unique<Shader>(
            "glsl/load_cube.vs",
            "glsl/load_cube.fs"
        );
        textshader = std::make_unique<Shader>(
            "glsl/text.vs",
            "glsl/text.fs"
        );
        crossShader = std::make_unique<Shader>(
            "glsl/cross.vs",
            "glsl/cross.fs",
            "glsl/cross.gs"
        );
        outlineShader = std::make_unique<Shader>(
            "glsl/outline.vs",
            "glsl/outlne.fs"
        );

        initSceneFBO();

        //天空盒和文字渲染初始化
        skyboxVAO = loadSkyBox();
        textureId = loadSkyboxTexture(skyboxpaths);
        glGenVertexArrays(1, &emptyVAO);
        textrender = std::make_unique<textRender>();
        
        staticShaderConfig();
    }

    void active(gameConfig& game)
    {
        game.loadConfig(*this);
        loader = std::make_unique<Loader>(
            "free_abandoned_apartment.glb",
            playercam,
            *shader,
            initialNodeModelMatrixMap
        );
        game.onStart(*this);
        glfwSwapInterval(1);
        lastFrame = glfwGetTime();
        glfwSetKeyCallback(window, [](GLFWwindow* w, int key, int, int action, int) {
            if (action != GLFW_PRESS) return;
            if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(w, GLFW_TRUE);
            if (key == GLFW_KEY_P && instance) instance->togglePause();
            if (key == GLFW_KEY_SPACE && instance && !instance->paused)
                instance->loader->phymachine.player->jumpRequested = true;
        });
        int testFrames = 0;
        while (!glfwWindowShouldClose(window))
        {
            #ifdef CAMERA_P
            high_level_processInput(window);
            #else
            processInput(window);
            #endif

            // render
            // ------
            int outputWidth, outputHeight;
            glfwGetFramebufferSize(window, &outputWidth, &outputHeight);
            if (paused)
            {
                // Keep the last completed scene intact, including during window resizes.
                presentScene(outputWidth, outputHeight);
                drawPausePanel(outputWidth, outputHeight);
                glfwSwapBuffers(window);
                glfwWaitEvents();
                continue;
            }
            const double now = glfwGetTime();
            deltaTime = desktop::smoke ? 1.0f / 60.0f : std::clamp(float(now - lastFrame), 0.0001f, 0.05f);
            lastFrame = now;
            currentFrame += deltaTime;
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
            shader->use();
            shader->setMat4("projection", projection);
            shader->setMat4("view", view);
            shader->setVec3("spotLight.position",camera.Position);
            shader->setBool("spotLightEnabled", flash_open);
            shader->setVec3("spotLight.direction",camera.Front);

            outlineShader->use();
            outlineShader->setMat4("projection", projection);
            outlineShader->setMat4("view", view);

            shader->use();
            //std::cout<<"Current:"<<currentInteract<<std::endl;
            if (doormode != IntMODE::KEEP)
                loader->setDoorState(currentInteract, doormode == IntMODE::ON);
            loader->update(currentFrame);
            loader->getGlobalMatrix(loader->rootnode);
            loader->draw(*shader,*outlineShader,camera);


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

            if (loader->choosenNode != nullptr)
                currentInteract = loader->choosenNode->name;
            skyshader->use();
            drawSkyBox(*skyshader, skyboxVAO, textureId,view, projection);
            #else
            // view/projection transformations
            glm::mat4 projection = glm::perspective(glm::radians(playercam->Zoom), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100.0f);
            glm::mat4 view = playercam->GetViewMatrix();
            shader->use();
            shader->setMat4("projection", projection);
            shader->setMat4("view", view);
            shader->setVec3("spotLight.position",playercam->Position);
            shader->setBool("spotLightEnabled", flash_controller);
            shader->setVec3("spotLight.direction",playercam->Front);
            shader->setVec3("camPos",playercam->Position);
            outlineShader->use();
            outlineShader->setMat4("projection", projection);
            outlineShader->setMat4("view", view);

            shader->use();
            //std::cout<<"Current:"<<currentInteract<<std::endl;

            loader->update(currentFrame);//update time

            loader->phymachine.update(deltaTime);
            
            
            loader->getRay(*playercam);

            // top-level game logic runs after the current frame's ray target is refreshed
            

            loader->getGlobalMatrix(loader->rootnode);
            loader->draw(*shader,*outlineShader,*playercam);
            glDisable(GL_DEPTH_TEST);
            game.onUpdate(*this);
            glEnable(GL_DEPTH_TEST);
            std::ostringstream caminfo;
            caminfo<<" X: "<<playercam->Position.x<<" Y: "<<playercam->Position.y<<" Z: "<<playercam->Position.z;
            
//            textrender->render(*textshader,caminfo.str(),glm::vec3(0.9f,0.9f,0.9f),60.0f,1150.0f,0.5f);
            
            if (loader->choosenNode != nullptr)
                currentInteract = loader->choosenNode->name;
            skyshader->use();
            drawSkyBox(*skyshader, skyboxVAO, textureId,view, projection);
            #endif

            presentScene(outputWidth, outputHeight);
            // 绘制准星
            //textrender.render(textshader, "Hello world", glm::vec3(1.0f,1.0f,1.0f), 25.0f, 25.0f, 1.0f);

            glUseProgram(crossShader->ID);

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, sceneColorTexture);

            glUniform1i(
                glGetUniformLocation(crossShader->ID, "screenTexture"),
                0
            );

            glBindVertexArray(emptyVAO);
            
            glDrawArrays(GL_POINTS, 0, 1);

            glBindVertexArray(0);

            // 恢复深度测试
            glEnable(GL_DEPTH_TEST);
            // glfw: swap buffers and poll IO events (keys pressed/released, mouse moved etc.)
            // -------------------------------------------------------------------------------
            if (desktop::smoke && ++testFrames == 12)
            {
                desktop::checkFrame(window);
                const auto target = getFocusedObject();
                std::cout << "Focused: " << target.value_or("none") << std::endl;
                if (!target || !toggleDoor(*target)) throw std::runtime_error("Entrance interaction failed");
                toggleFlashlight();
                // Test two jumps while the door opens, including an extra press in midair.
                const float floorY = getPos().y;
                // Advance the animation in simulated time, then walk through the doorway.
                for (int tick = 0; tick < 180; ++tick) {
                    loader->update(currentFrame + tick / 60.0f);
                    loader->getGlobalMatrix(loader->rootnode);
                    // Check actual displacement on the flat approach to the doorway.
                    std::bitset<512> keys;
                    keys[GLFW_KEY_W] = tick >= 135;
                    keys[GLFW_KEY_LEFT_SHIFT] = tick == 134 || tick == 136;
                    keys[GLFW_KEY_RIGHT_SHIFT] = tick == 138;
                    applyMovementInput(keys);
                    if (tick == 0 || tick == 32 || tick == 67)
                        loader->phymachine.player->jumpRequested = true;
                    const float startX = getPos().x;
                    loader->phymachine.update(1.0f / 60.0f);
                    // At 60 Hz the 0.5 m jump reaches its sampled apex after 19 steps.
                    if ((tick == 18 || tick == 85) && glm::abs(getPos().y - floorY - 0.5f) > 0.01f)
                        throw std::runtime_error("Jump failed");
                    if ((tick == 66 || tick == 133) && glm::abs(getPos().y - floorY) > 0.01f)
                        throw std::runtime_error("Landing or airborne jump rejection failed");
                    if (tick >= 134 && tick <= 139)
                    {
                        constexpr float expectedSpeed[] = {0.0f, 3.0f, 5.0f, 3.0f, 5.0f, 3.0f};
                        if (glm::abs(getPos().x - startX - expectedSpeed[tick - 134] / 60.0f) > 0.001f)
                            throw std::runtime_error("Walk/run transition failed");
                    }
                }
                std::cout << "Position after entry: " << glm::to_string(getPos()) << std::endl;
                if (!(getPos().x > 0.3f && getPos().y > 0.8f && flashlightEnabled()))
                    throw std::runtime_error("Entrance walkthrough failed");
                glfwSetWindowShouldClose(window, GLFW_TRUE);
            }
            glfwSwapBuffers(window);
            glfwPollEvents();
            //std::cout<<camera.Position.x<<" "<<camera.Position.y<<" "<<camera.Position.z<<"\r";
            
            playercam->movdir = glm::vec3{0.0f};
        }
    }

    void active()
    {
        gameConfig defaultGame;
        active(defaultGame);
    }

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
};