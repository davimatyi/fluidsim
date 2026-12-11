#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>

class Shader;

class Skybox
{
public:
    Skybox() = default;
    ~Skybox();

    Skybox(const Skybox&) = delete;
    Skybox& operator=(const Skybox&) = delete;

    bool load(const std::string& assetsDir);
    void init();
    void render(const Shader& shader, const glm::mat4& view, const glm::mat4& projection) const;

    GLuint getCubemapTexture() const { return cubemapTex_; }

private:
    GLuint cubemapTex_ = 0;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;

    void setupMesh();
};