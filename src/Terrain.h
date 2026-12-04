#pragma once

#include <FastNoiseLite.h>

class Terrain
{
public:
    explicit Terrain(unsigned int seed = 1337);
    ~Terrain();

    Terrain(const Terrain&) = delete;
    Terrain& operator=(const Terrain&) = delete;

    float heightAt(float x, float z) const;
    void draw() const;

private:
    void createMesh();

    FastNoiseLite hillNoise;
    FastNoiseLite mountainNoise;

    unsigned int vertexArray = 0;
    unsigned int vertexBuffer = 0;
    unsigned int indexBuffer = 0;
    int indexCount = 0;

    static constexpr int segmentCount = 256;
    static constexpr float worldSize = 500.0f;
};
