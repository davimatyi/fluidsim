#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>

class Shader;

class BoxRenderer
{
public:
    explicit BoxRenderer(const glm::vec3& halfExtents = glm::vec3(1.0f, 1.0f, 1.0f));
    ~BoxRenderer();

    BoxRenderer(const BoxRenderer&) = delete;
    BoxRenderer& operator=(const BoxRenderer&) = delete;

    void init();
    void render(const Shader& shader, const glm::mat4& view, const glm::mat4& projection) const;

    glm::vec3 getMinBounds() const { return -halfExtents_; }
    glm::vec3 getMaxBounds() const { return halfExtents_; }
    const glm::vec3& getHalfExtents() const { return halfExtents_; }

private:
    glm::vec3 halfExtents_;

    GLuint boxVao_ = 0;
    GLuint boxVbo_ = 0;
    GLuint boxEbo_ = 0;

    GLuint gridVao_ = 0;
    GLuint gridVbo_ = 0;
    GLsizei gridVertexCount_ = 0;

    void setupBoxMesh();
    void setupFloorGrid();
};
