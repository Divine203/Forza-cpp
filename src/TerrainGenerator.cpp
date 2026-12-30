#include "TerrainGenerator.h"

#include "RoadPath.h"

#include <glm/glm.hpp>

#include <cmath>

TerrainGenerator::TerrainGenerator(unsigned int seed)
{
    hillNoise.SetSeed(static_cast<int>(seed));
    hillNoise.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
    hillNoise.SetFrequency(0.008f);
    hillNoise.SetFractalType(FastNoiseLite::FractalType_FBm);
    hillNoise.SetFractalOctaves(4);

    mountainNoise.SetSeed(static_cast<int>(seed + 1));
    mountainNoise.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
    mountainNoise.SetFrequency(0.0035f);
    mountainNoise.SetFractalType(FastNoiseLite::FractalType_FBm);
    mountainNoise.SetFractalOctaves(5);
}

float TerrainGenerator::heightAt(float x, float z) const
{
    const float distanceFromRoad = std::abs(x - RoadPath::centerX(z));
    if (distanceFromRoad <= RoadPath::width * 0.5f + 2.0f)
        return roadHeightAt(z);

    const float naturalHeight = naturalHeightAt(x, z);
    if (distanceFromRoad >= RoadPath::shoulderWidth)
        return naturalHeight;

    const float blend = 1.0f - glm::smoothstep(
        RoadPath::width * 0.5f + 2.0f,
        RoadPath::shoulderWidth,
        distanceFromRoad);

    return glm::mix(naturalHeight, roadHeightAt(z), blend);
}

float TerrainGenerator::collisionHeightAt(float x, float z) const
{
    const float distanceFromRoad = std::abs(x - RoadPath::centerX(z));
    const float roadHalfWidth = RoadPath::width * 0.5f;
    const float roadOffset = 0.12f * (1.0f - glm::smoothstep(roadHalfWidth, roadHalfWidth + 2.0f, distanceFromRoad));
    return heightAt(x, z) + roadOffset;
}

float TerrainGenerator::naturalHeightAt(float x, float z) const
{
    const float hills = hillNoise.GetNoise(x, z) * 9.0f;
    const float mountainValue = mountainNoise.GetNoise(x, z) * 0.5f + 0.5f;
    const float mountainMask = glm::smoothstep(0.42f, 0.82f, mountainValue);
    const float mountains = mountainMask * 52.0f;

    return hills + mountains;
}

float TerrainGenerator::roadHeightAt(float z) const
{
    const float longSlope = 3.0f * std::sin(z * 0.0012f + 0.4f);
    const float gentleHill = 1.5f * std::sin(z * 0.0027f);
    return 2.0f + longSlope + gentleHill;
}
