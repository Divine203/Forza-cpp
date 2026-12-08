#pragma once

class TerrainGenerator;

class Road
{
public:
    Road(int chunkX, int chunkZ, const TerrainGenerator& generator);
    ~Road();

    Road(const Road&) = delete;
    Road& operator=(const Road&) = delete;

    void draw() const;

private:
    void createMesh(int chunkX, int chunkZ, const TerrainGenerator& generator);

    unsigned int vertexArray = 0;
    unsigned int vertexBuffer = 0;
    unsigned int indexBuffer = 0;
    int indexCount = 0;

    static constexpr float heightOffset = 0.12f;
};
