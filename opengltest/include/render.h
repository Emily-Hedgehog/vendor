#pragma once
#include <optional>
#include<position.h>
#include<light.h>
struct DrawItem
{
    const Mesh* pmesh;
    const Material* pmaterial;
    bool able_interact = false;
    glm::mat4 modelMatrix;
    float viewdepth;
    const Node * currentOwner;

    DrawItem(
    const Node* node,
    const Mesh& mesh,
    const Material& mat,
    const glm::mat4& model,
    const glm::mat4& viewMatrix,
    const glm::mat4& projection):
    pmesh(&mesh),
    pmaterial(&mat),
    currentOwner(node),
    modelMatrix(model)
    {
        auto centerposition = mesh.aabb.center();
        auto worldposition = glm::vec3(model * glm::vec4(centerposition,1.0f));
        auto viewPos = (viewMatrix*glm::vec4{worldposition,1.0f});
        viewdepth = -viewPos.z;
        if (currentOwner != nullptr)//NDC确认视窗内物体
        {
            glm::vec4 clipPos = projection * viewPos;

            if (clipPos.w <= 0.0f)
                return;

            glm::vec3 ndc = glm::vec3(clipPos) / clipPos.w;
            able_interact = std::abs(ndc.x) < 0.5f && std::abs(ndc.y) < 0.5f && ndc.z >= -0.925f && ndc.z <= 0.925f;
            //std::cout<<"x:"<< ndc.x <<"  y: "<<ndc.y<<"  z: "<<viewdepth<<"\r";
        }
    }
};


class Renderer
{
public:

    Renderer(unsigned int cap):buffer(nullptr)
    {
        opaqueItems.reserve(cap);
        blendItems.reserve(cap);
        //设置G-Buffer信息采集纹理和FBO
        glGenFramebuffers(1,&gBufferFBO);
        glBindFramebuffer(GL_FRAMEBUFFER,gBufferFBO);

        glGenTextures(1,&normalTex);
        glBindTexture(GL_TEXTURE_2D,normalTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGB, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, normalTex, 0);

        glGenTextures(1,&posTex);
        glBindTexture(GL_TEXTURE_2D,posTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGB, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, posTex, 0);

        glGenTextures(1,&depStTex);
        glBindTexture(GL_TEXTURE_2D,depStTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8, SCR_WIDTH, SCR_HEIGHT, 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, depStTex, 0);

        glGenTextures(1,&albedoTex);
        glBindTexture(GL_TEXTURE_2D,albedoTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGB, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, albedoTex, 0);

        glGenTextures(1,&matTex);
        glBindTexture(GL_TEXTURE_2D,matTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGB, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT3, GL_TEXTURE_2D, matTex, 0);

        glGenTextures(1,&emmiTex);
        glBindTexture(GL_TEXTURE_2D,emmiTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGB, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT4, GL_TEXTURE_2D, emmiTex, 0);

        GLuint attachments[5] = {GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1,GL_COLOR_ATTACHMENT2,GL_COLOR_ATTACHMENT3,GL_COLOR_ATTACHMENT4};
        glDrawBuffers(5,attachments);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            std::cerr << "DeferFBO is incomplete!" << std::endl;
        }

        glBindFramebuffer(GL_FRAMEBUFFER,0);
        
        //设置光线渲染时使用的全屏四边形
        glGenVertexArrays(1,&quadVAO);
        glBindVertexArray(quadVAO);
        glGenBuffers(1,&VBO);
        glBindBuffer(GL_ARRAY_BUFFER,VBO);
        glBufferData(GL_ARRAY_BUFFER,sizeof(quadVertices),quadVertices,GL_STATIC_DRAW);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(float) * 5,0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE,5 * sizeof(float),  (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glBindVertexArray(0);
    }

    Renderer() = default;

    void add(
        const Node* node,
        const Mesh& mesh,
        const Material& mat,
        const glm::mat4& model,
        const glm::mat4& view,
        const glm::mat4& projection)
    {
        DrawItem item(node,mesh, mat, model, view,projection);

        if (mat.alphaMode == AlphaMode::BLEND)
            blendItems.push_back(std::move(item));
        else
            opaqueItems.push_back(std::move(item));

    }

    void draw(Shader& shader,Shader& outlineShader,lights& lightsCollection,const Node** currentChoosen,bool is_update)
    {

        ////////////////////////////////////
        if (is_update)//当发生场景更新时，执行深度测试绘制
        {
            glGetIntegerv(GL_FRAMEBUFFER_BINDING, &lightsCollection.sceneFBO);
            for (auto& m : lightsCollection.controller)
            {
                auto& config = m.second.first;
                lightsCollection.active(config);
                lightsCollection.lightDepthShader->use();
                for (const auto item : this->blendItems)
                {
                    lightsCollection.lightDepthShader->setMat4("model", item.modelMatrix);
                    item.pmesh->draw_light_mesh(*lightsCollection.lightDepthShader);
                }
                
                for (const auto item : this->opaqueItems)
                {
                    lightsCollection.lightDepthShader->use();
                    lightsCollection.lightDepthShader->setMat4("model", item.modelMatrix);
                    item.pmesh->draw_light_mesh(*lightsCollection.lightDepthShader);
                }
            }
            lightsCollection.inactive();
        }
        //////////////////////////////////////
        this->getBuffer();
        if (buffer == nullptr && raybuffer != nullptr)
        {
            *currentChoosen = raybuffer;
            buffer = raybuffer;
            if (raybuffer->name.find("DOOR") == std::string::npos)
            buffer = nullptr;
        }
            
        else *currentChoosen = buffer;

        
        std::vector<DrawItem> isChoosen;
        isChoosen.reserve(20);

        shader.use();

        shader.setVec3("lightPos", glm::vec3(0.0f, 3.0f, 0.0f));
        shader.setVec3(
            "lightIntensity",
            glm::vec3(3.0f)
        );


        // OPAQUE
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);

        //template test
        glEnable(GL_STENCIL_TEST);

        glStencilMask(0xFF);
        glClearStencil(0);
        glClear(GL_STENCIL_BUFFER_BIT);

        glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);

        for (const auto& item : opaqueItems)
        {

            glStencilMask(0x00);
            bool selected = buffer != nullptr && item.currentOwner == buffer;//选中节点的网格片段模板被设置为1
            glStencilFunc(GL_ALWAYS, 1, 0xFF); 
            glStencilMask(selected? 0xFF: 0x00);
            if (selected)
            {
                isChoosen.emplace_back(item);
                
            }
                
            shader.setMat4("model", item.modelMatrix);
            
            if (item.pmaterial->doubleSided)
            {
                glDisable(GL_CULL_FACE);
            }
            else
            {
                glEnable(GL_CULL_FACE);
                glCullFace(GL_BACK);
            }

            item.pmesh->drawMesh(shader, *item.pmaterial);

        }

        // BLEND
        std::sort(
            blendItems.begin(),
            blendItems.end(),
            [](const DrawItem& a, const DrawItem& b)
            {
                return a.viewdepth > b.viewdepth;
            }
        );

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);

        for (const auto& item : blendItems)
        {
            shader.setMat4("model", item.modelMatrix);

            item.pmesh->drawMesh(shader, *item.pmaterial);
        }

        for (const auto& item : isChoosen)//绘制选中框
        {
            glStencilFunc(GL_NOTEQUAL, 1, 0xFF);
            glStencilMask(0x00); // 禁止模板缓冲的写入
            glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
            glm::vec3 center = item.pmesh->aabb.center();

            glm::mat4 scaledModel =item.modelMatrix *
                glm::translate(glm::mat4(1.0f), center) *
                glm::scale(glm::mat4(1.0f), glm::vec3(1.05f)) *
                glm::translate(glm::mat4(1.0f), -center);

            outlineShader.use();
            outlineShader.setMat4("model", scaledModel);

            item.pmesh->draw_outline_mesh(outlineShader);
        }

        // 恢复状态
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        //glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

        opaqueItems.clear();
        blendItems.clear();
        buffer = nullptr;
        raybuffer = nullptr;
        viewdepth_buffer = std::numeric_limits<float>::max();

    }

    const Node* getChoosenNode()
    {
        return buffer;
    }


    const Node* getBuffer()
    {
        for (const auto& item : opaqueItems)
        {
            if (item.able_interact)
            {

                if (viewdepth_buffer > item.viewdepth)
                {
                    buffer = item.currentOwner;
                    viewdepth_buffer = item.viewdepth;
                }
            }
        }

        return buffer;
    }

    void deferDraw(Shader& geoShader,Shader& lightShader,Shader& shader,Shader& outlineShader,lights& lightsCollection,const Node** currentChoosen,bool is_update)
    {

        ////////////////////////////////////
        if (is_update)//当发生场景更新时，执行深度测试绘制
        {
            glGetIntegerv(GL_FRAMEBUFFER_BINDING, &lightsCollection.sceneFBO);
            for (auto& m : lightsCollection.controller)
            {
                auto& config = m.second.first;
                lightsCollection.active(config);
                lightsCollection.lightDepthShader->use();
                for (const auto item : this->blendItems)
                {
                    lightsCollection.lightDepthShader->setMat4("model", item.modelMatrix);
                    item.pmesh->draw_light_mesh(*lightsCollection.lightDepthShader);
                }
                
                for (const auto item : this->opaqueItems)
                {
                    lightsCollection.lightDepthShader->use();
                    lightsCollection.lightDepthShader->setMat4("model", item.modelMatrix);
                    item.pmesh->draw_light_mesh(*lightsCollection.lightDepthShader);
                }
            }
            lightsCollection.inactive();
        }
        //////////////////////////////////////

        this->getBuffer();
        if (buffer == nullptr && raybuffer != nullptr)
        {
            *currentChoosen = raybuffer;
            buffer = raybuffer;
            if (raybuffer->name.find("DOOR") == std::string::npos)
            buffer = nullptr;
        }
            
        else *currentChoosen = buffer;

        
        std::vector<DrawItem> isChoosen;
        isChoosen.reserve(20);

        glBindFramebuffer(GL_FRAMEBUFFER,gBufferFBO);

        // OPAQUE:geology build
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);

        //template test
        glEnable(GL_STENCIL_TEST);

        glStencilMask(0xFF);
        glClearStencil(0);
        glClear(GL_STENCIL_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);

        for (const auto& item : opaqueItems)
        {

            glStencilMask(0x00);
            bool selected = buffer != nullptr && item.currentOwner == buffer && item.currentOwner->name != "ARCH_SwitchesSockets_65";//选中节点的网格片段模板被设置为1
            glStencilFunc(GL_ALWAYS, 1, 0xFF); 
            glStencilMask(selected? 0xFF: 0x00);
            if (selected)
            {
                isChoosen.emplace_back(item);
                
            }
                
            geoShader.use();
            geoShader.setMat4("model", item.modelMatrix);
            
            if (item.pmaterial->doubleSided)
            {
                glDisable(GL_CULL_FACE);
            }
            else
            {
                glEnable(GL_CULL_FACE);
                glCullFace(GL_BACK);
            }

            item.pmesh->drawMesh(geoShader, *item.pmaterial);

        }

        //Opaque:lighting
        glBindFramebuffer(GL_FRAMEBUFFER,lightsCollection.sceneFBO);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_STENCIL_TEST);
        glClear(GL_COLOR_BUFFER_BIT);

        lightShader.use();
        
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, posTex);
        lightShader.setInt("gPosition", 0);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, normalTex);
        lightShader.setInt("gNormal", 1);

        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, albedoTex);
        lightShader.setInt("gAlbedo", 2);

        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, matTex);
        lightShader.setInt("gMaterial", 3);

        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, emmiTex);
        lightShader.setInt("gEmissive", 4);

        constexpr unsigned int gDepthUnit = 9;
        glActiveTexture(GL_TEXTURE0 + gDepthUnit);
        glBindTexture(GL_TEXTURE_2D, depStTex);
        lightShader.setInt("gDepth", gDepthUnit);

        glBindVertexArray(quadVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);

        // BLEND:sort + forward
        shader.use();
        glBindFramebuffer(GL_READ_FRAMEBUFFER,gBufferFBO);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,lightsCollection.sceneFBO);//borrow to lightCollection to retrieve the previous FBO.
        glBlitFramebuffer(
  0, 0, SCR_WIDTH, SCR_HEIGHT, 0, 0, SCR_WIDTH, SCR_HEIGHT, GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT, GL_NEAREST
        );
        glBindFramebuffer(GL_FRAMEBUFFER,lightsCollection.sceneFBO);
        std::sort(
            blendItems.begin(),
            blendItems.end(),
            [](const DrawItem& a, const DrawItem& b)
            {
                return a.viewdepth > b.viewdepth;
            }
        );

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);

        for (const auto& item : blendItems)
        {
            if (item.pmaterial->doubleSided)
            {
                glDisable(GL_CULL_FACE);
            }
            else
            {
                glEnable(GL_CULL_FACE);
                glCullFace(GL_BACK);
            }

            shader.setMat4("model", item.modelMatrix);

            item.pmesh->drawMesh(shader, *item.pmaterial);
        }

        //描边
        glEnable(GL_STENCIL_TEST);
        for (const auto& item : isChoosen)//绘制选中框
        {
            glStencilFunc(GL_NOTEQUAL, 1, 0xFF);
            glStencilMask(0x00); // 禁止模板缓冲的写入
            glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
            glm::vec3 center = item.pmesh->aabb.center();

            glm::mat4 scaledModel =item.modelMatrix *
                glm::translate(glm::mat4(1.0f), center) *
                glm::scale(glm::mat4(1.0f), glm::vec3(1.05f)) *
                glm::translate(glm::mat4(1.0f), -center);

            outlineShader.use();
            outlineShader.setMat4("model", scaledModel);

            item.pmesh->draw_outline_mesh(outlineShader);
        }

        // 恢复状态
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        //glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

        opaqueItems.clear();
        blendItems.clear();
        buffer = nullptr;
        raybuffer = nullptr;
        viewdepth_buffer = std::numeric_limits<float>::max();

    }
    std::vector<DrawItem> opaqueItems;
    std::vector<DrawItem> blendItems;
    const Node* buffer = nullptr;
    const Node* raybuffer = nullptr;
    float viewdepth_buffer = std::numeric_limits<float>::max();
    unsigned int gBufferFBO;//Gbuffer帧缓冲，绑定
    unsigned int normalTex;//法线
    unsigned int posTex;//位置
    unsigned int albedoTex;//基础反照颜色（RGB）
    unsigned int matTex;//材质（Metallic、Roughness、AO）
    unsigned int emmiTex;//自发光信息
    unsigned int depStTex;//深度纹理，绑定给透明物体渲染用

    unsigned int quadVAO;//光学运算画布渲染使用的VAO
    unsigned int VBO;
    float quadVertices[30] = {
    // position                      // texCoords
    -1.0f,  1.0f, 0.0f,  0.0f, 1.0f,
    -1.0f, -1.0f, 0.0f,  0.0f, 0.0f,
    1.0f, -1.0f, 0.0f,  1.0f, 0.0f,

    -1.0f,  1.0f, 0.0f,  0.0f, 1.0f,
    1.0f, -1.0f, 0.0f,  1.0f, 0.0f,
    1.0f,  1.0f, 0.0f,  1.0f, 1.0f
    };
};