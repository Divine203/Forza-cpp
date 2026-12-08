#pragma once

#include <FastNoiseLite.h>

class TerrainGenerator
{
public:
    explicit TerrainGenerator(unsigned int seed = 1337);

    float heightAt(float x, float z) const;
    float collisionHeightAt(float x, float z) const;

private:
    float naturalHeightAt(float x, float z) const;
    float roadHeightAt(float z) const;

    FastNoiseLite hillNoise;
    FastNoiseLite mountainNoise;
};
