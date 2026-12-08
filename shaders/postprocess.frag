#version 330 core

in vec2 vTexCoord;

uniform sampler2D uHdrBuffer;
uniform sampler2D uBloomBuffer;
uniform float uExposure;
uniform float uBloomStrength;
uniform float uSpeedFactor;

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
    vec2 fromCenter = vTexCoord - vec2(0.5);
    float radialDist = length(fromCenter);

    vec3 hdrColor;
    if (uSpeedFactor > 0.01)
    {
        float edgeMask = smoothstep(0.22, 0.72, radialDist);
        vec2 blurStep = fromCenter * (uSpeedFactor * edgeMask * 0.018);
        hdrColor = (
            texture(uHdrBuffer, vTexCoord).rgb +
            texture(uHdrBuffer, vTexCoord - blurStep * 0.5).rgb +
            texture(uHdrBuffer, vTexCoord - blurStep).rgb +
            texture(uHdrBuffer, vTexCoord - blurStep * 1.5).rgb +
            texture(uHdrBuffer, vTexCoord - blurStep * 2.0).rgb
        ) * 0.2;
    }
    else
    {
        hdrColor = texture(uHdrBuffer, vTexCoord).rgb;
    }

    vec3 bloomColor = texture(uBloomBuffer, vTexCoord).rgb;
    vec3 combined = hdrColor + bloomColor * uBloomStrength;

    float vignette = 1.0 - smoothstep(0.45, 0.95, radialDist) * uSpeedFactor * 0.14;
    vec3 exposed = combined * uExposure * vignette;
    vec3 toneMapped = acesFilm(exposed);
    vec3 srgb = pow(toneMapped, vec3(1.0 / 2.2));

    fragmentColor = vec4(srgb, 1.0);
}
