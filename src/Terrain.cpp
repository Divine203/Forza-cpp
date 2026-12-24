#include "Terrain.h"

#include <GL/glew.h>
#include <glm/glm.hpp>

#include <cstddef>
#include <vector>

Terrain::Terrain(unsigned int seed)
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

    createMesh();
}

Terrain::~Terrain()
{
    glDeleteVertexArrays(1, &vertexArray);
    glDeleteBuffers(1, &vertexBuffer);
    glDeleteBuffers(1, &indexBuffer);
    glDeleteVertexArrays(1, &flatGridVertexArray);
    glDeleteBuffers(1, &flatGridVertexBuffer);
    glDeleteVertexArrays(1, &projectionVertexArray);
    glDeleteBuffers(1, &projectionVertexBuffer);
}

float Terrain::heightAt(float x, float z) const
{
    const float hills = hillNoise.GetNoise(x, z) * 9.0f;
    const float mountainValue = mountainNoise.GetNoise(x, z) * 0.5f + 0.5f;
    const float mountainMask = glm::smoothstep(0.42f, 0.82f, mountainValue);
    const float mountains = mountainMask * 52.0f;

    return hills + mountains;
}

void Terrain::setDisplayMode(DisplayMode mode)
{
    displayMode = mode;
}

Terrain::DisplayMode Terrain::getDisplayMode() const
{
    return displayMode;
}

void Terrain::draw() const
{
    switch (displayMode)
    {
    case DisplayMode::FlatGrid:
        glBindVertexArray(flatGridVertexArray);
        glDrawArrays(GL_LINES, 0, flatGridVertexCount);
        break;
    case DisplayMode::HeightProjection:
        glBindVertexArray(flatGridVertexArray);
        glDrawArrays(GL_LINES, 0, flatGridVertexCount);
        glBindVertexArray(projectionVertexArray);
        glDrawArrays(GL_LINES, 0, projectionVertexCount);
        break;
    case DisplayMode::TriangleConnections:
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        glBindVertexArray(vertexArray);
        glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        break;
    case DisplayMode::Colors:
        glBindVertexArray(vertexArray);
        glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
        break;
    }
    glBindVertexArray(0);
}

void Terrain::createMesh()
{
    struct Vertex
    {
        glm::vec3 position;
        glm::vec3 normal;
    };

    constexpr int verticesPerRow = segmentCount + 1;
    constexpr float cellSize = worldSize / segmentCount;
    constexpr float halfSize = worldSize * 0.5f;

    std::vector<Vertex> vertices;
    vertices.reserve(verticesPerRow * verticesPerRow);

    for (int row = 0; row < verticesPerRow; ++row)
    {
        for (int column = 0; column < verticesPerRow; ++column)
        {
            const float x = -halfSize + column * cellSize;
            const float z = -halfSize + row * cellSize;
            const float y = heightAt(x, z);

            const float leftHeight = heightAt(x - cellSize, z);
            const float rightHeight = heightAt(x + cellSize, z);
            const float lowerHeight = heightAt(x, z - cellSize);
            const float higherHeight = heightAt(x, z + cellSize);
            const glm::vec3 normal = glm::normalize(glm::vec3(
                leftHeight - rightHeight,
                2.0f * cellSize,
                lowerHeight - higherHeight));

            vertices.push_back({glm::vec3(x, y, z), normal});
        }
    }

    std::vector<unsigned int> indices;
    indices.reserve(segmentCount * segmentCount * 6);

    for (int row = 0; row < segmentCount; ++row)
    {
        for (int column = 0; column < segmentCount; ++column)
        {
            const unsigned int topLeft = row * verticesPerRow + column;
            const unsigned int bottomLeft = topLeft + verticesPerRow;

            indices.insert(indices.end(), {
                topLeft, bottomLeft, topLeft + 1,
                topLeft + 1, bottomLeft, bottomLeft + 1
            });
        }
    }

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

    glBindVertexArray(0);

    std::vector<glm::vec3> flatGridVertices;
    flatGridVertices.reserve((segmentCount + 1) * 4);
    std::vector<glm::vec3> projectionVertices;
    projectionVertices.reserve(verticesPerRow * verticesPerRow * 2);

    for (int row = 0; row < verticesPerRow; ++row)
    {
        const float z = -halfSize + row * cellSize;
        flatGridVertices.emplace_back(-halfSize, 0.0f, z);
        flatGridVertices.emplace_back(halfSize, 0.0f, z);

        for (int column = 0; column < verticesPerRow; ++column)
        {
            const float x = -halfSize + column * cellSize;
            const float vertexZ = -halfSize + row * cellSize;
            projectionVertices.emplace_back(x, 0.0f, vertexZ);
            projectionVertices.emplace_back(x, heightAt(x, vertexZ), vertexZ);
        }
    }

    for (int column = 0; column < verticesPerRow; ++column)
    {
        const float x = -halfSize + column * cellSize;
        flatGridVertices.emplace_back(x, 0.0f, -halfSize);
        flatGridVertices.emplace_back(x, 0.0f, halfSize);
    }

    flatGridVertexCount = static_cast<int>(flatGridVertices.size());
    glGenVertexArrays(1, &flatGridVertexArray);
    glGenBuffers(1, &flatGridVertexBuffer);
    glBindVertexArray(flatGridVertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, flatGridVertexBuffer);
    glBufferData(
        GL_ARRAY_BUFFER,
        flatGridVertices.size() * sizeof(glm::vec3),
        flatGridVertices.data(),
        GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);
    glEnableVertexAttribArray(0);

    projectionVertexCount = static_cast<int>(projectionVertices.size());
    glGenVertexArrays(1, &projectionVertexArray);
    glGenBuffers(1, &projectionVertexBuffer);
    glBindVertexArray(projectionVertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, projectionVertexBuffer);
    glBufferData(
        GL_ARRAY_BUFFER,
        projectionVertices.size() * sizeof(glm::vec3),
        projectionVertices.data(),
        GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);
    glEnableVertexAttribArray(0);

    glBindVertexArray(0);
}
