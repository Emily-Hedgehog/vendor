#pragma  once
#include<engine.h>

unsigned int loadSkyboxTexture(const std::vector<std::string>& paths);//返回激活纹理编号

unsigned int loadSkyBox();//返回VAO下标

void drawSkyBox(const Shader& shader,unsigned int VAO, unsigned int textureID, const glm::mat4& view, const glm::mat4 projection);
