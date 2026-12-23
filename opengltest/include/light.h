#pragma once
#include<position.h>
#include<fstream>
#include<map>
#include<algorithm>
#include<json.h>
class lights  
{
    struct lightConfig
    {
        std::string name;
        glm::vec3 lightPos;
        float ambient,diffuse,specular,constant,linear,quadratic,intensity;
    };

    public:
    std::map<std::string,std::pair<lightConfig,bool>> controller;
    std::vector<std::tuple<std::string,glm::vec3>> sorter;

    lights(const std::string& path =
#ifdef OPENG_ASSET_DIR
        std::string(OPENG_ASSET_DIR) + "/lights.json"
#else
        "lights.json"
#endif
    )
    {
        sorter.reserve(16);
        Json data = Json::parseFile(path);
        const Json& lights = data["lights"];
        for (const auto& [name, value] : lights.object())
        {
            lightConfig config{
                name,
                glm::vec3{0.0f},
                value["ambient"].floatValue(),
                value["diffuse"].floatValue(),
                value["specular"].floatValue(),
                value["constant"].floatValue(),
                value["linear"].floatValue(),
                value["quadratic"].floatValue(),
                value["intensity"].floatValue()
            };
            controller[name] = std::pair<lightConfig,bool>(config,false);
        }
    }

    void change_mode(const glm::vec3& position)
    {
        if (sorter.empty())
            return;
        auto[name,_] = sorter[0];
        std::cout<<"Choosen: "<<name<<std::endl;
        auto&[config,mode] = controller[name];
        mode = !mode;
    }

    void add(const Node& node)
    {
        if (controller.find(node.name) == controller.end())return;
        auto lightPos = glm::vec3(node.modelMatrix[3]);
        controller[node.name].first.lightPos = lightPos;
        sorter.emplace_back(node.name,lightPos);
    }

    //update mode
    void update(Shader& lightingShader,const glm::vec3&camPos)
    {
        std::sort(sorter.begin(),sorter.end(),[camPos](std::tuple<std::string,glm::vec3> l1,std::tuple<std::string,glm::vec3> l2)
        {
            auto[name1,position1] = l1;
            auto[name2,position2] = l2;
            return glm::length2(position1 - camPos) < glm::length2(position2 - camPos);
        });
        lightingShader.use();
        for (int i = 0; i < 4 && i < static_cast<int>(sorter.size()); i++)
        {
            auto[name,_] = sorter[i];
            auto config = controller[name];
            std::string uniform = "pointLights[";
            uniform.append(std::to_string(i)).append("]");
            lightingShader.setVec3(uniform + ".ambient", config.first.ambient, config.first.ambient, config.first.ambient);
            lightingShader.setVec3(uniform + ".diffuse", config.first.diffuse, config.first.diffuse, config.first.diffuse);
            lightingShader.setVec3(uniform + ".specular", config.first.specular, config.first.specular, config.first.specular);
            lightingShader.setFloat(uniform + ".constant", config.first.constant);
            lightingShader.setFloat(uniform + ".linear", config.first.linear);
            lightingShader.setFloat(uniform + ".quadratic", config.first.quadratic);
            lightingShader.setFloat(uniform + ".intensity", config.first.intensity);
            lightingShader.setBool(uniform + ".is_open", config.second);
            lightingShader.setVec3(uniform + ".position",config.first.lightPos);
        }
        if (!sorter.empty())
        {
            auto[name,_]=sorter[0];
            (void)name;
        }
    }
};