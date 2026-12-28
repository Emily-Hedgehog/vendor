#include<engine.h>
#include<playercamera.h>
class Ghost
{
    public:
    Ghost(const char* path = "0e05987ebce463de2f3c61e43041e59d.png"):
    vertices{
    -0.4f,  2.1f,  0.0f,               0.0f, 1.0f,  
    -0.4f, 0.0f,  0.0f,               0.0f, 0.0f,  
     0.4f, 0.0f,  0.0f,               1.0f, 0.0f,  
     0.4f,  2.1f,  0.0f,               1.0f, 1.0f  },
    indices{
    0, 1, 2,
    0, 2, 3 }
    {
        glGenVertexArrays(1,&VAO);
        glGenBuffers(1,&VBO);
        glGenBuffers(1,&EBO);

        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER,VBO);
        glBufferData(GL_ARRAY_BUFFER,sizeof(vertices),(void*)vertices,GL_STATIC_DRAW);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,5 * sizeof(float),(void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,5 * sizeof(float),(void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,sizeof(indices),(void*)indices,GL_STATIC_DRAW);
        
        glBindVertexArray(0);

        //load texture
        glGenTextures(1,&textureID);
        glBindTexture(GL_TEXTURE_2D, textureID);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);   
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        int width, height, nrChannels;
        stbi_set_flip_vertically_on_load(true);
        unsigned char *data = stbi_load(path, &width, &height, &nrChannels, 0);
        int format;

        if (nrChannels == 4)
            format = GL_RGBA;
        else
        {
            std::cerr << "Unsupported image format for ghost! Only RGBA!" << std::endl;
            stbi_image_free(data);
            return;
        }

        if (data)
            glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        else std::cout<<"Path: "<<path<<" load texture failed,check"<<std::endl;

        glGenerateMipmap(GL_TEXTURE_2D);
        stbi_image_free(data);

    }

    glm::vec3 updatePos(const playerCamera& playcam,float distance)
    {
        glm::vec3 horizontalFront = glm::vec3(playcam.Front.x,0.0f,playcam.Front.z);
        if (glm::length(horizontalFront) > 1e-6f)
            horizontalFront = glm::normalize(horizontalFront);
        else
            horizontalFront = glm::vec3(0.0f,0.0f,-1.0f);

        ghostPos = playcam.Position + horizontalFront * distance;

        ghostPos.y = -2.25f;

        glm::vec3 toCamera = playcam.Position - ghostPos;
        if (glm::length(toCamera) <= 1e-6f)
            ghostNormal = -horizontalFront;
        else
            ghostNormal = glm::normalize(toCamera);
        ghostRight = glm::normalize(glm::cross(glm::vec3(0.0f,1.0f,0.0f),ghostNormal));
        ghostUp = glm::vec3(0.0f,1.0f,0.0f);
        return ghostPos;
    }
    void draw(Shader& shader)
    {
        glm::mat4 modelMatrix = glm::mat4 
        {
            ghostRight.x, ghostRight.y, ghostRight.z, 0.0f,
            ghostUp.x, ghostUp.y, ghostUp.z, 0.0f,
            ghostNormal.x, ghostNormal.y, ghostNormal.z, 0.0f,
            ghostPos.x, ghostPos.y, ghostPos.z, 1.0f
        };
        shader.use();
        shader.setMat4("model", modelMatrix);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D,textureID);
        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    }

    glm::vec3 getPos()const 
    {
        return ghostPos;
    }

    float ghostspeed = 0.07f;
    
    private:
    float vertices[20];
    unsigned int indices[6];
    unsigned VBO,VAO,EBO;
    unsigned textureID;

    glm::vec3 ghostPos;
    glm::vec3 ghostRight{1.0f,0.0f,0.0f};
    glm::vec3 ghostUp{0.0f,1.0f,0.0f};
    glm::vec3 ghostNormal{0.0f,0.0f,1.0f};
};