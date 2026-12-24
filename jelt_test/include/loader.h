#pragma once 
#include "config.h"
#include "shader.h"
#include <memory>
#include<render.h>
#include<camera.h>
#include <unordered_map>
#include<physic.h>

//#define LOADER_DBG

class Loader 
{

    public:

    Loader(std::string path,std::shared_ptr<playerCamera>& cam):
    path(path),
    rootnode(std::make_unique<Node>()),
    phymachine(cam),
    texture_types{
    aiTextureType_BASE_COLOR,
    aiTextureType_NORMALS,
    aiTextureType_METALNESS,
    aiTextureType_DIFFUSE_ROUGHNESS,
    aiTextureType_AMBIENT_OCCLUSION,
    aiTextureType_EMISSIVE
    }
    {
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
            throw std::runtime_error("Cannot load " + path);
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
        finalizeDebugSelections();

        phymachine.init();
        for (auto& node : rootnode->children[0]->children[0]->children)
        {
            if (!node->has_amm)
                phymachine.loadStaticPhysics(node, meshes,materials);
            else  
                phymachine.loadDynamicPhysics(node, meshes,materials);
        }
        phymachine.system.OptimizeBroadPhase();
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

        //门处理
        if (isDoorName(mynode->name))
        {
            mynode->able_interact = true;
            mynode->config = zzz_h_uuu::make_any<std::shared_ptr<config_v<door_config>>>(std::make_shared<door_config>("door.txt",mynode->name));
            mynode->tag = CONF_TAG::DOOR;
            //mynode->localTransform = mynode->localTransform * ptr->initialize_mode();
            // mynode->localTransform =mynode->localTransform *
            //     glm::rotate(
            // glm::mat4(1.0f),
            // glm::radians(-50.0f),
            // glm::vec3(0.0f, 1.0f, 0.0f)
            // );
        }
        else  
        {
            mynode->tag = CONF_TAG::NONE;
        }

        //完成初始场景变换后 设置全局矩阵
        mynode->modelMatrix = fatherModelMatrix * mynode->localTransform;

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

    static bool isDoorName(const std::string& name)
    {
        return name.rfind("ARCH_Door_", 0) == 0 ||
               name.rfind("BSMT_Door_", 0) == 0;
    }

    static bool isCabinetCategory(const std::string& name)
    {
        return name.find("Fridge") != std::string::npos ||
               name.find("Toilet") != std::string::npos ||
               name.find("Wardrobe") != std::string::npos ||
               name.find("Dresser") != std::string::npos ||
               name.find("MirrorCabinet") != std::string::npos ||
               name.find("Base_") != std::string::npos ||
               name.find("Upper_") != std::string::npos ||
               name.find("Cabinet") != std::string::npos;
    }

    static bool isPhotoName(const std::string& name)
    {
        return name.find("_Photo") != std::string::npos ||
               name.find("LoosePhotos") != std::string::npos;
    }

    static bool isLightName(const std::string& name)
    {
        return name.find("_Fixture") != std::string::npos ||
               name.find("_Lamp") != std::string::npos ||
               name.find("_Bulb") != std::string::npos ||
               name.find("_Light") != std::string::npos ||
               name.find("Fixture_") != std::string::npos ||
               name.find("Lamp") != std::string::npos ||
               name.find("Bulb") != std::string::npos;
    }

    void registerDebugNode(Node* node)
    {
        if (node == nullptr)
            return;

        auto config = std::make_shared<debug_transform_config>(node->name);
        debugTransforms[node->name] = config;
        debugNodes[node->name] = node;
        node->config = zzz_h_uuu::make_any<std::shared_ptr<config_v<debug_transform_config>>>(config);
        if (node->tag != CONF_TAG::DOOR)
            node->tag = CONF_TAG::DEBUG_TRANSFORM;
        node->able_interact = true;
    }

    void registerDebugMapping(Node* node)
    {
        if (node == nullptr)
            return;

        auto config = std::make_shared<debug_transform_config>(node->name);
        debugTransforms[node->name] = config;
        debugNodes[node->name] = node;
        node->able_interact = true;
    }

    void finalizeDebugSelections()
    {
        if (rootnode == nullptr ||
            rootnode->children.empty() ||
            rootnode->children[0]->children.empty())
            return;

        auto& level = rootnode->children[0]->children[0]->children;
        for (auto& node : level)
        {
            if (isDoorName(node->name))
            {
                registerDebugMapping(node.get());
                continue;
            }

            if (isPhotoName(node->name))
                continue;

            if (node->name.rfind("FURN_", 0) != 0 &&
                node->name.rfind("PROP_", 0) != 0 &&
                node->name.rfind("BSMT_", 0) != 0 &&
                !isLightName(node->name))
                continue;

            if (isCabinetCategory(node->name))
            {
                Node* target = nullptr;
                for (auto& child : node->children)
                {
                    if (child->hasIndices)
                    {
                        target = child.get();
                        break;
                    }
                }
                if (target == nullptr)
                {
                    target = node->children.empty() ? node.get() : node->children.front().get();
                }

                registerDebugNode(target);
                debugNodes[node->name] = target;
                node->able_interact = true;
            }
            else
            {
                registerDebugNode(node.get());
            }
        }
    }

    void updateNodeMatrices(Node* node, const glm::mat4& parentMatrix)
    {
        for (auto& child : node->children)
        {
            glm::mat4 model = parentMatrix * child->localTransform;

            if (child->tag == CONF_TAG::DOOR)
            {
                auto config = child->getConfig<door_config>();
                config->is_opened = interacts[child->name];
                model = model * config->change_mode(currenttime);
            }

            auto debugIt = debugTransforms.find(child->name);
            if (debugIt != debugTransforms.end())
            {
                model = model * debugIt->second->change_mode(currenttime);
            }

            child->modelMatrix = model;
            updateNodeMatrices(child.get(), model);
        }
    }


    void getGlobalMatrix(std::unique_ptr<Node>& rootnode)
    {
        updateNodeMatrices(rootnode.get(), rootnode->modelMatrix);
    }

    const auto& editableNodes() const { return debugNodes; }
    const auto& editableTransforms() const { return debugTransforms; }
    const auto& geometry() const { return meshes; }
    float viewportAspect = float(SCR_WIDTH) / SCR_HEIGHT;

    void selectDebugObject(const std::string& name)
    {
        auto it = debugNodes.find(name);
        selectedDebugNode = it == debugNodes.end() ? nullptr : it->second;
    }

    std::shared_ptr<debug_transform_config> selectedDebugTransform() const
    {
        if (selectedDebugNode == nullptr)
            return nullptr;

        auto it = debugTransforms.find(selectedDebugNode->name);
        return it == debugTransforms.end() ? nullptr : it->second;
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
        glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), viewportAspect, 0.1f, 100.0f);
        CollectDrawItems(rootnode, viewMatrix,projection);
        //draw choosenNode
        renderer.draw(
            shader, outlineShader, &this->choosenNode, selectedDebugNode,
            true
        );
    }
    #endif
    
    void draw(Shader& shader,Shader& outlineShader,const Camera& camera)
    {
        auto viewMatrix = camera.GetViewMatrix();
        glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), viewportAspect, 0.1f, 100.0f);
        CollectDrawItems(rootnode, viewMatrix,projection);
        renderer.draw(
            shader, outlineShader, &this->choosenNode, selectedDebugNode,
            true
        );
    }

    void draw(Shader& shader,Shader& outlineShader,const playerCamera& camera)
    {
        auto viewMatrix = camera.GetViewMatrix();
        glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), viewportAspect, 0.1f, 100.0f);
        CollectDrawItems(rootnode, viewMatrix,projection);
        renderer.draw(
            shader, outlineShader, &this->choosenNode, selectedDebugNode,
            true
        );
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
            config->is_opened = interacts[config->name];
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
    const Node* currentOwner = nullptr
    )
    //遍历node树，创建drawitem
    {
        auto global_model = node->modelMatrix;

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
            CollectDrawItems(pnode,viewMatrix,projection,currentOwner);
        }
    }


    bool has_amm(const std::string& name)
    {
        for (const auto& n : interacts)
        {
            if (name == n.first)return true;
        }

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

    public:
    std::unordered_map<std::string, bool>interacts = 
    {
        {"ARCH_Door_Entrance_32",0},
        {"ARCH_Door_Living_33",0},
        {"ARCH_Door_Kitchen_34",0},
        {"ARCH_Door_Bedroom_35",0},
        {"ARCH_Door_Bath_36",0},
        {"ARCH_Door_Closet_37",0},
        {"ARCH_Door_HallDoor_38",0},
        {"ARCH_Door_Basement_39",0},
        {"BSMT_Door_P1_MainCorridor_231",0},
        {"BSMT_Door_Storage_233",0},
        {"BSMT_Door_Workshop_235",0},
        {"BSMT_Door_Electrical_237",0}
    };
    float currenttime;
    const Node* choosenNode = nullptr;
    const Node* selectedDebugNode = nullptr;
    physicMachine phymachine;

    private:
    std::unordered_map<std::string, std::shared_ptr<debug_transform_config>> debugTransforms;
    std::unordered_map<std::string, Node*> debugNodes;
};

