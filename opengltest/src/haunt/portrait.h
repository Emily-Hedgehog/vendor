#pragma once

namespace haunt {
// A photo-only material. The scene and the engine's ghost program are unchanged.
class Portrait {
    Shader shader{"resources/textures/haunt.vs","resources/textures/haunt.fs"};
    GLuint texture=0;
    float aspect=1;
public:
    Portrait() {
        int width=0,height=0;
        stbi_set_flip_vertically_on_load(true);
        auto* data=stbi_load("resources/textures/haunt.png",&width,&height,nullptr,STBI_rgb_alpha);
        if (!data) {
            std::cerr<<"ERROR::Cannot load resources/textures/haunt.png\n";
            return;
        }
        aspect=float(width)/height;
        GLint previous;
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
        glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,data);
        stbi_image_free(data);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D,previous);
    }
    Portrait(const Portrait&)=delete;
    Portrait& operator=(const Portrait&)=delete;
    ~Portrait() {
        glDeleteTextures(1,&texture);
        glDeleteProgram(shader.ID);
    }
    void draw(gameEngine& engine,float offset) {
        if (!texture) return;
        const auto& camera=*engine.playercam;
        auto projection=glm::perspective(glm::radians(camera.Zoom),float(SCR_WIDTH)/SCR_HEIGHT,0.1f,100.f);
        shader.use();
        shader.setMat4("viewProjection",projection*glm::translate(camera.GetViewMatrix(),glm::vec3(0,offset,0)));
        shader.setFloat("aspect",aspect);
        GLint unit,previous,base,src,dst,srcAlpha,dstAlpha;
        glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);
        // Ghost::draw binds its default texture on unit zero.
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&base);
        glActiveTexture(GL_TEXTURE1);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
        glGetIntegerv(GL_BLEND_SRC_RGB,&src);
        glGetIntegerv(GL_BLEND_DST_RGB,&dst);
        glGetIntegerv(GL_BLEND_SRC_ALPHA,&srcAlpha);
        glGetIntegerv(GL_BLEND_DST_ALPHA,&dstAlpha);
        const bool blending=glIsEnabled(GL_BLEND);
        glBindTexture(GL_TEXTURE_2D,texture);
        shader.setInt("apparition",1);
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
        engine.ghost->draw(shader);
        glBlendFuncSeparate(src,dst,srcAlpha,dstAlpha);
        if (!blending) glDisable(GL_BLEND);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D,base);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D,previous);
        glActiveTexture(unit);
    }
};
}
