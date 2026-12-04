#include "Terrain.h"

#include <GL/glew.h>
#include <glm/glm.hpp>

#include <cstddef>
#include <vector>

Terrain::Terrain()
{
    createMesh();
}

Terrain::~Terrain()
{
    glDeleteVertexArrays(1, &vertexArray);
    glDeleteBuffers(1, &vertexBuffer);
    glDeleteBuffers(1, &indexBuffer);
}

void Terrain::draw() const
{
    glBindVertexArray(vertexArray);
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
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
            const glm::vec3 position(x, 0.0f, z);
            const glm::vec3 normal(0.0f, 1.0f, 0.0f);

            vertices.push_back({position, normal});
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
}
