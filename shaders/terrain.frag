#version 330 core

in vec3 vWorldPosition;
in vec3 vNormal;
in vec2 vRoadCoords;
in float vViewDepth;

uniform vec3 uSunDirection;
uniform vec3 uSunRadiance;
uniform vec3 uCameraPosition;
uniform vec3 uHorizonColor;
uniform vec3 uSunHazeColor;
uniform bool uUseSurfaceColor;
uniform vec3 uSurfaceColor;

uniform samplerCube uIrradianceMap;
uniform samplerCube uPrefilterMap;
uniform sampler2D uBrdfLut;
uniform sampler2DArray uShadowMap;
uniform mat4 uLightSpaceMatrices[3];
uniform vec3 uCascadeSplits;
uniform vec3 uCascadeTexelSizes;
uniform vec3 uCarPosition;
uniform vec3 uCarForward;
uniform vec3 uHeadlightPositions[2];
uniform vec3 uHeadlightDirection;
uniform int uHeadlightsEnabled;

out vec4 fragmentColor;

const float PI = 3.14159265359;
const float MAX_REFLECTION_LOD = 4.0;
const mat2 OCTAVE_ROT = mat2(0.80, 0.60, -0.60, 0.80);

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

float fbm2D(vec2 p)
{
    float value = 0.0;
    float amplitude = 0.5;
    for (int i = 0; i < 4; ++i)
    {
        value += amplitude * noise2D(p);
        p = OCTAVE_ROT * p * 2.03 + vec2(17.1, 31.7);
        amplitude *= 0.5;
    }
    return value;
}

vec2 noiseGrad2D(vec2 p)
{
    float eps = 0.04;
    float h0 = noise2D(p);
    float hx = noise2D(p + vec2(eps, 0.0));
    float hz = noise2D(p + vec2(0.0, eps));
    return vec2(hx - h0, hz - h0) / eps;
}

float distributionGGX(float NdotH, float roughness)
{
    float a = roughness * roughness;
    float a2 = a * a;
    float denom = NdotH * NdotH * (a2 - 1.0) + 1.0;
    return a2 / max(PI * denom * denom, 1e-6);
}

float geometrySchlickGGX(float NdotV, float roughness)
{
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotV / max(NdotV * (1.0 - k) + k, 1e-6);
}

float geometrySmith(float NdotV, float NdotL, float roughness)
{
    return geometrySchlickGGX(NdotV, roughness) * geometrySchlickGGX(NdotL, roughness);
}

vec3 fresnelSchlick(float cosTheta, vec3 F0)
{
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 fresnelSchlickRoughness(float cosTheta, vec3 F0, float roughness)
{
    return F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

float sampleCascade(int cascade, vec3 worldPos, vec3 geomNormal, float NdotL)
{
    float normalBias = uCascadeTexelSizes[cascade] * (2.0 - 1.4 * NdotL);
    vec4 lightSpacePos = uLightSpaceMatrices[cascade] * vec4(worldPos + geomNormal * normalBias, 1.0);
    vec3 projCoords = lightSpacePos.xyz / lightSpacePos.w;
    projCoords = projCoords * 0.5 + 0.5;

    if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 || projCoords.y < 0.0 || projCoords.y > 1.0)
        return 0.0;

    float depthBias = max(0.0012 * (1.0 - NdotL), 0.0003);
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

vec3 computeHeadlightLighting(vec3 worldPos, vec3 normal, vec3 albedo)
{
    if (uHeadlightsEnabled == 0)
        return vec3(0.0);

    vec3 lighting = vec3(0.0);
    for (int i = 0; i < 2; ++i)
    {
        vec3 fromLight = worldPos - uHeadlightPositions[i];
        float distanceToLight = length(fromLight);
        vec3 lightRay = fromLight / max(distanceToLight, 1e-4);
        float cone = smoothstep(0.84, 0.94, dot(normalize(uHeadlightDirection), lightRay));
        float attenuation = 1.0 / (1.0 + 0.02 * distanceToLight + 0.012 * distanceToLight * distanceToLight);
        float NdotL = max(dot(normal, -lightRay), 0.0);
        lighting += albedo * vec3(1.0, 0.88, 0.70) * (80.0 / PI) * attenuation * cone * NdotL;
    }
    return lighting;
}

void evaluateTerrainSurface(
    vec3 baseNormal,
    float detailFade,
    out vec3 outAlbedo,
    out vec3 outNormal,
    out float outRoughness,
    out float outAo)
{
    float height = vWorldPosition.y;
    float slope = 1.0 - clamp(baseNormal.y, 0.0, 1.0);
    vec2 worldXZ = vWorldPosition.xz;

    float macroNoise = fbm2D(worldXZ * 0.045);
    float midNoise = fbm2D(worldXZ * 0.28);
    float fineNoise = noise2D(worldXZ * 4.5);

    // Grass / meadow with organic dry & lush patches
    vec3 lowGrass = pow(vec3(0.16, 0.31, 0.10), vec3(2.2));
    vec3 highGrass = pow(vec3(0.32, 0.45, 0.18), vec3(2.2));
    vec3 dryGrass = pow(vec3(0.38, 0.35, 0.17), vec3(2.2));
    vec3 grassColor = mix(lowGrass, highGrass, smoothstep(-10.0, 20.0, height));
    grassColor = mix(grassColor, dryGrass, smoothstep(0.45, 0.78, macroNoise) * 0.55);
    grassColor *= 0.80 + 0.40 * midNoise;

    // Organic FBM rock variation without periodic height banding
    vec3 darkRock = pow(vec3(0.28, 0.26, 0.23), vec3(2.2));
    vec3 lightRock = pow(vec3(0.46, 0.43, 0.38), vec3(2.2));
    float rockTone = clamp(macroNoise * 0.55 + midNoise * 0.35 + smoothstep(5.0, 45.0, height) * 0.25, 0.0, 1.0);
    vec3 rockColor = mix(darkRock, lightRock, rockTone);
    rockColor *= 0.85 + 0.30 * fineNoise;

    float rockBlend = smoothstep(0.15, 0.45, slope + (macroNoise - 0.5) * 0.12);
    vec3 groundColor = mix(grassColor, rockColor, rockBlend);

    // Alpine snow on upper peaks and gentler ridges
    float snowMask = smoothstep(36.0, 56.0, height + (macroNoise - 0.5) * 8.0) *
                     (1.0 - smoothstep(0.22, 0.52, slope));
    vec3 snowColor = pow(vec3(0.84, 0.88, 0.92), vec3(2.2));
    groundColor = mix(groundColor, snowColor, snowMask);

    // Micro-normal perturbation (faded in the distance to avoid temporal aliasing)
    vec2 grassBump = noiseGrad2D(worldXZ * 3.8) * 0.08;
    vec2 rockBump = noiseGrad2D(worldXZ * 1.1) * 0.24 + noiseGrad2D(worldXZ * 5.5) * 0.10;
    vec2 bumpXZ = mix(grassBump, rockBump, rockBlend);
    bumpXZ = mix(bumpXZ, noiseGrad2D(worldXZ * 2.5) * 0.05, snowMask);

    vec3 perturbed = baseNormal + vec3(bumpXZ.x, 0.0, bumpXZ.y) * detailFade;
    outNormal = normalize(perturbed);
    outAlbedo = groundColor;
    outRoughness = mix(0.88, 0.78, rockBlend);
    outRoughness = mix(outRoughness, 0.45 - 0.12 * fineNoise, snowMask);
    outAo = 0.84 + 0.16 * midNoise;
}

void evaluateRoadSurface(
    vec3 baseNormal,
    float detailFade,
    out vec3 outAlbedo,
    out vec3 outNormal,
    out float outRoughness,
    out float outAo)
{
    vec2 worldXZ = vWorldPosition.xz;
    float roadX = (vRoadCoords.x - 0.5) * 16.0;
    float roadZ = vRoadCoords.y;

    float weathering = fbm2D(worldXZ * 0.22);
    float mediumGrain = noise2D(worldXZ * 3.2);
    float fineGrain = noise2D(worldXZ * 24.0);

    // Base aged dark asphalt
    vec3 asphaltDark = pow(vec3(0.085, 0.090, 0.098), vec3(2.2));
    vec3 asphaltLight = pow(vec3(0.145, 0.150, 0.158), vec3(2.2));
    vec3 asphalt = mix(asphaltDark, asphaltLight, weathering * 0.75 + mediumGrain * 0.25);
    asphalt *= 0.84 + 0.32 * fineGrain;

    // Polished tire tracks in each lane (centered around +/- 3.1m)
    float tireTrack = exp(-pow((abs(roadX) - 3.1) / 1.15, 2.0));
    asphalt *= mix(1.0, 0.80, tireTrack);

    // Anti-aliased highway markings
    float dx = max(fwidth(roadX), 0.015);
    float dz = max(fwidth(roadZ), 0.015);

    // Solid white edge lines at +/- 6.3m
    float edgeLineDist = abs(abs(roadX) - 6.3);
    float edgeLine = 1.0 - smoothstep(0.09 - dx, 0.09 + dx, edgeLineDist);

    // Dashed warm-amber centerline
    float centerDist = abs(roadX);
    float centerStripe = 1.0 - smoothstep(0.10 - dx, 0.10 + dx, centerDist);
    float cycleZ = mod(roadZ + 6.0, 12.0);
    float dash = smoothstep(4.2 - dz, 4.2 + dz, cycleZ) * (1.0 - smoothstep(7.8 - dz, 7.8 + dz, cycleZ));
    float centerDash = centerStripe * dash;

    // Slight paint wear from asphalt micro-texture
    float paintWear = 0.78 + 0.22 * smoothstep(0.2, 0.7, mediumGrain);
    vec3 whitePaint = pow(vec3(0.84, 0.84, 0.80), vec3(2.2));
    vec3 yellowPaint = pow(vec3(0.88, 0.68, 0.18), vec3(2.2));

    float paintMask = clamp(edgeLine + centerDash, 0.0, 1.0) * paintWear;
    vec3 paintColor = mix(whitePaint, yellowPaint, clamp(centerDash / max(edgeLine + centerDash, 1e-4), 0.0, 1.0));
    vec3 roadColor = mix(asphalt, paintColor, paintMask);

    // Coarse gravel / dusty shoulder outside 6.8m..8.0m
    float shoulderMask = smoothstep(6.7 + (weathering - 0.5) * 0.4, 7.9, abs(roadX));
    vec3 gravelColor = pow(vec3(0.29, 0.27, 0.23), vec3(2.2)) * (0.75 + 0.50 * fineGrain);
    roadColor = mix(roadColor, gravelColor, shoulderMask);

    // Micro-normal grain for realistic sun/sky road sheen
    vec2 asphaltBump = (noiseGrad2D(worldXZ * 22.0) * 0.035 + noiseGrad2D(worldXZ * 5.0) * 0.025);
    vec2 gravelBump = noiseGrad2D(worldXZ * 9.0) * 0.14;
    vec2 bumpXZ = mix(asphaltBump, gravelBump, shoulderMask);

    outNormal = normalize(baseNormal + vec3(bumpXZ.x, 0.0, bumpXZ.y) * detailFade);
    outAlbedo = roadColor;

    float baseRoughness = mix(0.68, 0.52, tireTrack);
    baseRoughness = mix(baseRoughness, 0.42, paintMask);
    outRoughness = clamp(mix(baseRoughness, 0.90, shoulderMask) + (fineGrain - 0.5) * 0.08, 0.25, 0.95);
    outAo = 0.92 + 0.08 * mediumGrain;
}

void main()
{
    vec3 geomNormal = normalize(vNormal);
    float cameraDistance = length(uCameraPosition - vWorldPosition);
    float detailFade = 1.0 - smoothstep(45.0, 240.0, cameraDistance);

    vec3 linearAlbedo;
    vec3 N;
    float roughness;
    float surfaceAo;

    if (uUseSurfaceColor)
        evaluateRoadSurface(geomNormal, detailFade, linearAlbedo, N, roughness, surfaceAo);
    else
        evaluateTerrainSurface(geomNormal, detailFade, linearAlbedo, N, roughness, surfaceAo);

    vec3 V = normalize(uCameraPosition - vWorldPosition);
    vec3 L = normalize(uSunDirection);
    vec3 H = normalize(V + L);
    vec3 R = reflect(-V, N);

    float NdotV = max(dot(N, V), 1e-4);
    float NdotL = max(dot(N, L), 0.0);
    float NdotH = max(dot(N, H), 0.0);
    float HdotV = max(dot(H, V), 0.0);
    float geomNdotL = max(dot(geomNormal, L), 0.0);

    float shadow = computeShadow(vWorldPosition, geomNormal, geomNdotL);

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

    vec3 F0 = vec3(0.04);

    float NDF = distributionGGX(NdotH, roughness);
    float G = geometrySmith(NdotV, NdotL, roughness);
    vec3 F = fresnelSchlick(HdotV, F0);
    vec3 specularDirect = (NDF * G * F) / max(4.0 * NdotV * NdotL, 1e-4);
    vec3 kD = vec3(1.0) - F;
    vec3 directLighting = (kD * linearAlbedo / PI + specularDirect) * uSunRadiance * NdotL * (1.0 - shadow);

    vec3 F_ibl = fresnelSchlickRoughness(NdotV, F0, roughness);
    vec3 kD_ibl = vec3(1.0) - F_ibl;
    vec3 irradiance = texture(uIrradianceMap, N).rgb;
    vec3 prefiltered = textureLod(uPrefilterMap, R, roughness * MAX_REFLECTION_LOD).rgb;
    vec2 brdf = texture(uBrdfLut, vec2(NdotV, roughness)).rg;
    vec3 specularIbl = prefiltered * (F_ibl * brdf.x + brdf.y);

    vec3 ambient = (kD_ibl * irradiance * linearAlbedo + specularIbl) * surfaceAo * contactAo;
    vec3 litColor = ambient + directLighting + computeHeadlightLighting(vWorldPosition, N, linearAlbedo);

    vec3 viewDir = normalize(vWorldPosition - uCameraPosition);
    float sunCos = max(dot(viewDir, L), 0.0);
    vec3 aerialFog = mix(uHorizonColor, uSunHazeColor, pow(sunCos, 5.0) * 0.75);
    float heightDensity = exp(-max(vWorldPosition.y, 0.0) * 0.008);
    float fogAmount = clamp(1.0 - exp(-pow(cameraDistance * 0.0019 * (0.7 + 0.3 * heightDensity), 2.0)), 0.0, 1.0);

    fragmentColor = vec4(mix(litColor, aerialFog, fogAmount), 1.0);
}
