#pragma  once
#include <glm/fwd.hpp>
#include<fstream>
#include<sstream>
#include<engine.h>



template<typename T>
class config_v
{
    public:

    std::string name = "ARCH_Door_Bath_36";

    bool is_opened = false;

    config_v() = default;

    config_v(const std::string& s):name(s){}

    glm::mat4 change_mode(float currenttime)
    {
        return static_cast<T*>(this)->change_mode(currenttime);
    }

    virtual ~config_v()
    {
        
    }

    glm::mat4 initialize_mode()
    {
        return static_cast<T*>(this)->initialize_mode();
    }
};

class static_config : public config_v<static_config>
{
    public:
    static_config() = default;

    glm::mat4 initialize_mode()const
    {
        return glm::mat4{1.0f};
    }

    glm::mat4 change_mode(float currenttime)
    {
        return glm::mat4{1.0f};
    }
};

class door_config : public config_v<door_config>
{
    private:
    float close_ro = 45.0f;
    float open_ro = -50.0f;
    float time_cost = 0.5;
    float begin;
    bool is_called = false,is_finished = false;
    

    public:
    
    door_config(const char* door_config_path, const std::string& name):config_v<door_config>(name)
    {
        std::ifstream input(door_config_path);
        std::string line;
        bool isFinished = false;
        while(std::getline(input,line))
        {
            std::istringstream strinput(line);
            std::string n;
            strinput>>n;
            if (n != name) continue;
            strinput>>open_ro>>close_ro;
            isFinished = true;
        }
        if (!isFinished)std::cout<<"Check for door: "<<name<<std::endl;
        input.close();
    }
    
    door_config() = default;

    glm::mat4 initialize_mode()const
    {
        return glm::rotate(glm::mat4(1.0f),glm::radians(close_ro),glm::vec3(0.0f, 1.0f, 0.0f));
    }

    glm::mat4 change_mode(float currenttime)
    {
        if (!is_opened)
        {
            is_called = false;
            return glm::rotate(
            glm::mat4(1.0f),
            glm::radians(close_ro),
            glm::vec3(0.0f, 1.0f, 0.0f)
            );
        }

        if (!is_called)
        {
            begin = currenttime;
            is_called = true;
            is_finished = false;
        }

        if (is_finished)
        {
            return glm::rotate(
            glm::mat4(1.0f),
            glm::radians(open_ro),
            glm::vec3(0.0f, 1.0f, 0.0f)
            );
        }

        return getMatFor(currenttime);
    }

    private:

    glm::mat4 getMatFor(float currenttime)
    {
        auto alpha = (currenttime - begin) * time_cost;

        if (alpha >= 1.0f) is_finished = true;

        float ro = (open_ro - close_ro) * alpha + close_ro;

        return glm::rotate(
            glm::mat4(1.0f),
            glm::radians(ro),
            glm::vec3(0.0f, 1.0f, 0.0f)
            );
    }
};

class debug_transform_config : public config_v<debug_transform_config>
{
    public:
    glm::vec3 translation{0.0f};
    glm::vec3 rotation{0.0f};
    glm::vec3 scale{1.0f};

    explicit debug_transform_config(const std::string& name):config_v<debug_transform_config>(name){}

    glm::mat4 initialize_mode()const
    {
        return glm::mat4{1.0f};
    }

    glm::mat4 change_mode(float currenttime)
    {
        auto transform = glm::translate(glm::mat4{1.0f}, translation);
        transform = glm::rotate(transform, glm::radians(rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
        transform = glm::rotate(transform, glm::radians(rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
        transform = glm::rotate(transform, glm::radians(rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
        return glm::scale(transform, scale);
    }
};

 enum class CONF_TAG 
{
    DOOR,
    DEBUG_TRANSFORM,
    NONE
};

