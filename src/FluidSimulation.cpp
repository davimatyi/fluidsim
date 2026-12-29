#include "FluidSimulation.hpp"

#include <algorithm>
#include <random>
#include <cmath>

FluidSimulation::FluidSimulation(const glm::vec3& minBounds, const glm::vec3& maxBounds)
    : minBounds_(minBounds)
    , maxBounds_(maxBounds)
{
    initKernelCoefficients();
    const glm::vec3 boxSize = maxBounds_ - minBounds_;
    gridDims_ = glm::max(glm::ivec3(glm::ceil(boxSize / smoothingRadius_)), glm::ivec3(1));
    const std::size_t totalCells = static_cast<std::size_t>(gridDims_.x * gridDims_.y * gridDims_.z);
    cellCounts_.assign(totalCells, 0);
    cellStarts_.assign(totalCells, 0);
    cellOffsets_.assign(totalCells, 0);
    reset();
}

void FluidSimulation::reset()
{
    particles_.clear();
    spawnDamBreak();
}

void FluidSimulation::spawnDamBreak()
{
    const int countX = 14;
    const int countY = 24;
    const int countZ = 16;
    const float spacing = 0.06f;

    particles_.reserve(static_cast<size_t>(countX * countY * countZ));

    std::mt19937 rng(42);
    std::uniform_real_distribution<float> jitter(-0.003f, 0.003f);

    const glm::vec3 start = minBounds_ + glm::vec3(0.10f);

    for (int x = 0; x < countX; ++x)
    {
        for (int y = 0; y < countY; ++y)
        {
            for (int z = 0; z < countZ; ++z)
            {
                Particle p;
                p.position = start + glm::vec3(
                    x * spacing + jitter(rng),
                    y * spacing + jitter(rng),
                    z * spacing + jitter(rng)
                );
                particles_.push_back(p);
            }
        }
    }
}

void FluidSimulation::step(float dt)
{
    rebuildSpatialGrid();
    computeDensitiesAndPressures();
    computeForces();
    integrateAndCollide(dt);
}

void FluidSimulation::integrateAndCollide(float dt)
{
    for (Particle& p: particles_)
    {
        const glm::vec3 accel = (p.force / p.density) + gravity_;

        p.velocity += accel * dt;
        p.velocity *= 0.998f;
        p.position += p.velocity * dt;

        for (int axis = 0; axis < 3; ++axis)
        {
            const float lo = minBounds_[axis] + particleRadius_;
            const float hi = maxBounds_[axis] - particleRadius_;

            if (p.position[axis] < lo)
            {
                p.position[axis] = lo;
                if (p.velocity[axis] < 0.0f)
                {
                    p.velocity[axis] *= -wallRestitution_;
                }
            }
            else if (p.position[axis] > hi)
            {
                p.position[axis] = hi;
                if (p.velocity[axis] > 0.0f)
                {
                    p.velocity[axis] *= -wallRestitution_;
                }
            }
        }
        float speed = glm::length (p.velocity);
        if (speed > maxSpeed)
        {
            p.velocity = (p.velocity / speed) * maxSpeed;
        }
    }
}

void FluidSimulation::initKernelCoefficients()
{
    constexpr float pi = 3.14159265358979323846f;
    const float h = smoothingRadius_;

    poly6Coeff_     = 315.0f / (64.0f * pi * std::pow(h, 9));
    spikyGradCoeff_ = -45.0f / (pi * std::pow(h, 6));
    viscLapCoeff_   =  45.0f / (pi * std::pow(h, 6));
}

void FluidSimulation::computeDensitiesAndPressures()
{
    const float h2 = smoothingRadius_ * smoothingRadius_;
    const int n = static_cast<int>(particles_.size());

    #pragma omp parallel for schedule(dynamic, 64)
    for (int i = 0; i < n; ++i)
    {
        float rho = 0.0f;
        const glm::vec3& posI = particles_[i].position;
        const glm::ivec3 center = positionToCell(posI);

        for (int dz = -1; dz <= 1; ++dz)
        {
            const int nz = center.z + dz;
            if (nz < 0 || nz >= gridDims_.z) continue;

            for (int dy = -1; dy <= 1; ++dy)
            {
                const int ny = center.y + dy;
                if (ny < 0 || ny >= gridDims_.y) continue;

                for (int dx = -1; dx <= 1; ++dx)
                {
                    const int nx = center.x + dx;
                    if (nx < 0 || nx >= gridDims_.x) continue;

                    const int cellIdx = cellCoordToIndex(nx, ny, nz);
                    const int begin = cellStarts_[cellIdx];
                    const int end = begin + cellCounts_[cellIdx];

                    for (int k = begin; k < end; ++k)
                    {
                        const std::size_t j = sortedIndices_[k];

                        const glm::vec3 diff = posI - particles_[j].position;
                        const float r2 = glm::dot(diff, diff);
                        if (r2 < h2)
                        {
                            const float term = h2 - r2;
                            rho += particleMass_ * poly6Coeff_ * term * term * term;
                        }
                    }
                }

            }
        }

        particles_[i].density = std::max(rho, restDensity_ * 0.01f);

        particles_[i].pressure = std::max(0.0f, stiffness_ * (particles_[i].density - restDensity_));
    }
}

void FluidSimulation::computeForces()
{
    const float h = smoothingRadius_;
    const float h2 = h * h;
    const int n = static_cast<int>(particles_.size());

    #pragma omp parallel for schedule(dynamic, 64)
    for (int i = 0; i < n; ++i)
    {
        glm::vec3 fPressure(0.0f);
        glm::vec3 fViscosity(0.0f);

        const Particle& pi = particles_[i];

        const glm::ivec3 center = positionToCell(particles_[i].position);

        for (int dz = -1; dz <= 1; ++dz)
        {
            const int nz = center.z + dz;
            if (nz < 0 || nz >= gridDims_.z) continue;

            for (int dy = -1; dy <= 1; ++dy)
            {
                const int ny = center.y + dy;
                if (ny < 0 || ny >= gridDims_.y) continue;

                for (int dx = -1; dx <= 1; ++dx)
                {
                    const int nx = center.x + dx;
                    if (nx < 0 || nx >= gridDims_.x) continue;

                    const int cellIdx = cellCoordToIndex(nx, ny, nz);
                    const int begin = cellStarts_[cellIdx];
                    const int end = begin + cellCounts_[cellIdx];

                    for (int k = begin; k < end; ++k)
                    {
                        const std::size_t j = sortedIndices_[k];
                        
                        if (i == static_cast<int>(j)) continue;

                        const Particle& pj = particles_[j];
                        const glm::vec3 rVec = pi.position - pj.position;
                        const float r2 = glm::dot(rVec, rVec);
                        if (r2 >= h2 || r2 <= 1e-12f) continue;
                        const float r = std::sqrt(r2);

                        
                        if (r >= h || r < 1e-6f) continue;
                        
                        const glm::vec3 dir = rVec / r;
                        const float hr = h - r;
                        
                        if (r < minSep)
                        {
                            // Prevent particles in low-density wall/edge regions from collapsing into eachother
                            const float overlap = (minSep - r) / minSep;
                            fPressure += (restDensity_ * 250.0f * overlap) * dir;
                        }

                        // Symmetric pressure force density (N / m^3) using Spiky gradient
                        const float pressureTerm = -particleMass_ * (pi.pressure + pj.pressure) / (2.0f * pj.density);
                        fPressure += pressureTerm * spikyGradCoeff_ * (hr * hr) * dir;

                        // Viscosity force density (N / m^3) using Viscosity Laplacian
                        const glm::vec3 velDiff = pj.velocity - pi.velocity;
                        fViscosity += viscosity_ * particleMass_ * (velDiff / pj.density) * (viscLapCoeff_ * hr);
                    }
                }
            }
        }

        particles_[i].force = fPressure + fViscosity;
    }
}

glm::ivec3 FluidSimulation::positionToCell(const glm::vec3 &pos) const
{
    const glm::ivec3 cell = glm::ivec3(glm::floor((pos - minBounds_) / smoothingRadius_));
    return glm::clamp(cell, glm::ivec3(0), gridDims_ - glm::ivec3(1));
}

int FluidSimulation::cellCoordToIndex(int cx, int cy, int cz) const
{
    return cx + gridDims_.x * (cy + gridDims_.y * cz);
}

void FluidSimulation::rebuildSpatialGrid()
{
    const std::size_t n = particles_.size();
    sortedIndices_.resize(n);
    particleCell_.resize(n);

    std::fill(cellCounts_.begin(), cellCounts_.end(), 0);

    for(std::size_t i = 0; i < n; ++i)
    {
        const glm::ivec3 c = positionToCell(particles_[i].position);
        const int idx = cellCoordToIndex(c.x, c.y, c.z);
        particleCell_[i] = idx;
        cellCounts_[idx]++;
    }

    int runningSum = 0;
    for (std::size_t c = 0; c < cellCounts_.size(); ++c)
    {
        cellStarts_[c] = runningSum;
        cellOffsets_[c] = runningSum;
        runningSum += cellCounts_[c];
    }

    for (std::size_t i = 0; i < n; ++i)
    {
        const int cell = particleCell_[i];
        const int dst = cellOffsets_[cell]++;
        sortedIndices_[dst] = i;
    }
}