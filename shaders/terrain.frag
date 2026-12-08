#version 330 core

in vec3 vWorldPosition;
in vec3 vNormal;
in float vViewDepth;

uniform vec3 uSunDirection;
uniform vec3 uCameraPosition;
uniform vec3 uFogColor;
uniform bool uUseSurfaceColor;
uniform vec3 uSurfaceColor;

uniform sampler2DArray uShadowMap;
uniform mat4 uLightSpaceMatrices[3];
uniform vec3 uCascadeSplits;
uniform vec3 uCascadeTexelSizes;
uniform vec3 uCarPosition;
uniform vec3 uCarForward;

out vec4 fragmentColor;

float sampleCascade(int cascade, vec3 worldPos, vec3 geomNormal, float NdotL)
{
    float normalBias = uCascadeTexelSizes[cascade] * (1.5 - 1.1 * NdotL);
    vec4 lightSpacePos = uLightSpaceMatrices[cascade] * vec4(worldPos + geomNormal * normalBias, 1.0);
    vec3 projCoords = lightSpacePos.xyz / lightSpacePos.w;
    projCoords = projCoords * 0.5 + 0.5;

    if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 || projCoords.y < 0.0 || projCoords.y > 1.0)
        return 0.0;

    float depthBias = max(0.0005 * (1.0 - NdotL), 0.00015);
    float currentDepth = projCoords.z - depthBias;

    vec2 texelSize = 1.0 / vec2(textureSize(uShadowMap, 0).xy);
    float shadow = 0.0;
    for (int x = -1; x <= 1; ++x)
    {
        for (int y = -1; y <= 1; ++y)
        {
            float pcfDepth = texture(uShadowMap, vec3(projCoords.xy + vec2(x, y) * texelSize, float(cascade))).r;
            shadow += currentDepth > pcfDepth ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

float computeShadow(vec3 worldPos, vec3 geomNormal, float NdotL)
{
    int cascade = 2;
    float splitEnd = uCascadeSplits.z;
    if (vViewDepth < uCascadeSplits.x)
    {
        cascade = 0;
        splitEnd = uCascadeSplits.x;
    }
    else if (vViewDepth < uCascadeSplits.y)
    {
        cascade = 1;
        splitEnd = uCascadeSplits.y;
    }

    float shadow = sampleCascade(cascade, worldPos, geomNormal, NdotL);
    if (cascade < 2)
    {
        float blendBand = splitEnd * 0.12;
        float blendFactor = smoothstep(splitEnd - blendBand, splitEnd, vViewDepth);
        if (blendFactor > 0.0)
        {
            float nextShadow = sampleCascade(cascade + 1, worldPos, geomNormal, NdotL);
            shadow = mix(shadow, nextShadow, blendFactor);
        }
    }
    return shadow;
}

void main()
{
    vec3 normal = normalize(vNormal);
    float height = vWorldPosition.y;
    float slope = 1.0 - clamp(normal.y, 0.0, 1.0);

    vec3 lowGrass = vec3(0.18, 0.34, 0.12);
    vec3 highGrass = vec3(0.34, 0.48, 0.20);
    vec3 grassColor = mix(lowGrass, highGrass, smoothstep(-10.0, 18.0, height));

    vec3 rockColor = mix(
        vec3(0.32, 0.30, 0.27),
        vec3(0.48, 0.47, 0.42),
        smoothstep(5.0, 45.0, height));

    vec3 groundColor = mix(grassColor, rockColor, smoothstep(0.16, 0.48, slope));
    float snowAmount = smoothstep(38.0, 58.0, height) * (1.0 - smoothstep(0.22, 0.55, slope));
    groundColor = mix(groundColor, vec3(0.78, 0.82, 0.80), snowAmount);

    if (uUseSurfaceColor)
        groundColor = uSurfaceColor;

    vec3 linearAlbedo = pow(max(groundColor, vec3(0.0)), vec3(2.2));
    vec3 linearFogColor = pow(max(uFogColor, vec3(0.0)), vec3(2.2));

    vec3 sunDirection = normalize(uSunDirection);
    float diffuse = max(dot(normal, sunDirection), 0.0);
    float shadow = computeShadow(vWorldPosition, normal, diffuse);

    vec3 carToFrag = vWorldPosition - uCarPosition;
    float carVertDist = abs(carToFrag.y);
    float contactAo = 1.0;
    if (carVertDist < 2.0)
    {
        vec3 fwd = normalize(vec3(uCarForward.x, 0.0, uCarForward.z));
        vec3 right = vec3(-fwd.z, 0.0, fwd.x);
        float localX = dot(carToFrag, right);
        float localZ = dot(carToFrag, fwd);
        float boxDist = length(vec2(max(abs(localX) - 0.85, 0.0), max(abs(localZ) - 2.05, 0.0)));
        float heightFade = 1.0 - smoothstep(0.6, 1.8, carVertDist);
        contactAo = mix(1.0, 0.35 + 0.65 * smoothstep(0.0, 0.75, boxDist), heightFade);
    }

    vec3 skyAmbient = pow(vec3(0.45, 0.65, 0.92), vec3(2.2)) * 0.85;
    vec3 groundAmbient = pow(vec3(0.28, 0.26, 0.22), vec3(2.2)) * 0.55;
    vec3 ambient = mix(groundAmbient, skyAmbient, normal.y * 0.5 + 0.5) * contactAo;
    vec3 sunLight = vec3(2.4, 2.3, 2.1) * diffuse * (1.0 - shadow);

    vec3 litColor = linearAlbedo * (ambient + sunLight);

    float cameraDistance = length(uCameraPosition - vWorldPosition);
    float fogAmount = 1.0 - exp(-pow(cameraDistance * 0.0025, 2.0));
    fogAmount = clamp(fogAmount, 0.0, 1.0);

    fragmentColor = vec4(mix(litColor, linearFogColor, fogAmount), 1.0);
}
