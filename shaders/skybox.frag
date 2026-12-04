#version 330 core

in vec3 vTextureDirection;

uniform samplerCube uSkybox;

out vec4 fragmentColor;

void main()
{
    fragmentColor = texture(uSkybox, vTextureDirection);
}
