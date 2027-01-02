#pragma  once
#include <assimp/mesh.h>
#include "shader.h"
#include<glad/gl.h>
#include <GLFW/glfw3.h>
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
#include<ghost.h>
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
    inline bool getKeyPressedThisMoment(int key)//help to detect if a key is pressed for the first time in this frame
    {
        return Keypressedthismoment[key];
    }

    inline bool getKeyPressed(int key)//help to detect if a key is pressed
    {
        return Keypressed[key];
    }

    inline bool getKeyReleased(int key)
    {
        return Keyreleasedthismoment[key];
    }

    inline void setMoveSpeed(float v)//use m/s
    {
        if (v > 10.0f || v < 0.001f)
        {
            std::cout<<"Invalid move speed"<<std::endl;
            return;
        }
        loader->phymachine.player->moveSpeed = v;    
    }

    inline float getRunTime()//get real time(s)
    {
        return currentFrame;
    }

    inline float getDeltaTime() const
    {
        return deltaTime;
    }

    inline std::optional<std::string> FocusedObj()//get choosed object,use for interact
    {
        if (loader->rayChoosenName == "#Empty")return std::nullopt;

        return std::optional<std::string>(loader->rayChoosenName);
    }

    
    inline std::optional<std::string> getFocusedObject()
    {
        return FocusedObj();
    }

    inline void toggleFlashlight()//change mode of spot light
    {
        flash_controller = !flash_controller;
        shader->use();
        shader->setBool("spotLightEnabled", flash_controller);
    }

    inline void setFlashlight(bool enabled)
    {
        flash_controller = enabled;
        shader->use();
        shader->setBool("spotLightEnabled", flash_controller);
    }

    inline bool flashlightEnabled() const
    {
        return flash_controller;
    }

    inline void text(const std::string& text, float screen_X, float screen_Y, const float scale, const glm::vec3 & color = glm::vec3(0.9f,0.9f,0.9f))
    {
        textrender->render(*textshader,text, color, screen_X, screen_Y, scale);
    }

    inline std::vector<std::string> getInteractList()
    {
        return loader->getInteractList();
    }

    inline void setInitialNodeModelMatrix(
        const std::string& nodeName,
        const glm::mat4& modelMatrix
    )
    {
        initialNodeModelMatrixMap[nodeName] = modelMatrix;
    }

    inline void change_door(const std::string& doorname, IntMODE targetMode)
    {
        loader->setDoorState(doorname, targetMode == IntMODE::ON);
    }

    inline void setDoorOpen(const std::string& doorname, bool open)
    {
        loader->setDoorState(doorname, open);
    }

    inline bool toggleDoor(const std::string& doorname)
    {
        return loader->toggleDoorState(doorname);
    }

    inline void change_red()
    {
        loader->change_red(*shader,*lightShader);
    }

    inline glm::vec3 getPos()//get player's position
    {
        return playercam->Position;
    }

    inline glm::vec3 getCameraPosition() const
    {
        return playercam->Position;
    }

    inline glm::vec3 getCameraForward() const
    {
        return playercam->Front;
    }

    inline void change_light()
    {
        loader->lightCollection.change_mode(*playercam);
    }

    inline void change_fog(bool is_open)
    {
        lightShader->use();
        lightShader->setBool("fog_open",is_open);
        shader->use();
        shader->setBool("fog_open", is_open);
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

        updateDep = true;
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

    inline void changeStateofSubWindow(const std::string& photoName,bool is_showed)//用于图片查看,参数为其在场景内注册的物品
    {
        this->photoName = photoName;
        this->SubWindowOpened = is_showed;
    }

    inline void loadPhotoTexture(const std::string& objname, const char* path)
    //加载物品及其放大图片的映射
    //仅允许在game.onStart()中调用
    {
        loader->loadPhotoTexture(objname, path);
    }

    inline void takePhotoNow()
    {
        cameraTaken = true;
    }

    inline ROOMTAG getCamPos()const
    {
        return playercam->room;
    }

    inline int getfps()const
    {
        return fps;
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

    //图片查看窗口控制组件
    std::string photoName = "";
    bool SubWindowOpened = false;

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
    void high_level_processInput(GLFWwindow *window);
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
    std::shared_ptr<playerCamera> playercam = std::make_shared<playerCamera>((glm::vec3(-0.76212f,2.29275f,-7.0)));

    // timing
    float deltaTime = 0.0f;
    float lastFrame = 0.0f;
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
    std::unique_ptr<Shader> ghostShader;
    std::unique_ptr<Shader> geoShader;
    std::unique_ptr<Shader> lightShader;

    //Loader
    std::unique_ptr<Loader> loader = nullptr;
    
    //Ghost
    std::unique_ptr<Ghost>ghost;
    float ghostDistance = 5.5f;
    //VAOs:
    unsigned int skyboxVAO;
    unsigned int textureId;

    //Controller:
    bool flash_controller = false;

    //Scene Saver
    unsigned Scenephoto;
    bool cameraTaken = false;
    
    //Lighting controller
    bool updateDep = true;

    //性能与设置
    bool highQuality = false;
    int fps = 0;

    //加载用
    unsigned int loadingFBO;
    GLFWwindow* loadingWindow = nullptr;
    std::thread loadingThread;
    std::atomic<bool>is_loading = false;
    int loadingWidth,loadingHeight;
    ~gameEngine()
    {
        is_loading.store(true,std::memory_order_relaxed);
        if (loadingThread.joinable())
            loadingThread.join();
        if (loadingWindow)
        {
            glfwDestroyWindow(loadingWindow);
            loadingWindow = nullptr;
        }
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
        shader->setFloat("amblightIntensity", 0.0f);
        shader->setVec3("lightIntensity", 1.5f,1.5f,1.5f);
        shader->setBool("fog_open",false);
        shader->setFloat(
            "spotLight.cutOff",
            glm::cos(glm::radians(10.0f))
        );

        shader->setFloat(
            "spotLight.outerCutOff",
            glm::cos(glm::radians(20.0f))
        );
        shader->setBool("red_only", false);
        
        lightShader->use();
        lightShader->setFloat("spotLight.constant", 1.0f);
        lightShader->setFloat("spotLight.linear", 0.09f);
        lightShader->setFloat("spotLight.quadratic", 0.032f);
        lightShader->setBool("fog_open", false);
        lightShader->setFloat("amblightIntensity", 0.1f);
        lightShader->setVec3("lightIntensity", 15.0f,15.0f,15.0f);
        lightShader->setFloat(
            "spotLight.cutOff",
            glm::cos(glm::radians(10.0f))
        );

        lightShader->setFloat(
            "spotLight.outerCutOff",
            glm::cos(glm::radians(20.0f))
        );
        lightShader->setBool("red_only", false);

        textshader->use();
        //正交矩阵
        glm::mat4 projection = glm::ortho(0.0f, (float)SCR_WIDTH, 0.0f, (float)SCR_HEIGHT);
        textshader->setMat4("projection", projection);
        textshader->setInt("text", 0);
    }

    gameEngine(unsigned int scr_width = SCR_WIDTH, unsigned int scr_height = SCR_HEIGHT)
    {
        instance = this;
        pframebuffer_size_callback = framebuffer_size_callback_static;
        pmouse_callback = mouse_callback_static;
        pscroll_callback = scroll_callback_static;

        //initialize engine
        glfwInit();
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
        GLFWwindow* pwindow = glfwCreateWindow(scr_width, scr_height, "MainWindow", NULL, NULL);
        window = pwindow;
        if (pwindow == NULL)
        {
            std::cout << "Failed to create GLFW window" << std::endl;
            glfwTerminate();
            throw;
        }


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
        glfwSetInputMode(pwindow, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

        // glad: load all OpenGL function pointers
        // ---------------------------------------
        if (!gladLoadGL((glfwGetProcAddress)))
        {
            std::cout << "Failed to initialize GLAD" << std::endl;
            throw;
        }

        initloadingFBO();
        glfwHideWindow(pwindow);
        loadingWindow = glfwCreateWindow(
            scr_width,
            scr_height,
            "Loading",
            NULL,
            pwindow
        );
        if (loadingWindow == NULL)
        {
            std::cout << "Failed to create loading window" << std::endl;
            throw;
        }

        loadingThread = std::thread(
            [loadingWindow = loadingWindow,
            width = loadingWidth,
            height = loadingHeight,
            &is_loading = is_loading,
            loadingFBO = loadingFBO
            ]()mutable
        {
            glfwMakeContextCurrent(loadingWindow);
            if (!gladLoadGL((glfwGetProcAddress)))
            {
                std::cerr << "Failed to initialize loading window GL" << std::endl;
                glfwMakeContextCurrent(NULL);
                return;
            }
            glfwSetInputMode(loadingWindow, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
            glfwSwapInterval(1);

            width = width <= SCR_WIDTH ? width : SCR_WIDTH;
            height = height <= SCR_HEIGHT ? height : SCR_HEIGHT;
            auto dstX0 = (SCR_WIDTH - width) / 2;
            auto dstX1 = dstX0 + width;
            auto dstY0 = (SCR_HEIGHT - height) / 2;
            auto dstY1 = dstY0 + height;
            
            Shader textShader_L("glsl/text.vs","glsl/text.fs");
            textRender textRender_L;
            glm::mat4 projection = glm::ortho(0.0f, (float)SCR_WIDTH, 0.0f, (float)SCR_HEIGHT);
            textShader_L.use();
            textShader_L.setMat4("projection", projection);
            textShader_L.setInt("text", 0);
            while (!glfwWindowShouldClose(loadingWindow) &&
                   !is_loading.load(std::memory_order_relaxed))
            {
                glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, loadingFBO);
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
                glBlitFramebuffer(
                    0, 0, width, height,
                    dstX0, dstY0, dstX1, dstY1,
                    GL_COLOR_BUFFER_BIT,
                    GL_NEAREST
                );
                
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
                glDisable(GL_DEPTH_TEST);
                textRender_L.render(textShader_L, "Powered by", glm::vec3(1.0f,1.0f,1.0f), 1025, 300, 1.0f);
                textRender_L.render(textShader_L, "UnRIO-Engine", glm::vec3(1.0f,1.0f,1.0f), 1280, 300, 2.0f);
                glfwSwapBuffers(loadingWindow);
            }

            glfwMakeContextCurrent(NULL);
        });

        glfwMakeContextCurrent(pwindow);

        skyshader = std::make_unique<Shader>(
            "glsl/skybox.vs",
            "glsl/skybox.fs"
        );
        shader = std::make_unique<Shader>(
            "glsl/load_cube.vs",
            "glsl/load_cube.fs"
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
        ghostShader = std::make_unique<Shader>(
            "glsl/ghost.vs",
            "glsl/ghost.fs"
        );
        geoShader = std::make_unique<Shader>(
            "glsl/lightdefer.vs",
            "glsl/lightdefer.fs"
        );
        lightShader = std::make_unique<Shader>(
            "glsl/light_cube_for_defer.vs",
            "glsl/light_cube_for_defer.fs"
        );

        //提前初始化textShader
        textshader = std::make_unique<Shader>(
            "glsl/text.vs",
            "glsl/text.fs"
        );
        textrender = std::make_unique<textRender>();

        initSceneFBO();

        //天空盒和文字渲染初始化
        skyboxVAO = loadSkyBox();
        textureId = loadSkyboxTexture(skyboxpaths);
        glGenVertexArrays(1, &emptyVAO);
        
        
        staticShaderConfig();
    }

    void showFBO(const std::string& photoname)
    {
        auto iter = loader->photoFBO.find(photoname);
        if (iter == loader->photoFBO.end())return;

        auto[width,height,FBO] = iter->second;
        glBindFramebuffer(GL_READ_FRAMEBUFFER,FBO);
        width = width <= SCR_WIDTH ? width : SCR_WIDTH;
        height = height <= SCR_HEIGHT ? height : SCR_HEIGHT;
        auto dstX0 = (SCR_WIDTH - width) / 2;
        auto dstX1 = dstX0 + width;
        auto dstY0 = (SCR_HEIGHT - height) / 2;
        auto dstY1 = dstY0 + height;
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);
                    glBlitFramebuffer(
                0, 0, width, height,
                dstX0,dstY0,dstX1,dstY1,
                GL_COLOR_BUFFER_BIT,
                GL_NEAREST
            );
    }

    void active(gameConfig& game)
    {
        //Config before load resource
        game.loadConfig(*this);
        //Config after load resource
        loader = std::make_unique<Loader>(
            "free_abandoned_apartment.glb",
            playercam,
            *shader,
            initialNodeModelMatrixMap
        );
        loader->lightCollection.init();

        ghost = std::make_unique<Ghost>();
        game.onStart(*this);
        loader->bindPhotoTexture("Ghost", Scenephoto);
        loader->loadPhotoTexture("", "skybox/front.png");
        is_loading.store(true,std::memory_order_relaxed);
        loadingThread.join();
        glfwDestroyWindow(loadingWindow);
        loadingWindow = nullptr;
        glfwMakeContextCurrent(window);
        glfwShowWindow(window);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
        glfwSwapBuffers(window);
        while (!glfwWindowShouldClose(window))
        {
            //Time record
            currentFrame = static_cast<float>(glfwGetTime());
            deltaTime = currentFrame - lastFrame;
            lastFrame = currentFrame;
            fps = 1 / deltaTime;

            #ifdef CAMERA_P
            high_level_processInput(window);
            #else
            processInput(window);
            #endif

            // render
            // ------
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

            //渲染FBO到主主窗口
            glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneFBO);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);

            glBlitFramebuffer(
                0, 0, 2000, 1200,
                0, 0, 2000, 1200,
                GL_COLOR_BUFFER_BIT,
                GL_NEAREST
            );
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

            geoShader->use();
            geoShader->setMat4("view", view);
            geoShader->setMat4("projection", projection);

            lightShader->use();
            lightShader->setVec3("spotLight.position",playercam->Position);
            lightShader->setBool("spotLightEnabled", flash_controller);
            lightShader->setVec3("spotLight.direction",playercam->Front);
            lightShader->setVec3("camPos",playercam->Position);

            outlineShader->use();
            outlineShader->setMat4("projection", projection);
            outlineShader->setMat4("view", view);
            ghostShader->use();
            ghostShader->setMat4("projection", projection);
            ghostShader->setMat4("view", view);

            shader->use();
            //std::cout<<"Current:"<<currentInteract<<std::endl;

            loader->update(currentFrame);//update time

            loader->phymachine.update(deltaTime);
            
            
            loader->getRay(*playercam);

            // top-level game logic runs after the current frame's ray target is refreshed
            

            loader->getGlobalMatrix(loader->rootnode);
            loader->draw_defer(*shader,*geoShader,*lightShader,*outlineShader,*playercam,updateDep);
            ghost->updatePos(*playercam, ghostDistance - currentFrame * ghost->ghostspeed);

            game.onUpdate(*this);
            playercam->updateCameraPosition();

            if (cameraTaken)
            {
                if (loader->phymachine.shouldShow(ghost->getPos()))
                    ghost->draw(*ghostShader);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneFBO);
                glBindTexture(GL_TEXTURE_2D, Scenephoto);
                glCopyTexSubImage2D(
                    GL_TEXTURE_2D,
                    0,
                    0,
                    0,
                    (SCR_WIDTH - PHOTO_WIDTH) / 2,
                    (SCR_HEIGHT - PHOTO_HEIGHT) / 2,
                    PHOTO_WIDTH,
                    PHOTO_HEIGHT
                );
                glBindTexture(GL_TEXTURE_2D, 0);

                glBindFramebuffer(GL_FRAMEBUFFER,sceneFBO);
            }

            
            
            std::ostringstream caminfo;
            caminfo<<" X: "<<playercam->Position.x<<" Y: "<<playercam->Position.y<<" Z: "<<playercam->Position.z;
            
//            textrender->render(*textshader,caminfo.str(),glm::vec3(0.9f,0.9f,0.9f),60.0f,1150.0f,0.5f);
            
            if (loader->choosenNode != nullptr)
                currentInteract = loader->choosenNode->name;
            skyshader->use();
            drawSkyBox(*skyshader, skyboxVAO, textureId,view, projection);

            //渲染FBO到主主窗口
            glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneFBO);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);

            glBlitFramebuffer(
                0, 0, 2000, 1200,
                0, 0, 2000, 1200,
                GL_COLOR_BUFFER_BIT,
                GL_NEAREST
            );
            #endif

            
            // 绘制准星
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, 2000, 1200);

            glDisable(GL_DEPTH_TEST);
            //textrender.render(textshader, "Hello world", glm::vec3(1.0f,1.0f,1.0f), 25.0f, 25.0f, 1.0f);

            glUseProgram(crossShader->ID);

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, sceneColorTexture);

            glBindVertexArray(emptyVAO);
            
            glDrawArrays(GL_POINTS, 0, 1);

            glBindVertexArray(0);

            // 恢复深度测试
            glEnable(GL_DEPTH_TEST);

            if (SubWindowOpened)
                showFBO(photoName);

            if (cameraTaken)
            {
                glClearColor(1.0f, 1.0f, 1.0f, 1.0f);

                glClear(
                    GL_COLOR_BUFFER_BIT |
                    GL_DEPTH_BUFFER_BIT |
                    GL_STENCIL_BUFFER_BIT
                );
            }
            

            // glfw: swap buffers and poll IO events (keys pressed/released, mouse moved etc.)
            // -------------------------------------------------------------------------------
            glfwSwapBuffers(window);
            glfwPollEvents();
            //std::cout<<camera.Position.x<<" "<<camera.Position.y<<" "<<camera.Position.z<<"\r";
            
            playercam->movdir = glm::vec3{0.0f};
            this->SubWindowOpened = false;
            this->cameraTaken = false;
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

        // 创建颜色纹理和摄像机底片
        glGenTextures(1, &sceneColorTexture);
        glGenTextures(1,&Scenephoto);

        glBindTexture(GL_TEXTURE_2D,Scenephoto);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_RGBA8,
            PHOTO_WIDTH, PHOTO_HEIGHT,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            nullptr
        );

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
            SCR_WIDTH,SCR_HEIGHT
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
            std::cerr << "Scene FBO is incomplete!" << std::endl;
        }

        // 解绑
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void initloadingFBO()
    {
        glGenFramebuffers(1,&loadingFBO);
        glBindFramebuffer(GL_FRAMEBUFFER,loadingFBO);
        unsigned int textureID;
        glGenTextures(1,&textureID);
        glBindTexture(GL_TEXTURE_2D,textureID);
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
         stbi_set_flip_vertically_on_load(true);
         int nrChannels;
        unsigned char *data = stbi_load("loading.png", &loadingWidth, &loadingHeight, &nrChannels, 0);
        int format;
        if (nrChannels == 1)
            format = GL_RED;
        else if (nrChannels == 3)
            format = GL_RGB;
        else if (nrChannels == 4)
            format = GL_RGBA;
        else
        {
            std::cerr << "Unsupported image format!" << std::endl;
            stbi_image_free(data);
            return;
        }

        if (data)
            glTexImage2D(GL_TEXTURE_2D, 0, format, loadingWidth, loadingHeight, 0, format, GL_UNSIGNED_BYTE, data);

        if (loadingWidth > SCR_WIDTH || loadingHeight > SCR_HEIGHT)
            std::cout<<"Warning: "<<loadingWidth<<" x "<<loadingHeight<<" overtake the default screen"<<std::endl;

        glGenerateMipmap(GL_TEXTURE_2D);
        stbi_set_flip_vertically_on_load(false);
        stbi_image_free(data);

        // 将颜色纹理绑定到 FBO 的颜色附件
        glFramebufferTexture2D(
            GL_FRAMEBUFFER,
            GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_2D,
            textureID,
            0
        );

        // 检查 FBO
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            std::cerr << "Scene FBO is incomplete!" << std::endl;
        }

        // 解绑
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }   
};