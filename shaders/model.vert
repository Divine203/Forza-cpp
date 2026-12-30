#version 330 core

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTextureCoordinates;
layout(location = 3) in vec4 aTangent;
layout(location = 4) in mat4 aInstanceModel;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;
uniform int uUseInstancing;

out vec3 vWorldPosition;
out vec3 vNormal;
out vec2 vTextureCoordinates;
out vec4 vTangent;
out float vViewDepth;

void main()
{
    mat4 modelMatrix = uUseInstancing != 0 ? aInstanceModel : uModel;
    vec4 worldPosition = modelMatrix * vec4(aPosition, 1.0);
    vec4 viewPosition = uView * worldPosition;
    mat3 normalMatrix = mat3(modelMatrix);

    vWorldPosition = worldPosition.xyz;
    vNormal = normalize(normalMatrix * aNormal);
    vTextureCoordinates = aTextureCoordinates;
    vViewDepth = -viewPosition.z;

    if (abs(aTangent.w) > 0.5)
        vTangent = vec4(normalize(normalMatrix * aTangent.xyz), aTangent.w);
    else
        vTangent = vec4(0.0);

    gl_Position = uProjection * viewPosition;
}
