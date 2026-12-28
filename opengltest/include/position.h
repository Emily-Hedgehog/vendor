#pragma once
#include "shader.h"
#include <glad/gl.h>
#include<material.h>
#include<config.h>
#include <memory>
#include<Jolt/Jolt.h>

#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyActivationListener.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include<Jolt/Math/Float3.h>
#include<Jolt/Physics/Collision/Shape/MeshShape.h>
#include<Jolt/Physics/Collision/RayCast.h>
#include<Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include<Jolt/Physics/Collision/CastResult.h>
#include<Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include<Jolt/Physics/Collision/CollideShape.h>
#include<Jolt/Physics/Collision/CollisionCollectorImpl.h>
JPH_SUPPRESS_WARNINGS

struct Vertex {
    public:
    Vertex(const glm::vec3& position,const glm::vec3& normal,const glm::vec2 tex[AI_MAX_NUMBER_OF_TEXTURECOORDS], const glm::vec3& tangent = glm::vec3(0.0f), const glm::vec3& bitangent = glm::vec3(0.0f))
        : position(position), normal(normal), tangent(tangent), bitangent(bitangent) 
        {
            for (int i = 0; i < AI_MAX_NUMBER_OF_TEXTURECOORDS; i++)
            {
                texcoord[i] = tex[i];
            }
        }

    //private:
    friend struct Mesh;
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 texcoord[AI_MAX_NUMBER_OF_TEXTURECOORDS];
    glm::vec3 tangent;
    glm::vec3 bitangent;
};

struct BoundingBox
{
    glm::vec3 min;
    glm::vec3 max;

    glm::vec3 center() const
    {
        return (min + max) * 0.5f;
    }


    static BoundingBox calculateBoundingBox(const aiMesh* mesh)
    {
        BoundingBox box;

        box.min = glm::vec3(
            std::numeric_limits<float>::max()
        );

        box.max = glm::vec3(
            std::numeric_limits<float>::lowest()
        );

        for (unsigned int i = 0; i < mesh->mNumVertices; ++i)
        {
            glm::vec3 position(
                mesh->mVertices[i].x,
                mesh->mVertices[i].y,
                mesh->mVertices[i].z
            );

            box.min = glm::min(box.min, position);
            box.max = glm::max(box.max, position);
        }

        return box;
    }
};


class Mesh 
{
    friend class Loader;
    public:

    unsigned int VAO = 0;
    unsigned int light_depth_VAO = 0;
    unsigned int outlineVAO = 0;
    BoundingBox aabb;
    void drawMesh(Shader& shader,const Material& material)const
    {
        //if (material.alphaMode == BLEND)return;
        //配置材质
        shader.setVec4(  "baseColorFactor",material.baseColor);

        shader.setFloat("metallicFactor", material.metallic);

        shader.setFloat("roughnessFactor",material.roughness);

        shader.setVec3("emissiveFactor",material.emissive);

        auto bindSlot = [&](
            aiTextureType type,const char* samplerName,
            const char* hasTextureName,
            const char* uvName,
            unsigned int unit)
        {
            auto slot = material.findTextureSlot(type);

            bool valid = slot.has_value() && slot->textureIndex != 0
                            && slot->uvIndex < 4;

            if (valid)
            {
                glActiveTexture(GL_TEXTURE0 + unit);
                glBindTexture(GL_TEXTURE_2D, slot->textureIndex);

                shader.setInt(samplerName, unit);
                shader.setInt(uvName, slot->uvIndex);
            }

            shader.setBool(hasTextureName, valid);
        };

        // Base color
        bindSlot(
            aiTextureType_BASE_COLOR,
            "baseColorMap",
            "hasBaseColorMap",
            "baseColorUV",
            0
        );

        // Metallic-Roughness
        auto mrSlot = material.findTextureSlot(aiTextureType_METALNESS);
        bool hasMR = mrSlot.has_value() &&mrSlot->textureIndex != 0 &&mrSlot->uvIndex < 4;
        if (hasMR)
        {
            glActiveTexture(GL_TEXTURE1);

            glBindTexture(
                GL_TEXTURE_2D,
                mrSlot->textureIndex
            );

            shader.setInt("metallicRoughnessMap", 1);
            shader.setInt("metallicRoughnessUV", mrSlot->uvIndex);
        }

        shader.setBool("hasMetallicRoughnessMap", hasMR);

        bindSlot(
            aiTextureType_NORMALS,
            "normalMap",
            "hasNormalMap",
            "normalUV",
            2
        );

        bindSlot(
            aiTextureType_AMBIENT_OCCLUSION,
            "aoMap",
            "hasAOMap",
            "aoUV",
            3
        );

        bindSlot(
            aiTextureType_EMISSIVE,
            "emissiveMap",
            "hasEmissiveMap",
            "emissiveUV",
            4
        );


        // 绘制网格
        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }

    void draw_outline_mesh(const Shader& shader)const
    {
        shader.use();
        glBindVertexArray(outlineVAO);
        glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }

    void draw_light_mesh(const Shader& shader)const
    {
        shader.use();
        glBindVertexArray(light_depth_VAO);
        glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }

    Mesh(Mesh&) = delete;
    Mesh()=default;
    Mesh(Mesh&& other) noexcept
        : vertices(std::move(other.vertices)),
          indices(std::move(other.indices)),
          materialIndex(other.materialIndex),
          VBO(other.VBO),
          VAO(other.VAO),
          EBO(other.EBO),
          aabb(other.aabb),
          light_depth_VAO(other.light_depth_VAO),
          outlineVAO(other.outlineVAO)
    {
        other.VBO = 0;
        other.VAO = 0;
        other.EBO = 0;
        other.outlineVAO = 0;
        other.light_depth_VAO = 0;
    }

    Mesh(std::vector<Vertex> vertices, std::vector<unsigned int> indices, unsigned int materialIndex, const BoundingBox& aabb)
        : vertices(std::move(vertices)), indices(std::move(indices)), materialIndex(materialIndex),aabb(aabb)
    {
        setupmesh();
    }
    ~Mesh()
    {
        glDeleteVertexArrays(1, &VAO);
        glDeleteBuffers(1, &VBO);
        glDeleteBuffers(1, &EBO);
    }
    
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    void setupmesh()//装填VAO，VBO，EBO
    {
        glGenVertexArrays(1,&VAO);
        
        glGenBuffers(1,&VBO);
       
        glGenBuffers(1,&EBO);

        glBindVertexArray(VAO); 

        glBindBuffer(GL_ARRAY_BUFFER,VBO);
        glBufferData(GL_ARRAY_BUFFER,vertices.size()* sizeof(Vertex),&vertices[0],GL_STATIC_DRAW);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offsetof(Vertex,position));
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offsetof(Vertex,normal));
        glEnableVertexAttribArray(1);

        glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offsetof(Vertex,tangent));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(3,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offsetof(Vertex,bitangent));
        glEnableVertexAttribArray(3);

        for (unsigned int i = 0;i < AI_MAX_NUMBER_OF_TEXTURECOORDS; ++i)
        {
            glEnableVertexAttribArray(4 + i);

            glVertexAttribPointer(
                4 + i,
                2,
                GL_FLOAT,
                GL_FALSE,
                sizeof(Vertex),
                (void*)(offsetof(Vertex, texcoord)+ i * sizeof(glm::vec2))
            );
        }

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,indices.size() * sizeof(unsigned int),&indices[0],GL_STATIC_DRAW);

        glBindVertexArray(0);
        
        //边框绘制
        glGenVertexArrays(1,&outlineVAO);
        glBindVertexArray(outlineVAO);
        glBindBuffer(GL_ARRAY_BUFFER,VBO);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offsetof(Vertex,position));
        glEnableVertexAttribArray(0);
        glBindVertexArray(0);

        //深度采样
        glGenVertexArrays(1,&light_depth_VAO);
        glBindVertexArray(light_depth_VAO);
        glBindBuffer(GL_ARRAY_BUFFER,VBO);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,EBO);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offsetof(Vertex,position));
        glEnableVertexAttribArray(0);
        glBindVertexArray(0);
    }

    unsigned int materialIndex = 0;
    unsigned int VBO = 0;
    unsigned int EBO = 0;
};


struct Node 
{
    Node() = default;
    ~Node() = default;
    std::string name;
    glm::mat4 localTransform{1.0f};
    glm::mat4 modelMatrix{1.0f};
    bool hasIndices;
    std::vector<unsigned int> meshIndices;
    std::vector<std::unique_ptr<Node>> children;
    bool has_amm = false;
    zzz_h_uuu::zany config;
    CONF_TAG tag;
    JPH::BodyID bodyID;

};
