#pragma once
#include<position.h>
#include<thread>
#include <cmath>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/CollideShape.h>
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
    float walkSpeed = 3.0f;
    float runSpeed = 5.0f;
    bool runHeld = false;
    const JPH::Vec3 gravity = JPH::Vec3(0.0f, -9.81f, 0.0f);
    static constexpr float jumpHeight = 0.50f;
    bool jumpRequested = false;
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

        const glm::vec3 horizontalVelocity = movDir * (runHeld ? runSpeed : walkSpeed);
        float verticalVelocity = playerCharacter->GetLinearVelocity().GetY();
        const bool grounded = playerCharacter->GetGroundState() == JPH::CharacterBase::EGroundState::OnGround;
        if (grounded && verticalVelocity <= 0.0f)
        {
            // Use the average velocity over the first step to account for gravity.
            verticalVelocity = jumpRequested
                ? glm::sqrt(-2.0f * gravity.GetY() * jumpHeight) + 0.5f * gravity.GetY() * deltaTime
                : 0.0f;
        }
        else
            verticalVelocity += gravity.GetY() * deltaTime;
        // Consume airborne presses too, so landing never triggers a delayed jump.
        jumpRequested = false;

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

// Keep the allocator and type registry alive for the entire physics world.
struct JoltRuntime
{
    JoltRuntime()
    {
        JPH::RegisterDefaultAllocator();
        JPH::Factory::sInstance = new JPH::Factory();
        JPH::RegisterTypes();
    }
    JoltRuntime(const JoltRuntime&) = delete;
    JoltRuntime& operator=(const JoltRuntime&) = delete;
    ~JoltRuntime()
    {
        JPH::UnregisterTypes();
        delete JPH::Factory::sInstance;
        JPH::Factory::sInstance = nullptr;
    }
};

enum class RayStatus { Invalid, Miss, Blocked, Target };

struct RayHit
{
    RayStatus status = RayStatus::Invalid;
    NodeId node = 0;
    JPH::BodyID body;
    std::string name;
    float distance = 0.0f;
    glm::vec3 point{0.0f};

    bool usable(float limit) const
    {
        return status == RayStatus::Target && std::isfinite(limit) && distance <= limit;
    }
};

class physicMachine
{
    public:
    const JPH::uint cMaxBodies = 1024;
    JoltRuntime runtime;
    BPLayerInterfaceImpl broad_phase_layer_interface;
    ObjectVsBroadPhaseLayerFilterImpl object_vs_broadphase_layer_filter;
    ObjectLayerPairFilterImpl object_vs_object_layer_filter;
    JPH::PhysicsSystem system;
    std::unique_ptr<Player> player;
    std::unique_ptr<JPH::TempAllocatorImpl> allocator;
    std::shared_ptr<playerCamera>cam;

    physicMachine(std::shared_ptr<playerCamera>& cam):
    player{nullptr},
    allocator(nullptr),
    cam(cam)
    {}
    
    void init()
    {
        allocator = std::make_unique<JPH::TempAllocatorImpl>(10 * 1024 * 1024);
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

        bind(*node, bodyID);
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
        bind(*node, bodyID);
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

    void processDynamicNode(std::unique_ptr<Node>& node, const std::vector<Mesh>& meshes,
        JPH::VertexList& vertices, JPH::IndexedTriangleList& triangles,
        const std::vector<Material>& materials, const glm::mat4& parent = glm::mat4(1.0f))
    {
        const glm::mat4 local = parent * node->localTransform;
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
                position = local * glm::vec4(position,1.0f);//动态物体：造型时做局部变换 整体变换留到update中进行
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
            processDynamicNode(child, meshes,vertices,triangles,materials,local);
        }
    }

    void clearBodies()
    {
        auto& bodies = system.GetBodyInterface();
        for (const auto& [id, binding] : bindings)
        {
            if (bodies.IsAdded(id)) bodies.RemoveBody(id);
            bodies.DestroyBody(id);
        }
        bindings.clear();
        byNode.clear();
    }

    RayHit castRay(const glm::vec3& origin, const glm::vec3& direction, float limit) const
    {
        const float length = glm::length(direction);
        if (!std::isfinite(length) || length < 1e-6f || !std::isfinite(limit) || limit <= 0 ||
            !std::isfinite(origin.x) || !std::isfinite(origin.y) || !std::isfinite(origin.z))
            return {};

        const glm::vec3 extent = (direction / length) * limit;
        JPH::RRayCast ray({origin.x, origin.y, origin.z}, {extent.x, extent.y, extent.z});
        JPH::RayCastResult hit;
        RayHit result;
        if (!system.GetNarrowPhaseQuery().CastRay(ray, hit))
        {
            result.status = RayStatus::Miss;
            return result;
        }
        const auto it = bindings.find(hit.mBodyID);
        if (it == bindings.end()) return {};
        const auto& binding = it->second;
        result.status = binding.interactive ? RayStatus::Target : RayStatus::Blocked;
        result.body = hit.mBodyID;
        result.node = binding.node;
        result.name = binding.name;
        result.distance = hit.mFraction * limit;
        result.point = origin + hit.mFraction * extent;
        return result;
    }

    // Test a candidate pose on a copy. Never move the real door through the player.
    bool overlapsPlayer(NodeId node, const glm::mat4& model) const
    {
        const auto it = byNode.find(node);
        if (it == byNode.end()) return true;
        auto candidate = system.GetBodyInterface().GetTransformedShape(it->second);
        const Pose pose(model);
        candidate.SetWorldTransform(pose.position, pose.rotation, JPH::Vec3::sReplicate(1.0f));
        JPH::CollideShapeSettings settings;
        settings.mBackFaceMode = JPH::EBackFaceMode::CollideWithBackFaces;
        // CharacterVirtual keeps this skin outside the actual capsule during recovery.
        settings.mMaxSeparationDistance = player->playerCharacter->GetCharacterPadding() + 0.001f;
        JPH::AnyHitCollisionCollector<JPH::CollideShapeCollector> contacts;
        const auto& character = *player->playerCharacter;
        candidate.CollideShape(character.GetShape(), JPH::Vec3::sReplicate(1.0f),
            character.GetCenterOfMassTransform(), settings, JPH::RVec3::sZero(), contacts);
        return contacts.HadHit();
    }

    void syncBody(NodeId node, const glm::mat4& model)
    {
        const auto it = byNode.find(node);
        if (it == byNode.end()) return;
        auto& bodies = system.GetBodyInterface();
        const auto id = it->second;
        if (model == glm::mat4(0.0f))
        {
            if (bodies.IsAdded(id)) bodies.RemoveBody(id);
            return;
        }
        const Pose pose(model);
        bodies.SetPositionAndRotationWhenChanged(id, pose.position, pose.rotation, JPH::EActivation::DontActivate);
        if (!bodies.IsAdded(id)) bodies.AddBody(id, JPH::EActivation::DontActivate);
    }

    void update(float dt)
    {
        player->update(dt, *allocator);
    }

private:
    struct Pose
    {
        JPH::RVec3 position;
        JPH::Quat rotation;

        explicit Pose(const glm::mat4& model)
        {
            glm::quat q;
            glm::vec3 scale, translation, skew;
            glm::vec4 perspective;
            if (!glm::decompose(model, scale, q, translation, skew, perspective))
                throw std::runtime_error("Invalid collider transform");
            q = glm::normalize(q);
            position = JPH::RVec3(translation.x, translation.y, translation.z);
            rotation = JPH::Quat(q.x, q.y, q.z, q.w);
        }
    };

    struct Binding
    {
        NodeId node;
        std::string name;
        bool interactive;
    };
    std::unordered_map<JPH::BodyID, Binding> bindings;
    std::unordered_map<NodeId, JPH::BodyID> byNode;

    void bind(const Node& node, JPH::BodyID id)
    {
        if (id.IsInvalid() || !node.id || !byNode.emplace(node.id, id).second)
            throw std::runtime_error("Cannot bind collider: " + node.name);
        bindings.emplace(id, Binding{node.id, node.name, node.has_amm});
    }
};
