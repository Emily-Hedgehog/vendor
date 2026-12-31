#pragma once 
#include "config.h"
#include "shader.h"
#include <memory>
#include<render.h>
#include<camera.h>
#include <unordered_map>
#include<physic.h>
#include<light.h>
#include<json.h>
//#define LOADER_DBG

class Loader 
{

    public:

    Loader(
        std::string path,
        std::shared_ptr<playerCamera>& cam,
        Shader& shader,
        const std::unordered_map<std::string, glm::mat4>& initialNodeModelMatrices
    ):
    path(path),
    rootnode(std::make_unique<Node>()),
    phymachine(cam),
    initialNodeModelMatrixMap(initialNodeModelMatrices),
    texture_types{
    aiTextureType_BASE_COLOR,
    aiTextureType_NORMALS,
    aiTextureType_METALNESS,
    aiTextureType_DIFFUSE_ROUGHNESS,
    aiTextureType_AMBIENT_OCCLUSION,
    aiTextureType_EMISSIVE
    }

    {
        std::string sceneConfigPath =
#ifdef OPENG_ASSET_DIR
            std::string(OPENG_ASSET_DIR) + "/scene.json";
#else
            "scene.json";
#endif
        Json sceneConfig = Json::parseFile(sceneConfigPath);
        const Json& configuredInteractions = sceneConfig["interacts"];
        doorMap.clear();
        showMap.clear();
        moveMap.clear();
        moveTransformMap.clear();
        for (const auto& [name, value] : configuredInteractions.object())
        {
            std::string tag = value["tag"].string();
            bool state = value["state"].boolean();
            if (tag == "door")
                doorMap[name] = state;
            else if (tag == "show")
                showMap[name] = state;
            else if (tag == "move")
            {
                moveMap[name] = state;

                glm::vec3 translation{0.0f};
                glm::vec3 rotation{0.0f};

                if (value.contains("translation"))
                    translation = readVec3(value["translation"], name + ".translation");
                if (value.contains("rotation"))
                    rotation = readVec3(value["rotation"], name + ".rotation");

                glm::mat4 transform = glm::translate(
                    glm::mat4{1.0f},
                    translation
                );
                transform = glm::rotate(
                    transform,
                    glm::radians(rotation.x),
                    glm::vec3{1.0f, 0.0f, 0.0f}
                );
                transform = glm::rotate(
                    transform,
                    glm::radians(rotation.y),
                    glm::vec3{0.0f, 1.0f, 0.0f}
                );
                transform = glm::rotate(
                    transform,
                    glm::radians(rotation.z),
                    glm::vec3{0.0f, 0.0f, 1.0f}
                );
                moveTransformMap[name] = transform;
            }
        }

        Assimp::Importer importer;
        const aiScene* sc = importer.ReadFile(
            path.c_str(),
            aiProcess_Triangulate |
            aiProcess_GenSmoothNormals |
            aiProcess_CalcTangentSpace |
            aiProcess_JoinIdenticalVertices
        );
        
        if (!sc || !sc->mRootNode)
        {
            std::cerr << importer.GetErrorString() << '\n';
            throw;
        }

        std::cout << "Meshes: "
                << sc->mNumMeshes << '\n';

        std::cout << "Materials: "
                << sc->mNumMaterials << '\n';

        std::cout << "Embedded textures: "
                << sc->mNumTextures << '\n';

        scene = sc;
        
        materials.reserve(scene->mNumMaterials);//预分配
        renderer = Renderer(scene->mNumMeshes);

        for (int i = 0; i< scene->mNumMaterials ;i++)
        {
            this->loadTextureAndMaterial(*sc->mMaterials[i]);//处理全部纹理
        }

        processNode(sc->mRootNode,rootnode);

        phymachine.init();
        for (auto& node : rootnode->children[0]->children[0]->children)
        {
            if (!node->has_amm)
                phymachine.loadStaticPhysics(node, meshes,materials);
            else  
                phymachine.loadDynamicPhysics(node, meshes,materials);

            lightCollection.add(*node);
        }
        phymachine.system.OptimizeBroadPhase();
    }

    static glm::vec3 readVec3(const Json& value, const std::string& field)
    {
        if (!value.isArray() || value.array().size() != 3)
            throw std::runtime_error(field + " must be an array of three numbers");

        const auto& values = value.array();
        if (!values[0].isNumber() || !values[1].isNumber() || !values[2].isNumber())
            throw std::runtime_error(field + " must contain only numbers");

        return glm::vec3{
            values[0].floatValue(),
            values[1].floatValue(),
            values[2].floatValue()
        };
    }

    void processNode(aiNode* node, std::unique_ptr<Node>& mynode,const glm::mat4& fatherModelMatrix = glm::mat4{1.0f})
    {
        if (node == nullptr)
            return;

        // 先处理当前节点关联的 Mesh
        mynode->name = node->mName.C_Str();
        mynode->localTransform = convertMatrix(node->mTransformation);//矩阵格式转换，保留本地矩阵
        mynode->children = std::vector<std::unique_ptr<Node>>(node->mNumChildren);//子结点分配
        mynode->hasIndices = false;

        //门处理,作为试验项目
        if (doorMap.find(mynode->name) != doorMap.end())
        {
            std::string doorConfigPath =
            #ifdef OPENG_ASSET_DIR
                            std::string(OPENG_ASSET_DIR) + "/doors.json";
            #else
                            "doors.json";
            #endif
            mynode->config = zzz_h_uuu::make_any<std::shared_ptr<config_v<door_config>>>(std::make_shared<door_config>(doorConfigPath.c_str(),mynode->name));
            mynode->tag = CONF_TAG::DOOR;
            //mynode->localTransform = mynode->localTransform * ptr->initialize_mode();
            // mynode->localTransform =mynode->localTransform *
            //     glm::rotate(
            // glm::mat4(1.0f),
            // glm::radians(-50.0f),
            // glm::vec3(0.0f, 1.0f, 0.0f)
            // );
        }
        else if (showMap.find(mynode->name) != showMap.end())
        {
            mynode->config = zzz_h_uuu::make_any<std::shared_ptr<config_v<show_config>>>(std::make_shared<show_config>());
            mynode->tag = CONF_TAG::SHOW;
        }
        else if (moveMap.find(mynode->name) != moveMap.end())
        {
            const glm::mat4 transform = moveTransformMap.find(mynode->name) != moveTransformMap.end()
                ? moveTransformMap[mynode->name]
                : glm::mat4{1.0f};
            mynode->config = zzz_h_uuu::make_any<std::shared_ptr<config_v<move_config>>>(
                std::make_shared<move_config>(transform)
            );
            mynode->tag = CONF_TAG::MOVE;
        }
        else
        {
            mynode->tag = CONF_TAG::NONE;
        }
        //完成初始场景变换后 设置全局矩阵
        mynode->modelMatrix = fatherModelMatrix * mynode->localTransform;
        const auto initialMatrix = initialNodeModelMatrixMap.find(mynode->name);
        if (initialMatrix != initialNodeModelMatrixMap.end())
            mynode->modelMatrix = initialMatrix->second;

        if (node->mName.C_Str() == std::string("BSMT_Prop_Workshop_Toolbox_279"))
        {
            mynode->config = zzz_h_uuu::make_any<std::shared_ptr<config_v<show_config>>>(std::make_shared<show_config>());
            mynode->tag = CONF_TAG::SHOW;
        }

        for (unsigned int i = 0; i < node->mNumMeshes; ++i)
        {
            mynode->hasIndices = true;
            mynode->meshIndices.push_back(meshes.size());//保存该node对应的全部meshes索引
            auto m = std::move(processobject(scene->mMeshes[node->mMeshes[i]]));
            meshes.push_back(std::move(m));
        }
        
        bool has_amm = this->has_amm(mynode->name);

        if(has_amm)//标记每个有动画的结点
            mynode->has_amm = true;

        // 再递归处理子节点
        for (unsigned int i = 0; i < node->mNumChildren; ++i)
        {
            mynode->children[i] = std::make_unique<Node>();
            //mynode->children[i]->has_amm = has_amm;//父节点使用局部矩阵或父节点有动画，则子节点使用局部矩阵
            mynode->children[i]->config = mynode->config;//许可拷贝：zany shared_ptr
            processNode(node->mChildren[i],mynode->children[i],mynode->modelMatrix);
        }
    }


    void getGlobalMatrix(std::unique_ptr<Node>& rootnode)
    {
        for (auto& child : rootnode->children)//只更新带有变换矩阵的结点的子结点
        {
            // if (child->name == "ARCH_Shaft_South_63")
            // {
            //     for (int i = 0; i < 4; i++)
            //     {
            //         for (int j = 0; j < 4; j++)
            //         {
            //             std::cout << child->modelMatrix[i][j] << " ";
            //         }
            //         std::cout << std::endl;
            //     }
            // }
            if (child->tag == CONF_TAG::DOOR)
            {
                child->modelMatrix = rootnode->modelMatrix * child->localTransform ;
                auto config = zzz_h_uuu::any_cast<std::shared_ptr<config_v<door_config>>>(child->config);
                auto& is_opened = config->is_opened;

                is_opened = doorMap.find(child->name) != doorMap.end()
                    ? doorMap[child->name]
                    : false;
                child->modelMatrix = child->modelMatrix * config->change_mode(currenttime);
                for (auto& grandchild : child->children)
                {
                    grandchild->modelMatrix = child->modelMatrix * grandchild->localTransform;
                }
            }

            if (child->tag == CONF_TAG::SHOW)
            {
                child->modelMatrix = child->modelMatrix;
                auto config = zzz_h_uuu::any_cast<std::shared_ptr<config_v<show_config>>>(child->config);
                config->is_opened = showMap.find(child->name) != showMap.end()
                    ? showMap[child->name]
                    : false;
                child->modelMatrix = child->modelMatrix * config->change_mode(currenttime);
                for (auto& grandchild : child->children)
                {
                    grandchild->modelMatrix = child->modelMatrix * grandchild->localTransform;
                }
            }

            if (child->tag == CONF_TAG::MOVE)
            {
                
                auto config = zzz_h_uuu::any_cast<std::shared_ptr<config_v<move_config>>>(child->config);
                config->is_opened = moveMap[child->name];
                child->modelMatrix = rootnode->modelMatrix * child->localTransform * config->change_mode(currenttime);

                for (auto& grandchild : child->children)
                {
                    grandchild->modelMatrix = child->modelMatrix * grandchild->localTransform;
                }
                
            }
            getGlobalMatrix(child);
        }
    }

    Mesh processobject(const aiMesh* mesh)
    {
        std::vector<Vertex> v_ver;
        std::vector<unsigned int>v_ind;
        for (int i = 0; i < mesh->mNumVertices; i++)
        {
            auto x = mesh->mVertices[i].x;
            auto y = mesh->mVertices[i].y;
            auto z = mesh->mVertices[i].z;
            glm::vec3 position(x,y,z);

            auto nx = mesh->mNormals[i].x;
            auto ny = mesh->mNormals[i].y;
            auto nz = mesh->mNormals[i].z;
            glm::vec3 normal(nx,ny,nz);

            glm::vec2 coords[AI_MAX_NUMBER_OF_TEXTURECOORDS];
            std::fill(std::begin(coords),std::end(coords),glm::vec2(0,0));//未填充的坐标设为0

            for (int j = 0; j < mesh->GetNumUVChannels(); j++)//多组重心坐标
            {
                auto cox = mesh->mTextureCoords[j][i].x;
                auto coy = mesh->mTextureCoords[j][i].y;
                coords[j] = glm::vec2(cox,coy);
            }

            glm::vec3 tangent(0);
            glm::vec3 bitangent(0);
            if (mesh->HasTangentsAndBitangents())
            {
                 tangent = {
                    mesh->mTangents[i].x,
                    mesh->mTangents[i].y,
                    mesh->mTangents[i].z
                };

                bitangent = {
                    mesh->mBitangents[i].x,
                    mesh->mBitangents[i].y,
                    mesh->mBitangents[i].z
                };
            }

            v_ver.push_back(Vertex(position, normal, coords,tangent,bitangent));
        }

        for (int i = 0; i < mesh->mNumFaces; i++)
        {
            auto face = mesh->mFaces[i];
            for (int j = 0; j < face.mNumIndices; j++)
            {
                v_ind.push_back(face.mIndices[j]);
            }
        }

        auto aabb = BoundingBox::calculateBoundingBox(mesh);
        return Mesh(std::move(v_ver), std::move(v_ind), mesh->mMaterialIndex,aabb);
    }

    #ifdef LOADER_DBG
    void draw(Shader& shader,Shader& outlineShader,const Camera& camera)
    {
        auto viewMatrix = camera.GetViewMatrix();
        glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100.0f);
        CollectDrawItems(rootnode, viewMatrix,projection);
        //draw choosenNode
        renderer.draw(shader,outlineShader,&this->choosenNode);
    }
    #endif
    
    void draw(Shader& shader,Shader& outlineShader,const Camera& camera)
    {
        
        auto viewMatrix = camera.GetViewMatrix();
        glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100.0f);
        CollectDrawItems(rootnode, viewMatrix,projection,this->rayChoosenName);
        //renderer.draw(shader,outlineShader,&this->choosenNode);
    }

    void draw(Shader& shader,Shader& outlineShader,const playerCamera& camera,bool& is_update)
    {
        this->choosenNode = nullptr;
        lightCollection.update(shader, camera);
        auto viewMatrix = camera.GetViewMatrix();
        glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100.0f);
        CollectDrawItems(rootnode, viewMatrix,projection,rayChoosenName);
        renderer.draw(shader,outlineShader,lightCollection,&this->choosenNode,is_update);
        is_update = false;
    }


    void draw_defer(Shader& shader,Shader& geoShader,Shader&lightShader,Shader& outlineShader,const playerCamera& camera,bool& is_update)
    {
        this->choosenNode = nullptr;
        lightCollection.update(lightShader, camera);
        lightCollection.update(shader, camera);
        auto viewMatrix = camera.GetViewMatrix();
        glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100.0f);
        CollectDrawItems(rootnode, viewMatrix,projection,rayChoosenName);
        renderer.deferDraw(geoShader,lightShader,shader,outlineShader,lightCollection,&this->choosenNode,is_update);
        is_update = false;
    }

    void update(float time)
    {
        currenttime = time;
    }

    void close_machine()
    {
        for (auto& node : rootnode->children[0]->children[0]->children)
        {
            phymachine.removebody(node->bodyID);
        }
    }
    
    void getRay(playerCamera& camera)
    {
        JPH::RayCastResult hit;
        phymachine.ray_cast(
            camera.Position,
                camera.Front,
                10.0f,
                hit);
        //auto it  = phymachine.StaticMap.find(hit.mBodyID);
        auto it_d = phymachine.DynamicMap.find(hit.mBodyID);//目前只识别动态（可交互）物体
        // if (it != phymachine.StaticMap.end())
        // {
        //     rayChoosenName = phymachine.StaticMap[hit.mBodyID];
        // }
        //else 
        if (it_d != phymachine.DynamicMap.end())
        {
            rayChoosenName = phymachine.DynamicMap[hit.mBodyID].first;
        }
        else rayChoosenName = "#Empty";
    }

    private:
    #ifdef LOADER_DBG
    void CollectDrawItems(
    std::unique_ptr<Node>& node,
    const glm::mat4& viewMatrix,
    const glm::mat4& projection,
    const Node* currentOwner = nullptr,
    const glm::mat4& model = glm::mat4(1.0f)
    )
    //遍历node树，创建drawitem
    //model为临时运算的局部矩阵，仅用于带动画的node及其子node
    {

        
        auto global_model = node->modelMatrix;

        if (node->has_amm == true)//local matrix for moving nodes's children
        {
            global_model = node->localTransform * model;
            auto config = node->getConfig<door_config>(); 
            config->is_opened = showMap.find(config->name) != showMap.end()
                ? showMap[config->name]
                : false;
            global_model = global_model * config->change_mode(currenttime);
        }
        
        #ifdef LOADER_DBG
        for (const auto& doorname : this->door)
        {
            if (doorname == node->name)
            {
                printNodeBoundingBox(node.get());
            }
        }
        #endif
        //导出所有想要绘制的物体

        if (node->able_interact)//对于可交互对象，导出其指针，并将其与其子节点的全部网格的currentOwner设置为其本身
        {
            currentOwner = node.get();
        }

        if (node->hasIndices)
        {
            for(auto index : node->meshIndices)
            {
                auto& node_mesh = meshes[index];
                renderer.add(currentOwner,node_mesh,materials[node_mesh.materialIndex],global_model,viewMatrix,projection);
            }
        }

        for(auto& pnode : node->children)//子结点使用同一currentowner
        {
            CollectDrawItems(pnode,viewMatrix,projection,currentOwner,global_model);
        }
    }

    void printNodeBoundingBox(const Node* node)
    {
        glm::vec3 minBound(
            std::numeric_limits<float>::max()
        );

        glm::vec3 maxBound(
            std::numeric_limits<float>::lowest()
        );

        for (const auto& child : node->children)
        {
            for (const auto index : child->meshIndices)
            {
                for (const auto& vertex : this->meshes[index].vertices)
                {
                    minBound = glm::min(
                        minBound, vertex.position
                    );

                    maxBound = glm::max(
                        maxBound, vertex.position
                    );
                }
            }
        }

        std::cout << node->name << '\n';
        std::cout << "Min: "
                << minBound.x << ", "
                << minBound.y << ", "
                << minBound.z << '\n';

        std::cout << "Max: "
                << maxBound.x << ", "
                << maxBound.y << ", "
                << maxBound.z << '\n';
    }

    #endif

    static glm::mat4 convertMatrix(const aiMatrix4x4& mat)
    {
        return glm::mat4(
            glm::vec4(mat.a1, mat.b1, mat.c1, mat.d1),
            glm::vec4(mat.a2, mat.b2, mat.c2, mat.d2),
            glm::vec4(mat.a3, mat.b3, mat.c3, mat.d3),
            glm::vec4(mat.a4, mat.b4, mat.c4, mat.d4)
        );
    }

    void loadTextureAndMaterial(const aiMaterial& aimat)//将全部纹理加载到缓存中并建立材质到纹理的完整映射
    {
        Material material;
        aiColor4D basecolor;
        if (aimat.Get(AI_MATKEY_BASE_COLOR, basecolor) == AI_SUCCESS)
        {
            material.baseColor = glm::vec4(basecolor.r,basecolor.g,basecolor.b,basecolor.a);
        }

        //透明度模式
        aiString alphaMode;
        if (aimat.Get(AI_MATKEY_GLTF_ALPHAMODE,alphaMode) == AI_SUCCESS)
        {
            std::string mode = alphaMode.C_Str();
            if (mode == "MASK")
            {
                material.alphaMode = AlphaMode::MASK;
            }
            else if (mode == "BLEND")
            {
                material.alphaMode = AlphaMode::BLEND;
            }
            else
                material.alphaMode = AlphaMode::OPAQUE;
        }

        //透明度
        float alphaCutoff = 0.5f;
        if (aimat.Get(AI_MATKEY_GLTF_ALPHACUTOFF,alphaCutoff) == AI_SUCCESS)
        {
            material.alphaCutoff = alphaCutoff;
        }

        //双面属性
        int twoSided = 0;
        if (aimat.Get(AI_MATKEY_TWOSIDED, twoSided) == AI_SUCCESS)
        {
            material.doubleSided = twoSided != 0;
        }

        float metallic = 1.0f;
        float roughness = 1.0f;

        aimat.Get(AI_MATKEY_METALLIC_FACTOR, metallic);
        aimat.Get(AI_MATKEY_ROUGHNESS_FACTOR, roughness);

        material.metallic = metallic;
        material.roughness = roughness;
        
        material.textures.reserve(6);//（本引擎）同一材质最多支持6种纹理
        aiString str;
        unsigned int index = 0;
        unsigned int* uvindex = &index;
        for (auto& type : texture_types)
        {
            auto textureNum = aimat.GetTextureCount(type);
            for(int j = 0; j < textureNum ;j++)
            {
                aimat.GetTexture(type,j,&str,nullptr,uvindex);
                auto source = str.C_Str();
                auto isRGB = true;
                if (type == aiTextureType_NORMALS || 
                    type == aiTextureType_METALNESS ||
                    type == aiTextureType_DIFFUSE_ROUGHNESS)
                {
                    isRGB = false;
                }
                
                TextureKey newkey(source,isRGB);
                if(textureCache.find(newkey) == textureCache.end())//此前未储存相应纹理
                {
                    Texture t;
                    t.key = str.C_Str();
                    const aiTexture* ait = scene->GetEmbeddedTexture(str.C_Str());
                    if (ait == nullptr)
                    {
                        throw(std::runtime_error("Only for embed texture"));
                    }
                    t.id = loadEmbeddedTexture(ait,isRGB);
                    textureCache[newkey] = t;
                    TextureSlot ts;
                    ts.textureIndex = t.id;
                    ts.type = type;
                    ts.uvIndex = uvindex == nullptr? 0 : *uvindex;//无纹理坐标是允许的
                    material.textures.push_back(ts);
                }
                else  //Cache中已有相应纹理，不重复加载
                {
                    TextureSlot ts;
                    auto texture = textureCache[newkey];
                    ts.textureIndex = texture.id;
                    ts.type = type;
                    ts.uvIndex = uvindex == nullptr? 0 : *uvindex;
                    material.textures.push_back(ts);
                }
            }
        }
        
        materials.push_back(material);
        //std::cout<<aimat.GetName().C_Str()<<": textureslot"<<material.textures.size()<<std::endl;

    }

    void CollectDrawItems(
    std::unique_ptr<Node>& node,
    const glm::mat4& viewMatrix,
    const glm::mat4& projection,
    const std::string& RaybufferName,
    const Node* currentOwner = nullptr
    )
    //遍历node树，创建drawitem
    {
        if (node->modelMatrix == glm::mat4{0.0f})return;
        
        if (node->name == RaybufferName)
        {
            renderer.raybuffer = node.get();
        }

        auto global_model = node->modelMatrix;

        //导出所有想要绘制的物体

        if (node->has_amm)//对于可交互对象，导出其指针，并将其与其子节点的全部网格的currentOwner设置为其本身
        {
            currentOwner = node.get();
        }

        if (node->hasIndices)
        {
            for(auto index : node->meshIndices)
            {
                auto& node_mesh = meshes[index];
                renderer.add(currentOwner,node_mesh,materials[node_mesh.materialIndex],global_model,viewMatrix,projection);
            }
        }

        for(auto& pnode : node->children)//子结点使用同一currentowner
        {
            CollectDrawItems(pnode,viewMatrix,projection,RaybufferName,currentOwner);
        }
    }


    bool has_amm(const std::string& name)
    {
        if (doorMap.find(name) != doorMap.end()) return true;
        if (showMap.find(name) != showMap.end()) return true;
        if (moveMap.find(name) != moveMap.end()) return true;
        return false;
    }

    static GLuint loadEmbeddedTexture(const aiTexture* texture,bool isSRGB)//加载嵌入式纹理
    {

        int width = 0;
        int height = 0;

        const GLenum internalFormat = isSRGB ? GL_SRGB8_ALPHA8 : GL_RGBA8;

        unsigned char* data = nullptr;
        std::vector<unsigned char> convertedData;

        if (texture->mHeight == 0)//压缩图片
        {
            int channels = 0;

            data = stbi_load_from_memory(
                reinterpret_cast<const stbi_uc*>(texture->pcData),
                static_cast<int>(texture->mWidth),
                &width,
                &height,
                &channels,
                STBI_rgb_alpha
            );

            if (!data)
                return 0;
        }
        else//未压缩图片
        {
            width = static_cast<int>(texture->mWidth);
            height = static_cast<int>(texture->mHeight);

            convertedData.resize(  static_cast<size_t>(width) * height * 4);

            for (size_t i = 0; i < static_cast<size_t>(width) * height; ++i)
            {
                convertedData[i * 4 + 0] = texture->pcData[i].r;
                convertedData[i * 4 + 1] = texture->pcData[i].g;
                convertedData[i * 4 + 2] = texture->pcData[i].b;
                convertedData[i * 4 + 3] = texture->pcData[i].a;
            }

            data = convertedData.data();
        }

        GLuint textureID;
        glGenTextures(1, &textureID);
        glBindTexture(GL_TEXTURE_2D, textureID);

        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            internalFormat,
            width,
            height,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            data
        );

        glGenerateMipmap(GL_TEXTURE_2D);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                        GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        if (texture->mHeight == 0)
            stbi_image_free(data);

        glBindTexture(GL_TEXTURE_2D, 0);

        return textureID;
    }

    Renderer renderer;
    const std::vector<aiTextureType> texture_types;
    std::string path;
    std::vector<Mesh>meshes;
    const aiScene* scene;
    public:
    std::unique_ptr<Node>rootnode;
    private:
    std::unordered_map<TextureKey, Texture,TextureKeyHash,TextureKeyEq> textureCache;
    std::vector<Material>materials;
    std::unordered_map<std::string, glm::mat4> initialNodeModelMatrixMap;

    public:

    std::vector<std::string> getInteractList() const
    {
        std::vector<std::string> result;
        result.reserve(doorMap.size() + showMap.size() + moveMap.size());
        for (const auto& [name, state] : doorMap) result.push_back(name);
        for (const auto& [name, state] : showMap) result.push_back(name);
        for (const auto& [name, state] : moveMap) result.push_back(name);
        return result;
    }

    bool setDoorState(const std::string& name, bool state)
    {
        auto found = doorMap.find(name);
        if (found == doorMap.end()) return false;
        found->second = state;
        return true;
    }

    bool toggleDoorState(const std::string& name)
    {
        auto found = doorMap.find(name);
        if (found == doorMap.end()) return false;
        found->second = !found->second;
        return true;
    }

    bool setShowState(const std::string& name, bool state)
    {
        auto found = showMap.find(name);
        if (found == showMap.end()) return false;
        found->second = state;
        return true;
    }

    bool toggleMoveState(const std::string& name)
    {
        auto found = moveMap.find(name);
        if (found == moveMap.end()) return false;
        found->second = !found->second;
        return true;
    }

    bool setMoveState(const std::string& name)
    {
        auto found = moveMap.find(name);
        if (found == moveMap.end()) return false;
        found->second = ! found->second;
        return true;
    }

    void change_red(Shader& shader,Shader& lightShader)
    {
        shader.use();
        is_red = !is_red;
        shader.setBool("red_only", is_red);
        lightShader.use();
        lightShader.setBool("red_only", is_red);
        moveMap["BSMT_Pipes_Main_246"] = !moveMap["BSMT_Pipes_Main_246"];
    }

    void bindPhotoTexture(const std::string& photoname, unsigned textureID)
    {
        unsigned FBO;
        glGenFramebuffers(1,&FBO);
        glBindFramebuffer(GL_FRAMEBUFFER, FBO);
        glFramebufferTexture2D(
            GL_FRAMEBUFFER,
            GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_2D,
            textureID,
            0
        );

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            std::cerr << "Scene FBO is incomplete!" << std::endl;
        }

        // 解绑
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        photoFBO[photoname] = std::tuple<int,int,unsigned>(PHOTO_WIDTH,PHOTO_HEIGHT,FBO);
    }

    void loadPhotoTexture(const std::string& photoname, const char* path)
    {
        unsigned FBO;
        glGenFramebuffers(1,&FBO);
        glBindFramebuffer(GL_FRAMEBUFFER, FBO);

        unsigned texture;
        glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);   
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        int width, height, nrChannels;
        stbi_set_flip_vertically_on_load(true);
        unsigned char *data = stbi_load(path, &width, &height, &nrChannels, 0);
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
            glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        else std::cout<<"Path: "<<path<<" load texture failed,check"<<std::endl;

        if (width > SCR_WIDTH || height > SCR_HEIGHT)
            std::cout<<"Warning: "<<width<<" x "<<height<<" overtake the default screen"<<std::endl;

        glGenerateMipmap(GL_TEXTURE_2D);
        stbi_image_free(data);
        glFramebufferTexture2D(
            GL_FRAMEBUFFER,
            GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_2D,
            texture,
            0
        );

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            std::cerr << "Scene FBO is incomplete!" << std::endl;
        }

        // 解绑
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        photoFBO[photoname] = std::tuple<int,int,unsigned>(width,height,FBO);
    }

    bool is_red = false;
    float currenttime;
    const Node* choosenNode;
    lights lightCollection;
    physicMachine phymachine;
    std::string rayChoosenName = "#Empty";
    std::unordered_map<std::string, bool>doorMap;
    std::unordered_map<std::string, bool>showMap;
    std::unordered_map<std::string, bool>moveMap;
    std::unordered_map<std::string, glm::mat4>moveTransformMap;
    std::unordered_map<std::string, std::tuple<int,int,unsigned>>photoFBO;
};

