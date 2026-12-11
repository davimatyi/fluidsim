#include "Skybox.hpp"

#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

#include "Shader.hpp"
#include "glad/glad.h"
#include <array>
#include <filesystem>
#include <iostream>

bool Skybox::load(const std::string& assetsDir)
{
    const std::array<std::string, 6> faceFiles = {
        "px.png", // GL_TEXTURE_CUBE_MAP_POSITIVE_X (Right)
        "nx.png", // GL_TEXTURE_CUBE_MAP_NEGATIVE_X (Left)
        "py.png", // GL_TEXTURE_CUBE_MAP_POSITIVE_Y (Top)
        "ny.png", // GL_TEXTURE_CUBE_MAP_NEGATIVE_Y (Bottom)
        "pz.png", // GL_TEXTURE_CUBE_MAP_POSITIVE_Z (Front)
        "nz.png"  // GL_TEXTURE_CUBE_MAP_NEGATIVE_Z (Back)
    };

    glGenTextures(1, &cubemapTex_);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapTex_);

    // Cubemap faces use top-left origin in OpenGL; do NOT flip vertically
    stbi_set_flip_vertically_on_load(false);

    for (unsigned int i = 0; i < 6; ++i)
    {
        const std::string path = (std::filesystem::path(assetsDir) / faceFiles[i]).string();
        int width = 0, height = 0, channels = 0;
        // Request 4 channels (RGBA) so pixel rows are always 4-byte aligned
        unsigned char* data = stbi_load(path.c_str(), &width, &height, &channels, 4);
        if (!data)
        {
            std::cerr << "[Skybox] Failed to load cubemap face: " << path << '\n';
            glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
            return false;
        }

        glTexImage2D(
            GL_TEXTURE_CUBE_MAP_POSITIVE_X + i,
            0,
            GL_RGBA8,
            width,
            height,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            data
        );
        stbi_image_free(data);
    }

    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    return true;
}

Skybox::~Skybox()
{
    if (cubemapTex_ != 0) glDeleteTextures(1, &cubemapTex_);
    if (vbo_ != 0) glDeleteBuffers(1, &vbo_);
    if (vao_ != 0) glDeleteVertexArrays(1, &vao_);
}

void Skybox::init()
{
    setupMesh();
}

void Skybox::setupMesh()
{
    const float skyboxVertices[] = {
        -1.0f,  1.0f, -1.0f,  -1.0f, -1.0f, -1.0f,   1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,   1.0f,  1.0f, -1.0f,  -1.0f,  1.0f, -1.0f,

        -1.0f, -1.0f,  1.0f,  -1.0f, -1.0f, -1.0f,  -1.0f,  1.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,  -1.0f,  1.0f,  1.0f,  -1.0f, -1.0f,  1.0f,

         1.0f, -1.0f, -1.0f,   1.0f, -1.0f,  1.0f,   1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,   1.0f,  1.0f, -1.0f,   1.0f, -1.0f, -1.0f,

        -1.0f, -1.0f,  1.0f,  -1.0f,  1.0f,  1.0f,   1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,   1.0f, -1.0f,  1.0f,  -1.0f, -1.0f,  1.0f,

        -1.0f,  1.0f, -1.0f,   1.0f,  1.0f, -1.0f,   1.0f,  1.0f,  1.0f,
         1.0f,  1.0f,  1.0f,  -1.0f,  1.0f,  1.0f,  -1.0f,  1.0f, -1.0f,

        -1.0f, -1.0f, -1.0f,  -1.0f, -1.0f,  1.0f,   1.0f, -1.0f, -1.0f,
         1.0f, -1.0f, -1.0f,  -1.0f, -1.0f,  1.0f,   1.0f, -1.0f,  1.0f
    };

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(skyboxVertices), skyboxVertices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);

    glBindVertexArray(0);
}

void Skybox::render(const Shader &shader, const glm::mat4 &view, const glm::mat4 &projection) const
{
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);

    shader.use();
    shader.setMat4("uView", glm::mat4(glm::mat3(view)));
    shader.setMat4("uProjection", projection);
    shader.setInt("uSkybox", 0);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapTex_);

    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    glBindVertexArray(0);

    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
}