#version 330 core

layout(location = 0) in vec3 aPosition;
layout(location = 2) in vec2 aTextureCoordinates;
layout(location = 4) in mat4 aInstanceModel;

uniform mat4 uLightSpaceMatrix;
uniform mat4 uModel;
uniform int uUseInstancing;

out vec2 vTextureCoordinates;

void main()
{
    mat4 modelMatrix = uUseInstancing != 0 ? aInstanceModel : uModel;
    vTextureCoordinates = aTextureCoordinates;
    gl_Position = uLightSpaceMatrix * modelMatrix * vec4(aPosition, 1.0);
}
