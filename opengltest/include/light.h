#pragma once
#include<position.h>
#include<fstream>
#include<map>
#include<algorithm>
#include<json.h>
#include<playercamera.h>
class lights  
{
    struct lightConfig
    {
        std::string name;
        glm::vec3 lightPos;
        float ambient,diffuse,specular,constant,linear,quadratic,intensity;
        ROOMTAG belongto;
        unsigned int FBO;
        unsigned int textureCube;
        std::vector<glm::mat4> shadowTransforms;
    };
    glm::mat4 shadowProj;
    GLfloat far = 25.0f;
    

    public:
    GLint sceneFBO;
    std::map<std::string,std::pair<lightConfig,bool>> controller;
    std::vector<std::tuple<std::string,glm::vec3>> sorter;
    std::unique_ptr<Shader>lightDepthShader;
    std::vector<std::string> prolight;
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
                value["intensity"].floatValue(),
                static_cast<ROOMTAG>(value["belongto"].number())
            };
            controller[name] = std::pair<lightConfig,bool>(config,true);
        }
    }

    std::vector<std::string> choose_to_update(ROOMTAG tag, const glm::vec3& Pos)
    {
        std::vector<std::string> result;
        prolight.clear();
        for (const auto& [name, entry] : controller)
        {
            if (entry.first.belongto == tag)
                prolight.push_back(name);
        }

        auto append = [&result](const std::string& name)
        {
            if (result.size() < 4 &&
                std::find(result.begin(), result.end(), name) == result.end())
            {
                result.push_back(name);
            }
        };

        const bool firstFloor =
            tag == ROOMTAG::CORRIDOR ||
            tag == ROOMTAG::LIVINGROOM ||
            tag == ROOMTAG::KITCHEN ||
            tag == ROOMTAG::BEDROOM ||
            tag == ROOMTAG::BATHROOM ||
            tag == ROOMTAG::UNILITYROOM ||
            tag == ROOMTAG::HALL;

        if (tag == ROOMTAG::BSMT_MAINHALL ||
            tag == ROOMTAG::BSMT_CORRIDOR)
        {
            for (const auto& [name, entry] : controller)
            {
                if (entry.first.belongto == ROOMTAG::BSMT_MAINHALL ||
                    entry.first.belongto == ROOMTAG::BSMT_CORRIDOR)
                    append(name);
            }
            return result;
        }

        if (tag == ROOMTAG::BSMT_STORAGE ||
            tag == ROOMTAG::BSMT_WORKSHOP ||
            tag == ROOMTAG::BSMT_ELEC)
        {
            for (const auto& [name, entry] : controller)
            {
                if (entry.first.belongto == tag ||
                    entry.first.belongto == ROOMTAG::BSMT_CORRIDOR)
                    append(name);
            }
            return result;
        }

        if (tag == ROOMTAG::CORRIDOR)
        {
            for (const auto& [name, entry] : controller)
            {
                if (entry.first.belongto == ROOMTAG::CORRIDOR)
                    append(name);
            }

            std::vector<std::pair<float, std::string>> nearest;
            for (const auto& [name, entry] : controller)
            {
                const auto& config = entry.first;
                if (config.belongto != ROOMTAG::LIVINGROOM &&
                    config.belongto != ROOMTAG::KITCHEN &&
                    config.belongto != ROOMTAG::BEDROOM &&
                    config.belongto != ROOMTAG::BATHROOM &&
                    config.belongto != ROOMTAG::UNILITYROOM &&
                    config.belongto != ROOMTAG::HALL)
                    continue;

                nearest.emplace_back(glm::length2(config.lightPos - Pos), name);
            }
            std::sort(nearest.begin(), nearest.end(),
                [](const auto& left, const auto& right)
                {
                    if (left.first != right.first)
                        return left.first < right.first;
                    return left.second < right.second;
                });
            for (std::size_t i = 0; i < nearest.size() && i < 2; ++i)
                append(nearest[i].second);
            return result;
        }

        if (tag == ROOMTAG::HALL)
        {
            for (const auto& [name, entry] : controller)
            {
                if (entry.first.belongto == ROOMTAG::HALL)
                    append(name);
            }
            for (const auto& [name, entry] : controller)
            {
                if (entry.first.belongto == ROOMTAG::CORRIDOR &&
                    name.find("Corridor_B") != std::string::npos)
                {
                    append(name);
                }
            }
            return result;
        }

        if (firstFloor)
        {
            for (const auto& [name, entry] : controller)
            {
                if (entry.first.belongto == ROOMTAG::CORRIDOR)
                    append(name);
            }

            if (tag == ROOMTAG::LIVINGROOM)
            {
                for (const auto& [name, entry] : controller)
                {
                    if (entry.first.belongto == ROOMTAG::LIVINGROOM ||
                        entry.first.belongto == ROOMTAG::KITCHEN)
                        append(name);
                }
            }
            else if (tag == ROOMTAG::KITCHEN)
            {
                for (const auto& [name, entry] : controller)
                {
                    if (entry.first.belongto == ROOMTAG::LIVINGROOM ||
                        entry.first.belongto == ROOMTAG::KITCHEN)
                        append(name);
                }
            }
            else
            {
                for (const auto& [name, entry] : controller)
                {
                    if (entry.first.belongto == tag)
                        append(name);
                }
            }
            return result;
        }

        for (const auto& [name, entry] : controller)
        {
            if (entry.first.belongto == tag)
                append(name);
        }
        return result;
    }

    void init()
    {
        lightDepthShader = std::make_unique<Shader>(
            "glsl/light.vs",
            "glsl/light.fs",
            "glsl/light.gs"
        );

        GLfloat near = 1.0f;
        shadowProj = glm::perspective(glm::radians(90.0f), 1.0f, near, far);

        //初始化所有光源的FBO并绑定深度缓冲纹理
        for (auto& sec : controller)
        {
            auto&[config, mode] = sec.second;
            glGenFramebuffers(1,&config.FBO);
            glBindFramebuffer(GL_FRAMEBUFFER,config.FBO);
            
            glGenTextures(1,&config.textureCube);
            glBindTexture(GL_TEXTURE_CUBE_MAP, config.textureCube);
            for (GLuint i = 0; i < 6; ++i)
                glTexImage2D(
                GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 
                0, 
                GL_DEPTH_COMPONENT, 
                SHADOW_WIDTH,
                SHADOW_HEIGHT,
                0, 
                GL_DEPTH_COMPONENT, 
                GL_FLOAT, 
                nullptr);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

            glFramebufferTexture(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,config.textureCube,0);
            glDrawBuffer(GL_NONE);
            glReadBuffer(GL_NONE);

            // 检查 FBO
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            {
                std::cerr << "Scene FBO is incomplete!" << std::endl;
            }

            glBindFramebuffer(GL_FRAMEBUFFER, 0);

            glm::vec3 lightPos = config.lightPos;

            config.shadowTransforms.push_back(shadowProj * 
                            glm::lookAt(lightPos, lightPos + glm::vec3(1.0,0.0,0.0), glm::vec3(0.0,-1.0,0.0)));
            config.shadowTransforms.push_back(shadowProj * 
                            glm::lookAt(lightPos, lightPos + glm::vec3(-1.0,0.0,0.0), glm::vec3(0.0,-1.0,0.0)));
            config.shadowTransforms.push_back(shadowProj * 
                            glm::lookAt(lightPos, lightPos + glm::vec3(0.0,1.0,0.0), glm::vec3(0.0,0.0,1.0)));
            config.shadowTransforms.push_back(shadowProj * 
                            glm::lookAt(lightPos, lightPos + glm::vec3(0.0,-1.0,0.0), glm::vec3(0.0,0.0,-1.0)));
            config.shadowTransforms.push_back(shadowProj * 
                            glm::lookAt(lightPos, lightPos + glm::vec3(0.0,0.0,1.0), glm::vec3(0.0,-1.0,0.0)));
            config.shadowTransforms.push_back(shadowProj * 
                            glm::lookAt(lightPos, lightPos + glm::vec3(0.0,0.0,-1.0), glm::vec3(0.0,-1.0,0.0)));
            }
        }


    void active(lightConfig& config)
    {
        glViewport(0, 0, SHADOW_WIDTH,SHADOW_HEIGHT);
        glBindFramebuffer(GL_FRAMEBUFFER,config.FBO);
        glClear(GL_DEPTH_BUFFER_BIT);
        lightDepthShader->use();
        lightDepthShader->setVec3("lightPos", config.lightPos);
        lightDepthShader->setFloat("far_plane", far);
         for (GLuint i = 0; i < 6; ++i)
            glUniformMatrix4fv(
        glGetUniformLocation(lightDepthShader->ID, ("shadowMatrices[" + std::to_string(i) + "]").c_str()), 
        1, 
        GL_FALSE, 
        glm::value_ptr(config.shadowTransforms[i]));
        glEnable(GL_CULL_FACE);
        glCullFace(GL_FRONT);
    }

    void inactive()
    {
        glViewport(0, 0, SCR_WIDTH,SCR_HEIGHT);
        glBindFramebuffer(GL_FRAMEBUFFER,sceneFBO);
        glCullFace(GL_BACK);
        glEnable(GL_CULL_FACE);
    }

    void change_mode(const playerCamera& cam)
    {
        for (auto lightname : prolight)
        {
            controller[lightname].second = !controller[lightname].second;
        }
    }

    void add(const Node& node)
    {
        if (controller.find(node.name) == controller.end())return;
        auto lightPos = glm::vec3(node.modelMatrix[3].x,node.modelMatrix[3].y-1.0f,node.modelMatrix[3].z);
        std::cout<<node.name<<" "<<lightPos.x<<" "<<lightPos.y<<" "<<lightPos.z<<std::endl;
        controller[node.name].first.lightPos = lightPos;
        sorter.emplace_back(node.name,lightPos);
    }

    //update mode
    void update(Shader& lightingShader,const playerCamera& cam)
    {

        lightingShader.use();
        lightingShader.setFloat("far_plane", far);
        constexpr GLuint pointDepthBaseUnit = 5;

        auto sorter = choose_to_update(cam.room,cam.Position);
        // for (auto& n : sorter)
        //     std::cout<<n<<" ";
        // std::cout<<std::endl;
        
        for (int i = 0; i < 4; i++)
        {
            std::string uniform = "pointLights[";
            uniform.append(std::to_string(i)).append("]");

            if (i >= static_cast<int>(sorter.size()))
            {
                lightingShader.setVec3(uniform + ".position", glm::vec3(0.0f));
                lightingShader.setFloat(uniform + ".constant", 1.0f);
                lightingShader.setFloat(uniform + ".linear", 0.0f);
                lightingShader.setFloat(uniform + ".quadratic", 0.0f);
                lightingShader.setVec3(uniform + ".ambient", glm::vec3(0.0f));
                lightingShader.setVec3(uniform + ".diffuse", glm::vec3(0.0f));
                lightingShader.setVec3(uniform + ".specular", glm::vec3(0.0f));
                lightingShader.setFloat(uniform + ".intensity", 0.0f);
                lightingShader.setBool(uniform + ".is_open", false);
                glActiveTexture(
                    GL_TEXTURE0 + pointDepthBaseUnit + i
                );
                glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
                lightingShader.setInt(
                    "depthMap" + std::to_string(i),
                    static_cast<int>(pointDepthBaseUnit + i)
                );
                continue;
            }

            auto name = sorter[i];
            auto config = controller[name];
            lightingShader.setVec3(uniform + ".ambient", config.first.ambient, config.first.ambient, config.first.ambient);
            lightingShader.setVec3(uniform + ".diffuse", config.first.diffuse, config.first.diffuse, config.first.diffuse);
            lightingShader.setVec3(uniform + ".specular", config.first.specular, config.first.specular, config.first.specular);
            lightingShader.setFloat(uniform + ".constant", config.first.constant);
            lightingShader.setFloat(uniform + ".linear", config.first.linear);
            lightingShader.setFloat(uniform + ".quadratic", config.first.quadratic);
            lightingShader.setFloat(uniform + ".intensity", config.first.intensity);
            lightingShader.setBool(uniform + ".is_open", config.second);
            lightingShader.setVec3(uniform + ".position",config.first.lightPos);
            GLuint depthUnit = pointDepthBaseUnit + i;
            glActiveTexture(GL_TEXTURE0 + depthUnit);
            glBindTexture(GL_TEXTURE_CUBE_MAP, config.first.textureCube);
            lightingShader.setInt(
                "depthMap" + std::to_string(i),
                static_cast<int>(depthUnit)
            );
        }

    }
};