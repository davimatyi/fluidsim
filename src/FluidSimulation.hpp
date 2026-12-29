#pragma once

#include <glm/glm.hpp>
#include <vector>
#include <cstddef>

struct Particle
{
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    glm::vec3 force{0.0f};
    float density = 0.0f;
    float pressure = 0.0f;
};

class FluidSimulation
{
public:
    FluidSimulation(const glm::vec3& minBounds, const glm::vec3& maxBounds);

    void reset();
    void step(float dt);

    const std::vector<Particle>& getParticles() const { return particles_; }
    float getParticleRadius() const { return particleRadius_; }

    void setGravity(const glm::vec3& g) { gravity_ = g; }

private:
    glm::vec3 minBounds_;
    glm::vec3 maxBounds_;
    glm::vec3 gravity_{0.0f, -9.81f, 0.0f};
    glm::ivec3 gridDims_{1, 1, 1};

    std::vector<Particle> particles_;
    std::vector<int> cellCounts_;
    std::vector<int> cellStarts_;
    std::vector<int> cellOffsets_;
    std::vector<std::size_t> sortedIndices_;
    std::vector<int> particleCell_;

    float particleRadius_ = 0.028f;
    float minSep = 2.0f * particleRadius_;
    float maxSpeed = 12.0f;
    float wallRestitution_ = 0.10f;

    float smoothingRadius_ = 0.126f;
    float restDensity_ = 1000.0f;
    float particleMass_ = 0.216f;
    float stiffness_ = 55.0f;
    float viscosity_ = 2.0f;

    float poly6Coeff_ = 0.0f;
    float spikyGradCoeff_ = 0.0f;
    float viscLapCoeff_ = 0.0f;

    void initKernelCoefficients();
    void computeDensitiesAndPressures();
    void computeForces();

    void spawnDamBreak();
    void integrateAndCollide(float dt);
    void rebuildSpatialGrid();

    glm::ivec3 positionToCell(const glm::vec3& pos) const;
    int cellCoordToIndex(int cx, int cy, int cz) const;
};