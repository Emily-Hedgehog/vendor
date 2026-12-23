#include <glad/gl.h>
#include<skybox.h>
#include <cmath>
#include <stdexcept>

unsigned int loadSkyBox()
{
    float skyboxVertices[] = {
        // positions          
        -1.0f,  1.0f, -1.0f,
        -1.0f, -1.0f, -1.0f,
        1.0f, -1.0f, -1.0f,
        1.0f, -1.0f, -1.0f,
        1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,

        -1.0f, -1.0f,  1.0f,
        -1.0f, -1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f,  1.0f,
        -1.0f, -1.0f,  1.0f,

        1.0f, -1.0f, -1.0f,
        1.0f, -1.0f,  1.0f,
        1.0f,  1.0f,  1.0f,
        1.0f,  1.0f,  1.0f,
        1.0f,  1.0f, -1.0f,
        1.0f, -1.0f, -1.0f,

        -1.0f, -1.0f,  1.0f,
        -1.0f,  1.0f,  1.0f,
        1.0f,  1.0f,  1.0f,
        1.0f,  1.0f,  1.0f,
        1.0f, -1.0f,  1.0f,
        -1.0f, -1.0f,  1.0f,

        -1.0f,  1.0f, -1.0f,
        1.0f,  1.0f, -1.0f,
        1.0f,  1.0f,  1.0f,
        1.0f,  1.0f,  1.0f,
        -1.0f,  1.0f,  1.0f,
        -1.0f,  1.0f, -1.0f,

        -1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f,  1.0f,
        1.0f, -1.0f, -1.0f,
        1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f,  1.0f,
        1.0f, -1.0f,  1.0f
    };

    unsigned int VAO;
    unsigned int VBO;

    glGenVertexArrays(1,&VAO);
    glBindVertexArray(VAO);
    glGenBuffers(1,&VBO);
    glBindBuffer(GL_ARRAY_BUFFER,VBO);
    glBufferData(GL_ARRAY_BUFFER,sizeof(skyboxVertices),skyboxVertices,GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,3*sizeof(float),(void*)0);

    return VAO;
}


unsigned int loadSkyboxTexture(const std::vector<std::string>& paths)
{
    constexpr std::size_t faceCount = 6;
    constexpr int faceSize = 512;
    constexpr int channels = 3;

    if (paths.size() != faceCount)
        throw std::invalid_argument("A cubemap must have exactly six faces");

    std::vector<std::vector<unsigned char>> faces;
    faces.reserve(faceCount);
    for (const std::string& path : paths)
    {
        int width = 0;
        int height = 0;
        unsigned char* data = stbi_load(path.c_str(), &width, &height, nullptr, channels);
        if (!data)
            throw std::runtime_error("Cubemap texture failed to load at path: " + path);

        faces.emplace_back(static_cast<std::size_t>(faceSize) * faceSize * channels);
        for (int y = 0; y < faceSize; ++y)
        {
            const float sourceY = std::clamp(
                (y + 0.5f) * height / faceSize - 0.5f, 0.0f, static_cast<float>(height - 1)
            );
            const int y0 = static_cast<int>(sourceY);
            const int y1 = std::min(y0 + 1, height - 1);
            const float fy = sourceY - y0;

            for (int x = 0; x < faceSize; ++x)
            {
                const float sourceX = std::clamp(
                    (x + 0.5f) * width / faceSize - 0.5f, 0.0f, static_cast<float>(width - 1)
                );
                const int x0 = static_cast<int>(sourceX);
                const int x1 = std::min(x0 + 1, width - 1);
                const float fx = sourceX - x0;

                for (int channel = 0; channel < channels; ++channel)
                {
                    const auto sample = [data, width, channel, channels](int sx, int sy)
                    {
                        return data[(static_cast<std::size_t>(sy) * width + sx) * channels + channel];
                    };
                    const float top = sample(x0, y0) * (1.0f - fx) + sample(x1, y0) * fx;
                    const float bottom = sample(x0, y1) * (1.0f - fx) + sample(x1, y1) * fx;
                    faces.back()[(static_cast<std::size_t>(y) * faceSize + x) * channels + channel] =
                        static_cast<unsigned char>(std::lround(top * (1.0f - fy) + bottom * fy));
                }
            }
        }
        stbi_image_free(data);
    }

    unsigned int textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_CUBE_MAP, textureID);
    for (std::size_t i = 0; i < faceCount; ++i)
    {
        glTexImage2D(
            GL_TEXTURE_CUBE_MAP_POSITIVE_X + static_cast<GLenum>(i),
            0, GL_RGB, faceSize, faceSize, 0, GL_RGB, GL_UNSIGNED_BYTE, faces[i].data()
        );
    }

    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    
    return textureID;
}

void drawSkyBox(const Shader& shader,unsigned int VAO, unsigned int textureID, const glm::mat4& view, const glm::mat4 projection)
{
    glDepthFunc(GL_LEQUAL);  
    shader.use();
    shader.setMat4("view", glm::mat4(glm::mat3(view)));
    shader.setMat4("projection", projection);
    glBindVertexArray(VAO);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, textureID);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    glBindVertexArray(0);
    glDepthFunc(GL_LESS);

}