#pragma once

class RoadPath
{
public:
    static float centerX(float z);

    static constexpr float spawnZ = 60.0f;
    static constexpr float width = 16.0f;
    static constexpr float segmentLength = 2.0f;
    static constexpr float shoulderWidth = 35.0f;
};
