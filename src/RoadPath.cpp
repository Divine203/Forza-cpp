#include "RoadPath.h"

#include <cmath>

float RoadPath::centerX(float z)
{
    const float distance = 80.0f - z;
    const float broadTurn = 30.0f * std::sin(distance * 0.007f);
    const float alternatingTurn = 14.0f * std::sin(distance * 0.016f);
    const float longSweep = 18.0f * std::sin(distance * 0.0023f + 0.8f);

    return broadTurn + alternatingTurn + longSweep;
}
