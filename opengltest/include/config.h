#pragma  once
#include <glm/fwd.hpp>
#include<fstream>
#include<sstream>
#include<engine.h>
#include<json.h>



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
        try
        {
            Json data = Json::parseFile(door_config_path);
            const Json& doors = data["doors"];
            if (!doors.contains(name))
            {
                std::cout << "Check for door: " << name << std::endl;
                return;
            }
            open_ro = doors[name]["open"].floatValue();
            close_ro = doors[name]["close"].floatValue();
        }
        catch (const std::exception& error)
        {
            throw std::runtime_error(
                std::string("Failed to load door config: ") + error.what()
            );
        }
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

class show_config : public config_v<show_config>
{
    public:
    glm::mat4 initialize_mode()const
    {
        return glm::mat4{1.0f};
    }

    glm::mat4 change_mode(float currenttime)
    {
        if (is_opened)
            return glm::mat4{0.0f};
        else  
            return glm::mat4{1.0f};
    }
};

class move_config : public config_v<move_config>
{
    public:
    move_config() : transform(1.0f) {}

    move_config(const glm::mat4& trans):
    transform(trans){}

    glm::mat4 initialize_mode()const
    {
        return glm::mat4{1.0f};
    }

    glm::mat4 change_mode(float currenttime)
    {
        if (is_opened)
            return transform;
        else  
            return glm::mat4{1.0f};
    }

    private:
    glm::mat4 transform;
};
 enum class CONF_TAG 
{
    DOOR,
    NONE,
    MOVE,
    SHOW
};

