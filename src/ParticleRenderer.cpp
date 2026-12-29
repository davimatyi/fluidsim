#include "ParticleRenderer.hpp"
#include "FluidSimulation.hpp"
#include "Shader.hpp"
#include "glad/glad.h"

#include <algorithm>
#include <cstddef>

ParticleRenderer::~ParticleRenderer()
{
    if (vbo_ != 0) glDeleteBuffers(1, &vbo_);
    if (vao_ != 0) glDeleteVertexArrays(1, &vao_);
}

void ParticleRenderer::init(std::size_t maxParticles)
{
    maxParticles_ = maxParticles;
    stagingBuffer_.reserve(maxParticles_);

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);

    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(maxParticles_ * sizeof(ParticleVertex)),
        nullptr,
        GL_DYNAMIC_DRAW
    );

    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE,
        sizeof(ParticleVertex),
        reinterpret_cast<const void*>(offsetof(ParticleVertex, position))
    );
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(
        1, 1, GL_FLOAT, GL_FALSE,
        sizeof(ParticleVertex),
        reinterpret_cast<const void*>(offsetof(ParticleVertex, speed))
    );
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
}

void ParticleRenderer::render(
    const Shader& shader,
    const std::vector<Particle>& particles,
    float particleRadius,
    const glm::mat4& view,
    const glm::mat4& projection,
    int viewportHeight,
    GLuint skyboxTexture)
{
    if (particles.empty() || vao_ == 0) return;

    const std::size_t count = std::min(particles.size(), maxParticles_);
    stagingBuffer_.resize(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        stagingBuffer_[i].position = particles[i].position;
        stagingBuffer_[i].speed = glm::length(particles[i].velocity);
    }

    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferSubData(
        GL_ARRAY_BUFFER,
        0,
        static_cast<GLsizeiptr>(count * sizeof(ParticleVertex)),
        stagingBuffer_.data()
    );

    shader.use();
    shader.setMat4("uView", view);
    shader.setMat4("uProjection", projection);
    shader.setFloat("uParticleRadius", particleRadius);
    shader.setFloat("uViewportHeight", static_cast<float>(viewportHeight));
    shader.setInt("uSkybox", 1);
    shader.setMat4("uInvView", glm::inverse(view));

    glBindVertexArray(vao_);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_CUBE_MAP, skyboxTexture);
    glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(count));
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(0);
}