#version 330 core

in vec3 vTextureDirection;

uniform samplerCube uSkybox;
uniform vec3 uSunDirection;
uniform vec3 uSunRadiance;
uniform vec3 uZenithColor;
uniform vec3 uHorizonColor;
uniform vec3 uSunHazeColor;
uniform float uTime;

out vec4 fragmentColor;

const mat2 CLOUD_ROT = mat2(0.80, 0.60, -0.60, 0.80);

float hash21(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float noise2D(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);

    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));

    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

float cloudFbm(vec2 p)
{
    float value = 0.0;
    float amplitude = 0.5;
    for (int i = 0; i < 5; ++i)
    {
        value += amplitude * noise2D(p);
        p = CLOUD_ROT * p * 2.04 + vec2(13.7, 29.3);
        amplitude *= 0.5;
    }
    return value;
}

vec3 computeSkyColor(vec3 dir, vec3 sunDir)
{
    float elevation = clamp(dir.y, 0.0, 1.0);
    float sunAmount = max(dot(dir, sunDir), 0.0);

    vec3 sky = mix(uHorizonColor, uZenithColor, pow(elevation, 0.45));
    float horizonBand = 1.0 - smoothstep(0.0, 0.55, elevation);
    sky = mix(sky, uSunHazeColor, pow(sunAmount, 5.0) * horizonBand * 0.75);

    if (dir.y < 0.0)
    {
        vec3 lowerSky = pow(vec3(0.18, 0.20, 0.18), vec3(2.2));
        float lowerBlend = clamp(-dir.y * 4.0, 0.0, 1.0);
        vec3 horizonWithSun = mix(uHorizonColor, uSunHazeColor, pow(sunAmount, 5.0) * 0.75);
        sky = mix(horizonWithSun, lowerSky, pow(lowerBlend, 0.65));
    }

    float sunGlow = pow(sunAmount, 48.0) * 0.95;
    float sunCoreGlow = pow(sunAmount, 512.0) * 4.0;
    float sunDisc = smoothstep(0.99955, 0.99985, sunAmount) * 16.0;
    sky += uSunRadiance * (sunGlow * 0.45 + sunCoreGlow + sunDisc);

    return sky;
}

void main()
{
    vec3 dir = normalize(vTextureDirection);
    vec3 sunDir = normalize(uSunDirection);
    vec3 sky = computeSkyColor(dir, sunDir);

    // Procedural atmospheric cloud layer with self-shadowing & Mie silver lining
    if (dir.y > 0.015)
    {
        float curvature = max(dir.y, 0.015) + 0.04;
        vec2 cloudUV = (dir.xz / curvature) * 0.65 + vec2(uTime * 0.008, uTime * 0.004);

        float baseDensity = cloudFbm(cloudUV * 0.55);
        float detail = cloudFbm(cloudUV * 2.1 + vec2(4.2, 1.8));
        float density = smoothstep(0.47, 0.78, baseDensity * 0.80 + detail * 0.20);

        if (density > 0.001)
        {
            vec2 sunOffset = normalize(sunDir.xz + vec2(1e-4)) * 0.07;
            float shadowSample = cloudFbm((cloudUV + sunOffset) * 0.55);
            float lightTransmittance = 1.0 - smoothstep(0.45, 0.82, shadowSample);

            float sunCos = max(dot(dir, sunDir), 0.0);
            float silverLining = pow(sunCos, 10.0) * 1.45 + pow(sunCos, 2.0) * 0.25;

            vec3 cloudShadowColor = mix(uHorizonColor * 0.52, uZenithColor * 0.75, 0.35);
            vec3 cloudLitColor = uSunRadiance * 0.55 + uSunHazeColor * 0.40;
            vec3 cloudColor = mix(cloudShadowColor, cloudLitColor, clamp(lightTransmittance * 0.85 + 0.15, 0.0, 1.0));
            cloudColor += uSunRadiance * (silverLining * (1.0 - density * 0.55));

            float horizonFade = smoothstep(0.015, 0.18, dir.y);
            float cloudAlpha = density * horizonFade * 0.88;
            sky = mix(sky, cloudColor, cloudAlpha);
        }
    }

    fragmentColor = vec4(sky, 1.0);
}
