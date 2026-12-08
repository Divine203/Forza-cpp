#version 330 core

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aRoadCoords;

uniform mat4 uView;
uniform mat4 uProjection;

out vec3 vWorldPosition;
out vec3 vNormal;
out vec2 vRoadCoords;
out float vViewDepth;

void main()
{
    vec4 worldPosition = vec4(aPosition, 1.0);
    vec4 viewPosition = uView * worldPosition;
    vWorldPosition = aPosition;
    vNormal = aNormal;
    vRoadCoords = aRoadCoords;
    vViewDepth = -viewPosition.z;
    gl_Position = uProjection * viewPosition;
}
