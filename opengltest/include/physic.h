#pragma once
#include<thread>
#include<position.h>
#include<playercamera.h>
#include<glm/gtc/quaternion.hpp>
#include<glm/gtx/matrix_decompose.hpp>
namespace BroadPhaseLayers
{
	static constexpr JPH::BroadPhaseLayer STATIC(0);
	static constexpr JPH::BroadPhaseLayer MOVING(1);
    static constexpr JPH::uint NUM_LAYERS = 2;
};

namespace Layers
{
    static constexpr JPH::ObjectLayer STATIC = 0;
    static constexpr JPH::ObjectLayer MOVING = 1;
    static constexpr JPH::uint NUM_LAYERS = 2;
};

class ObjectLayerPairFilterImpl : public JPH::ObjectLayerPairFilter//定义物体过滤：不检查两个static layer
{
    public:
        virtual bool ShouldCollide(JPH::ObjectLayer inObject1, JPH::ObjectLayer inObject2) const override
        {
            switch (inObject1)
            {
            case Layers::STATIC:
                return inObject2 == Layers::MOVING; // Non moving only collides with moving
            case Layers::MOVING:
                return true; // Moving collides with everything
            default:
                JPH_ASSERT(false);
                return false;
            }
        }
};


class BPLayerInterfaceImpl final : public JPH::BroadPhaseLayerInterface
{
    public:
        BPLayerInterfaceImpl()
        {
            mObjectToBroadPhase[Layers::STATIC] = BroadPhaseLayers::STATIC;
            mObjectToBroadPhase[Layers::MOVING] = BroadPhaseLayers::MOVING;
        }

        virtual JPH::uint GetNumBroadPhaseLayers() const override
        {
            return BroadPhaseLayers::NUM_LAYERS;
        }

        virtual JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer inLayer) const override
        {
            JPH_ASSERT(inLayer < Layers::NUM_LAYERS);
            return mObjectToBroadPhase[inLayer];
        }

    private:
        JPH::BroadPhaseLayer mObjectToBroadPhase[Layers::NUM_LAYERS];
};

class ObjectVsBroadPhaseLayerFilterImpl : public JPH::ObjectVsBroadPhaseLayerFilter//通过此检查的物体允许进入broadphase检查
{
public:
	virtual bool ShouldCollide(JPH::ObjectLayer inLayer1, JPH::BroadPhaseLayer inLayer2) const override
	{
		switch (inLayer1)
		{
		case Layers::STATIC:
			return inLayer2 == BroadPhaseLayers::MOVING;
		case Layers::MOVING:
			return true;
		default:
			JPH_ASSERT(false);
			return false;
		}
	}
};

class Player 
{
    public:
    JPH::Ref<JPH::CharacterVirtual> playerCharacter;
    std::shared_ptr<playerCamera>camera;
    glm::vec3 velocity;
    float moveSpeed = 3.0f;
    const JPH::Vec3 gravity = JPH::Vec3(0.0f, -9.81f, 0.0f);
    float jumpSpeed = 5.0f;
    JPH::DefaultBroadPhaseLayerFilter bpLayer;
    JPH::DefaultObjectLayerFilter dolayer;
    JPH::BodyFilter bodyFilter;
    JPH::ShapeFilter shapeFilter;

    Player(
        JPH::PhysicsSystem& system, 
        ObjectVsBroadPhaseLayerFilterImpl& bplayerimpl,
        ObjectLayerPairFilterImpl& objlayer,
        std::shared_ptr<playerCamera>& cam
    ):
        bpLayer(bplayerimpl,Layers::MOVING),
        dolayer(objlayer, Layers::MOVING),
        camera(cam)
    {
        createPlayer(system);
    }

    void createPlayer(JPH::PhysicsSystem& system)
    {
        JPH::Ref<JPH::Shape> capsule = new JPH::CapsuleShape(0.3f, 0.25f);

        JPH::CharacterVirtualSettings settings;

        settings.mShape = capsule;
        settings.mMaxSlopeAngle = JPH::DegreesToRadians(45.0f);
        settings.mMaxStrength = 100.0f;

        auto position = JPH::Vec3(camera->Position.x,camera->Position.y - 0.75,camera->Position.z);
        playerCharacter = new JPH::CharacterVirtual(&settings,position,JPH::Quat::sIdentity(),&system);
    }

    // processes input received from any keyboard-like input system. Accepts input parameter in the form of camera defined ENUM (to abstract it from windowing systems)
    void update(float deltaTime ,JPH::TempAllocatorImpl& allocator)
    {

        JPH::CharacterVirtual::ExtendedUpdateSettings updateSettings;
        
        auto movDir = camera->getDir();
        //auto RmovDir = JPH::RVec3(movDir.x,movDir.y,movDir.z);

        glm::vec3 horizontalVelocity = movDir * moveSpeed;
        float verticalVelocity = playerCharacter->GetLinearVelocity().GetY();//向下速度
        if (playerCharacter->GetGroundState() == JPH::CharacterBase::EGroundState::OnGround && verticalVelocity <= 0.0f)
        {
            verticalVelocity = 0.0f;
        }
        else
        {
            verticalVelocity += gravity.GetY() * deltaTime ;
        }

        playerCharacter->SetLinearVelocity(JPH::Vec3(
            horizontalVelocity.x,
            verticalVelocity,
            horizontalVelocity.z
        ));

        playerCharacter->ExtendedUpdate(deltaTime,gravity,updateSettings,bpLayer,dolayer,bodyFilter,shapeFilter,allocator);
        const auto& position = playerCharacter->GetPosition();
        
        camera->Position =glm::vec3(position.GetX(),position.GetY(),position.GetZ()) + glm::vec3(0.0f, 0.75f, 0.0f);
    }
};

class physicMachine 
{
    public:
    const JPH::uint cMaxBodies = 1024;
    JPH::PhysicsSystem system;
    std::unique_ptr<Player> player;
    BPLayerInterfaceImpl broad_phase_layer_interface;
    ObjectVsBroadPhaseLayerFilterImpl object_vs_broadphase_layer_filter;
    ObjectLayerPairFilterImpl object_vs_object_layer_filter;
    std::unique_ptr<JPH::TempAllocatorImpl> allocator;
    std::shared_ptr<playerCamera>cam;
    

    physicMachine(std::shared_ptr<playerCamera>& cam):
    player{nullptr},
    allocator(nullptr),
    cam(cam)
    {}
    
    void init()
    {
        JPH::RegisterDefaultAllocator();
        allocator = std::make_unique<JPH::TempAllocatorImpl>(10 * 1024 * 1024);
        JPH::Factory::sInstance = new JPH::Factory(); 

        // Register all physics types with the factory and install their collision handlers with the CollisionDispatch class.
        JPH::RegisterTypes();

        JPH::JobSystemThreadPool job_system(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, std::thread::hardware_concurrency() - 1);

        const JPH::uint cNumBodyMutexes = 0;
        const JPH::uint cMaxBodyPairs = 1024;
        const JPH::uint cMaxContactConstraints = 1024;

        system.Init(
            cMaxBodies, 
            cNumBodyMutexes, 
            cMaxBodyPairs, 
            cMaxContactConstraints, 
            broad_phase_layer_interface, 
            object_vs_broadphase_layer_filter, 
            object_vs_object_layer_filter);
        player = std::make_unique<Player>(system,object_vs_broadphase_layer_filter,object_vs_object_layer_filter,cam);
        capsuleG = new JPH::CapsuleShape(0.4f, 0.1f);
    }

    void loadDynamicPhysics(
        std::unique_ptr<Node>& node, 
        const std::vector<Mesh>& meshes,
        const std::vector<Material>&materials)
    {
        JPH::VertexList vertices;
        JPH::IndexedTriangleList triangles;
        vertices.reserve(1024);
        triangles.reserve(1024);
        if (node->hasIndices)
            for (auto indice: node->meshIndices)
            {
                auto& mesh = meshes[indice];

                if (materials[mesh.materialIndex].alphaMode == BLEND)
                {
                    return;
                }
                const uint32_t baseVertex = static_cast<uint32_t>(vertices.size());

                for (const auto& vertex : mesh.vertices)
                {
                    auto position = vertex.position;
                    vertices.emplace_back(position.x,position.y,position.z);
                }

                for (int i = 0; i < mesh.indices.size(); i+=3)
                {
                    triangles.emplace_back(
                        baseVertex + mesh.indices[i],
                        baseVertex + mesh.indices[i+1],
                        baseVertex + mesh.indices[i+2]);
                }
            }
         
        for (auto& child : node->children)
        {
            processDynamicNode(child, meshes,vertices,triangles,materials);
        }
        
        if (vertices.empty() || triangles.empty())return;

        JPH::MeshShapeSettings meshSettings(
            vertices,
            triangles
        );
        meshSettings.mBuildQuality = JPH::MeshShapeSettings::EBuildQuality::FavorRuntimePerformance;
        JPH::ShapeSettings::ShapeResult result = meshSettings.Create();
        if (result.HasError())
        {
            std::cout << result.GetError() << std::endl;
            return;
        }
        JPH::BodyCreationSettings bodySettings(
        result.Get(),
        JPH::RVec3::sZero(),
        JPH::Quat::sIdentity(),
        JPH::EMotionType::Static,
        Layers::STATIC
        );
        JPH::BodyID bodyID = system.GetBodyInterface().CreateAndAddBody(bodySettings, JPH::EActivation::DontActivate);

        node->bodyID = bodyID;
        auto setting = std::pair<std::string,const glm::mat4*>(node->name,&node->modelMatrix);
        DynamicMap[bodyID] = setting; 
        
    }

    void loadStaticPhysics(
        std::unique_ptr<Node>& node, 
        const std::vector<Mesh>& meshes,
        const std::vector<Material>&materials)
    {
        JPH::VertexList vertices;
        JPH::IndexedTriangleList triangles;
        if (node->name == "LBL_BASEMENT_STAIRS_213")return;
        
        vertices.reserve(1024);
        triangles.reserve(1024);
        if (node->hasIndices)
            for (auto indice: node->meshIndices)
            {
                auto& mesh = meshes[indice];

                if (materials[mesh.materialIndex].alphaMode == BLEND)
                {
                    return;
                }
                const uint32_t baseVertex = static_cast<uint32_t>(vertices.size());

                for (const auto& vertex : mesh.vertices)
                {
                    auto position = vertex.position;
                    position = node->modelMatrix * glm::vec4(position,1.0f);
                    vertices.emplace_back(position.x,position.y,position.z);
                }

                for (int i = 0; i < mesh.indices.size(); i+=3)
                {
                    triangles.emplace_back(
                        baseVertex + mesh.indices[i],
                        baseVertex + mesh.indices[i+1],
                        baseVertex + mesh.indices[i+2]);
                }
            }

        for (auto& child : node->children)
        {
            processNode(child, meshes,vertices,triangles,materials);
        }

        if (vertices.empty() || triangles.empty())return;

        JPH::MeshShapeSettings meshSettings(
            vertices,
            triangles
        );

        meshSettings.mBuildQuality = JPH::MeshShapeSettings::EBuildQuality::FavorRuntimePerformance;

        JPH::ShapeSettings::ShapeResult result = meshSettings.Create();

        if (result.HasError())
        {
            std::cout << result.GetError() << std::endl;
            return;
        }

        JPH::BodyCreationSettings bodySettings(
        result.Get(),
        JPH::RVec3::sZero(),
        JPH::Quat::sIdentity(),
        JPH::EMotionType::Static,
        Layers::STATIC
        );

        JPH::BodyID bodyID = system.GetBodyInterface().CreateAndAddBody(bodySettings, JPH::EActivation::DontActivate);
        node->bodyID = bodyID;
        StaticMap[bodyID] = node->name;
    }
    
    void processNode(std::unique_ptr<Node>& node, const std::vector<Mesh>& meshes,JPH::VertexList& vertices, JPH::IndexedTriangleList& triangles,const std::vector<Material>& materials)
    {
        
            for (auto indice: node->meshIndices)
            {
                const uint32_t baseVertex = static_cast<uint32_t>(vertices.size());
                auto& mesh = meshes[indice];

                if (materials[mesh.materialIndex].alphaMode == BLEND)
                {
                    return;
                }

                for (const auto& vertex : mesh.vertices)
                {
                    auto position = vertex.position;
                    position = node->modelMatrix * glm::vec4(position,1.0f);
                    vertices.emplace_back(position.x,position.y,position.z);
                }

                for (int i = 0; i < mesh.indices.size(); i+=3)
                {
                    triangles.emplace_back(
                        baseVertex + mesh.indices[i],
                        baseVertex + mesh.indices[i+1],
                        baseVertex + mesh.indices[i+2]);
                }
            }

            if (node->children.empty())return;

            for (auto& child : node->children)
            {
                processNode(child, meshes,vertices,triangles,materials);
            }
    }

     void processDynamicNode(std::unique_ptr<Node>& node, const std::vector<Mesh>& meshes,JPH::VertexList& vertices, JPH::IndexedTriangleList& triangles,const std::vector<Material>& materials)
    {
            for (auto indice: node->meshIndices)
            {
                const uint32_t baseVertex = static_cast<uint32_t>(vertices.size());
                auto& mesh = meshes[indice];

                if (materials[mesh.materialIndex].alphaMode == BLEND)
                {
                    return;
                }

                for (const auto& vertex : mesh.vertices)
                {
                    auto position = vertex.position;
                    position = node->localTransform * glm::vec4(position,1.0f);//动态物体：造型时做局部变换 整体变换留到update中进行
                    vertices.emplace_back(position.x,position.y,position.z);
                }

                for (int i = 0; i < mesh.indices.size(); i+=3)
                {
                    triangles.emplace_back(
                        baseVertex + mesh.indices[i],
                        baseVertex + mesh.indices[i+1],
                        baseVertex + mesh.indices[i+2]);
                }
            }

            if (node->children.empty())return;

            for (auto& child : node->children)
            {
                processDynamicNode(child, meshes,vertices,triangles,materials);
            }
    }

    void removebody(const JPH::BodyID& id)
    {
        system.GetBodyInterface().RemoveBody(id);
        system.GetBodyInterface().DestroyBody(id);
    }

    ~physicMachine()
    {
        JPH::UnregisterTypes();
        delete JPH::Factory::sInstance;
	    JPH::Factory::sInstance = nullptr;
    }

    bool rayCast(
    const JPH::RVec3& origin,
    const JPH::Vec3& direction,
    float maxDistance,
    JPH::RayCastResult& hit)
    {
        JPH::RayCast ray(
            origin,
            direction.Normalized() * maxDistance
        );

        return system.GetNarrowPhaseQuery().CastRay(JPH::RRayCast(ray), hit);
    }

    bool ray_cast(const glm::vec3& position, glm::vec3& direction,float maxDistance,
    JPH::RayCastResult& hit)
    {
        return rayCast(JPH::RVec3(position.x,position.y,position.z), JPH::Vec3(direction.x,direction.y,direction.z),
        maxDistance,hit);
    }

    void update(float deltaTime)
    {
        //更新场景
        std::vector<JPH::BodyID> wait_for_delete;

        for (auto&[bodyId, setting] : DynamicMap)
        {
            auto&[name,matrix] = setting;
            glm::quat Gqua;
            glm::vec3 scale;
            glm::vec3 position,skew;
            glm::vec4 pers;

            if (*matrix == glm::mat4{0.0f})
            {
                wait_for_delete.emplace_back(bodyId);
                continue;
            }
            if (glm::decompose(*matrix,scale,Gqua,position,skew,pers))
            {
                auto Jqua = JPH::Quat(Gqua.x,Gqua.y,Gqua.z,Gqua.w);
                auto Jposition = JPH::RVec3(position.x,position.y,position.z);
                system.GetBodyInterface().SetPositionAndRotation(
                bodyId,
                Jposition,
                Jqua,
                JPH::EActivation::DontActivate);
            }
            else  
            {
                std::cout<<name<<"DECOMPOSE FALSE!!!"<<std::endl;
            }
        }

        for (const auto& id : wait_for_delete)
        {
            DynamicMap.erase(DynamicMap.find(id));
            removebody(id);
        }

        //更新碰撞体位置
        this->player->update(deltaTime,*allocator);
    }

    bool shouldShow(glm::vec3 position)
    {

        auto Jpos = JPH::Vec3(position.x, position.y,position.z);
        
        JPH::CollideShapeSettings settings{};
        JPH::AnyHitCollisionCollector<JPH::CollideShapeCollector> collector;

        system.GetNarrowPhaseQuery().CollideShape(capsuleG, JPH::Vec3::sReplicate(1.0f),  JPH::Mat44::sTranslation(Jpos), settings, JPH::RVec3Arg::sReplicate(1.0f), collector);
        if (collector.HadHit())
        {
            auto iter1 = StaticMap.find(collector.mHit.mBodyID2);
            auto iter2 = DynamicMap.find(collector.mHit.mBodyID2);
            if (iter1 != StaticMap.end())
                std::cout<<iter1->second<<"\r";
            else std::cout<<iter2->second.first<<"\r";
        }
    
        return !collector.HadHit();
    }

    JPH::Ref<JPH::Shape> capsuleG;
    std::unordered_map<JPH::BodyID, std::pair<std::string,const glm::mat4*>>DynamicMap;
    std::unordered_map<JPH::BodyID, std::string>StaticMap;
};

