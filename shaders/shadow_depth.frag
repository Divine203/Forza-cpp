#version 330 core

in vec2 vTextureCoordinates;

uniform sampler2D uBaseColorTexture;
uniform int uAlphaCutout;

void main()
{
    if (uAlphaCutout != 0 && texture(uBaseColorTexture, vTextureCoordinates).a < 0.35)
        discard;
}
