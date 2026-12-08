#version 330 core

in vec2 vTexCoord;

uniform sampler2D uHdrBuffer;
uniform sampler2D uBloomBuffer;
uniform float uExposure;
uniform float uBloomStrength;

out vec4 fragmentColor;

vec3 acesFilm(vec3 x)
{
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main()
{
    vec3 hdrColor = texture(uHdrBuffer, vTexCoord).rgb;
    vec3 bloomColor = texture(uBloomBuffer, vTexCoord).rgb;

    vec3 combined = hdrColor + bloomColor * uBloomStrength;
    vec3 exposed = combined * uExposure;
    vec3 toneMapped = acesFilm(exposed);
    vec3 srgb = pow(toneMapped, vec3(1.0 / 2.2));

    fragmentColor = vec4(srgb, 1.0);
}
