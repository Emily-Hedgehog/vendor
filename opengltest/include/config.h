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
    float fraction = 0.0f;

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

    glm::mat4 pose(float amount) const
    {
        const float angle = glm::mix(close_ro, open_ro, amount);
        return glm::rotate(glm::mat4(1.0f), glm::radians(angle), glm::vec3(0, 1, 0));
    }

    glm::mat4 initialize_mode() const { return pose(0.0f); }
    glm::mat4 change_mode(float) const { return pose(fraction); }

    template<class Blocked>
    glm::mat4 advance(float dt, Blocked blocked)
    {
        // Two seconds end to end. Reversals start at the last accepted angle.
        const float target = is_opened ? 1.0f : 0.0f;
        const float next = fraction + glm::clamp(target - fraction, -dt * 0.5f, dt * 0.5f);
        if (next == fraction) return pose(fraction);
        // Check intermediate poses at most 0.25 degrees apart, even on fast reversals.
        const int samples = 1 + int(glm::abs((next - fraction) * (open_ro - close_ro)) / 0.25f);
        const float start = fraction;
        for (int i = 1; i <= samples; ++i)
        {
            const float candidate = glm::mix(start, next, float(i) / samples);
            if (blocked(pose(candidate))) break;
            fraction = candidate;
        }
        return pose(fraction);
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

