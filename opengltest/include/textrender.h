#pragma once
#include<engine.h>
#include<ft2build.h>
#include FT_FREETYPE_H  

class textRender 
{
    struct Character 
    {
        GLuint     TextureID;  // 字形纹理的ID
        glm::ivec2 Size;       // 字形大小
        glm::ivec2 Bearing;    // 从基准线到字形左部/顶部的偏移值
        long     Advance;    // 原点距下一个字形原点的距离
    };

    public :
    unsigned VAO,VBO;
    std::unique_ptr<FT_Face>face;
    std::unordered_map<char, Character>dictionary;
    textRender(textRender& ) = delete;
    ~textRender() = default;
    textRender(const std::string& path = "resources/fonts/Lato-Italic.ttf"):
    face(std::make_unique<FT_Face>())
    {
        //Freetype initialized
        FT_Library ft;
        if (FT_Init_FreeType(&ft))
            throw std::runtime_error("FreeType initialization failed");

        if (FT_New_Face(ft, path.c_str(), 0, face.get()))
            {
                FT_Done_FreeType(ft);
                throw std::runtime_error("Cannot load font: " + path);
            }
        
        FT_Set_Pixel_Sizes(*face, 0, 48);  
        
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        for (GLubyte c = 0; c < 128; c++)
        {
            if (FT_Load_Char(*face, c, FT_LOAD_RENDER))
            {
                std::cout << "ERROR::FREETYTPE: Failed to load Glyph:"<< c << std::endl;
            }
            GLuint id;
            glGenTextures(1,&id);
            glBindTexture(GL_TEXTURE_2D,id);
            glTexImage2D(
                GL_TEXTURE_2D,
                0,
                GL_RED,
                (*face)->glyph->bitmap.width,
                (*face)->glyph->bitmap.rows,
                0,
                GL_RED,
                GL_UNSIGNED_BYTE,
                (*face)->glyph->bitmap.buffer
            );
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            Character character{
                id, 
                glm::ivec2((*face)->glyph->bitmap.width, (*face)->glyph->bitmap.rows),
                glm::ivec2((*face)->glyph->bitmap_left, (*face)->glyph->bitmap_top),
                (*face)->glyph->advance.x
            };
            dictionary[c] = character;  
        }
        //Clearify resource of Freetype
        FT_Done_Face(*face);
        FT_Done_FreeType(ft);
        
        //VAO/VBO initialized
        glGenVertexArrays(1,&VAO);
        glBindVertexArray(VAO);
        glGenBuffers(1,&VBO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 4 * 6,nullptr,GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0,4,GL_FLOAT,GL_FALSE,sizeof(float) * 4,(void*)0);
        glEnableVertexAttribArray(0);
        glBindBuffer(GL_ARRAY_BUFFER,0);
        glBindVertexArray(0); 

    }

    void render(Shader& shader, const std::string& text, const glm::vec3& color,GLfloat x, GLfloat y, GLfloat scale)
    {
        if (text.empty())return;

        shader.use();
        glUniform3f(glGetUniformLocation(shader.ID, "textcolor"), color.x, color.y, color.z);

        //启动混合
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);  

        for (const char c : text)
        {
            if (dictionary.find(c) == dictionary.end())
            {
                std::cout<<"Not find character: "<<c<<std::endl;
                continue;
            }
            
            auto ch =dictionary[c];
            GLfloat xpos = x + ch.Bearing.x * scale;
            GLfloat ypos = y - (ch.Size.y - ch.Bearing.y) * scale;

            GLfloat w = ch.Size.x * scale;
            GLfloat h = ch.Size.y * scale;
            // 对每个字符更新VBO
            GLfloat vertices[6][4] = {
                { xpos,     ypos + h,   0.0, 0.0 },            
                { xpos,     ypos,       0.0, 1.0 },
                { xpos + w, ypos,       1.0, 1.0 },

                { xpos,     ypos + h,   0.0, 0.0 },
                { xpos + w, ypos,       1.0, 1.0 },
                { xpos + w, ypos + h,   1.0, 0.0 }           
            };

            glBindVertexArray(VAO);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D,ch.TextureID);
            glBindBuffer(GL_ARRAY_BUFFER,VBO);
            glBufferSubData(GL_ARRAY_BUFFER,0,sizeof(vertices),vertices);
            glBindBuffer(GL_ARRAY_BUFFER,0);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            x += (ch.Advance >> 6) * scale;
        }
        glBindVertexArray(0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D,0);
        glDisable(GL_BLEND);
    }
};

