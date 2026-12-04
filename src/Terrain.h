#pragma once

class Terrain
{
public:
    Terrain();
    ~Terrain();

    Terrain(const Terrain&) = delete;
    Terrain& operator=(const Terrain&) = delete;

    void draw() const;

private:
    void createMesh();

    unsigned int vertexArray = 0;
    unsigned int vertexBuffer = 0;
    unsigned int indexBuffer = 0;
    int indexCount = 0;

    static constexpr int segmentCount = 100;
    static constexpr float worldSize = 500.0f;
};
