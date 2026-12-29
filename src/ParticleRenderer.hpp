#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <cstddef>
#include <vector>

class Shader;
struct Particle;

class ParticleRenderer
{
public:
    ParticleRenderer() = default;
    ~ParticleRenderer();

    ParticleRenderer(const ParticleRenderer&) = delete;
    ParticleRenderer& operator=(const ParticleRenderer&) = delete;

    void init(std::size_t maxParticles);
    void render(
        const Shader& shader,
        const std::vector<Particle>& particles,
        float particleRadius,
        const glm::mat4& view,
        const glm::mat4& projection,
        int viewportHeight,
        GLuint skyboxTexture = 0
    );

private:
    struct ParticleVertex
    {
        glm::vec3 position;
        float speed;
    };

    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    std::size_t maxParticles_ = 0;
    std::vector<ParticleVertex> stagingBuffer_;
};
