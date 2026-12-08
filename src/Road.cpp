#include "Road.h"

#include "RoadPath.h"
#include "TerrainChunk.h"
#include "TerrainGenerator.h"

#include <GL/glew.h>
#include <glm/glm.hpp>

#include <cmath>
#include <cstddef>
#include <vector>

namespace
{
float heightFromTerrainMesh(const TerrainGenerator& generator, float x, float z)
{
    constexpr float cellSize = RoadPath::segmentLength;
    const float gridX = std::floor(x / cellSize);
    const float gridZ = std::floor(z / cellSize);
    const float x0 = gridX * cellSize;
    const float z0 = gridZ * cellSize;
    const float x1 = x0 + cellSize;
    const float z1 = z0 + cellSize;

    const float topLeft = generator.heightAt(x0, z0);
    const float bottomLeft = generator.heightAt(x0, z1);
    const float topRight = generator.heightAt(x1, z0);
    const float bottomRight = generator.heightAt(x1, z1);

    const float u = (x - x0) / cellSize;
    const float v = (z - z0) / cellSize;

    if (u + v <= 1.0f)
        return topLeft * (1.0f - u - v) + topRight * u + bottomLeft * v;

    return bottomRight * (u + v - 1.0f) + topRight * (1.0f - v) + bottomLeft * (1.0f - u);
}
}

Road::Road(int chunkX, int chunkZ, const TerrainGenerator& generator)
{
    createMesh(chunkX, chunkZ, generator);
}

Road::~Road()
{
    glDeleteVertexArrays(1, &vertexArray);
    glDeleteBuffers(1, &vertexBuffer);
    glDeleteBuffers(1, &indexBuffer);
}

void Road::draw() const
{
    if (indexCount == 0)
        return;

    glBindVertexArray(vertexArray);
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

void Road::createMesh(int chunkX, int chunkZ, const TerrainGenerator& generator)
{
    struct Vertex
    {
        glm::vec3 position;
        glm::vec3 normal;
        glm::vec2 roadCoords;
    };

    constexpr int segmentsPerChunk = static_cast<int>(TerrainChunk::size / RoadPath::segmentLength);
    constexpr int lateralSegments = 48;
    constexpr int verticesPerRow = lateralSegments + 1;
    const float chunkHighZ = (chunkZ + 1) * TerrainChunk::size;
    const float halfWidth = RoadPath::width * 0.5f;
    const glm::vec3 up(0.0f, 1.0f, 0.0f);

    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    vertices.reserve(segmentsPerChunk * verticesPerRow * 2);
    indices.reserve(segmentsPerChunk * lateralSegments * 6);

    const auto appendVertexRow = [&](float z) {
        const float x = RoadPath::centerX(z);
        const float previousZ = z + 0.5f;
        const float nextZ = z - 0.5f;
        const glm::vec3 direction(
            RoadPath::centerX(nextZ) - RoadPath::centerX(previousZ),
            0.0f,
            nextZ - previousZ);
        const glm::vec3 right = glm::normalize(glm::cross(direction, up));
        const glm::vec3 leftEdge = glm::vec3(x, 0.0f, z) - right * halfWidth;
        const glm::vec3 rightEdge = glm::vec3(x, 0.0f, z) + right * halfWidth;

        const float sampleDistance = 1.0f;
        const float leftHeight = generator.heightAt(x - sampleDistance, z);
        const float rightHeight = generator.heightAt(x + sampleDistance, z);
        const float lowerHeight = generator.heightAt(x, z - sampleDistance);
        const float higherHeight = generator.heightAt(x, z + sampleDistance);
        const glm::vec3 normal = glm::normalize(glm::vec3(
            leftHeight - rightHeight,
            2.0f * sampleDistance,
            lowerHeight - higherHeight));

        for (int lateral = 0; lateral < verticesPerRow; ++lateral)
        {
            const float across = static_cast<float>(lateral) / lateralSegments;
            glm::vec3 position = glm::mix(leftEdge, rightEdge, across);
            position.y = heightFromTerrainMesh(generator, position.x, position.z) + heightOffset;
            vertices.push_back({position, normal, glm::vec2(across, z)});
        }
    };

    for (int segment = 0; segment < segmentsPerChunk; ++segment)
    {
        const float highZ = chunkHighZ - segment * RoadPath::segmentLength;
        const float lowZ = highZ - RoadPath::segmentLength;
        const float middleZ = (highZ + lowZ) * 0.5f;
        const int roadChunkX = static_cast<int>(std::floor(RoadPath::centerX(middleZ) / TerrainChunk::size));

        if (roadChunkX != chunkX)
            continue;

        const unsigned int highRow = static_cast<unsigned int>(vertices.size());
        appendVertexRow(highZ);
        const unsigned int lowRow = static_cast<unsigned int>(vertices.size());
        appendVertexRow(lowZ);

        for (int lateral = 0; lateral < lateralSegments; ++lateral)
        {
            const unsigned int highLeft = highRow + lateral;
            const unsigned int lowLeft = lowRow + lateral;

            indices.insert(indices.end(), {
                highLeft, highLeft + 1, lowLeft,
                highLeft + 1, lowLeft + 1, lowLeft
            });
        }
    }

    if (indices.empty())
        return;

    indexCount = static_cast<int>(indices.size());

    glGenVertexArrays(1, &vertexArray);
    glGenBuffers(1, &vertexBuffer);
    glGenBuffers(1, &indexBuffer);

    glBindVertexArray(vertexArray);

    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, position)));
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, normal)));
    glEnableVertexAttribArray(1);

    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, roadCoords)));
    glEnableVertexAttribArray(2);

    glBindVertexArray(0);
}
