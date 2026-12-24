#pragma once

#include <FastNoiseLite.h>

class Terrain
{
public:
    enum class DisplayMode
    {
        FlatGrid = 1,
        HeightProjection = 2,
        TriangleConnections = 3,
        Colors = 4
    };

    explicit Terrain(unsigned int seed = 1337);
    ~Terrain();

    Terrain(const Terrain&) = delete;
    Terrain& operator=(const Terrain&) = delete;

    float heightAt(float x, float z) const;
    void setDisplayMode(DisplayMode mode);
    DisplayMode getDisplayMode() const;
    void draw() const;

private:
    void createMesh();

    FastNoiseLite hillNoise;
    FastNoiseLite mountainNoise;

    unsigned int vertexArray = 0;
    unsigned int vertexBuffer = 0;
    unsigned int indexBuffer = 0;
    int indexCount = 0;

    unsigned int flatGridVertexArray = 0;
    unsigned int flatGridVertexBuffer = 0;
    int flatGridVertexCount = 0;

    unsigned int projectionVertexArray = 0;
    unsigned int projectionVertexBuffer = 0;
    int projectionVertexCount = 0;

    DisplayMode displayMode = DisplayMode::Colors;

    static constexpr int segmentCount = 256;
    static constexpr float worldSize = 500.0f;
};
