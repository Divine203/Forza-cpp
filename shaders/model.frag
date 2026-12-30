#version 330 core

in vec3 vWorldPosition;
in vec3 vNormal;
in vec2 vTextureCoordinates;
in vec4 vTangent;
in float vViewDepth;

uniform sampler2D uBaseColorTexture;
uniform sampler2D uMetallicRoughnessTexture;
uniform sampler2D uNormalTexture;
uniform sampler2D uOcclusionTexture;
uniform sampler2D uEmissiveTexture;

uniform samplerCube uIrradianceMap;
uniform samplerCube uPrefilterMap;
uniform sampler2D uBrdfLut;
uniform sampler2DArray uShadowMap;

uniform mat4 uLightSpaceMatrices[3];
uniform vec3 uCascadeSplits;
uniform vec3 uCascadeTexelSizes;

uniform int uHasBaseColorTexture;
uniform int uHasMetallicRoughnessTexture;
uniform int uHasNormalTexture;
uniform int uHasOcclusionTexture;
uniform int uHasEmissiveTexture;
uniform int uIsBlended;
uniform int uAlphaCutout;

uniform vec4 uBaseColorFactor;
uniform vec3 uEmissiveFactor;
uniform float uMetallicFactor;
uniform float uRoughnessFactor;
uniform float uNormalScale;
uniform float uOcclusionStrength;
uniform float uClearcoatFactor;
uniform float uClearcoatRoughnessFactor;

uniform vec3 uSunDirection;
uniform vec3 uSunRadiance;
uniform vec3 uCameraPosition;
uniform vec3 uHorizonColor;
uniform vec3 uSunHazeColor;
uniform vec3 uHeadlightPositions[2];
uniform vec3 uHeadlightDirection;
uniform int uHeadlightsEnabled;

out vec4 fragmentColor;

const float PI = 3.14159265359;
const float MAX_REFLECTION_LOD = 4.0;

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

vec3 resolveNormal()
{
    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing)
        N = -N;

    if (uHasNormalTexture == 0 || abs(vTangent.w) < 0.5)
        return N;

    vec3 T = normalize(vTangent.xyz - N * dot(N, vTangent.xyz));
    vec3 B = cross(N, T) * vTangent.w;
    vec3 mapNormal = texture(uNormalTexture, vTextureCoordinates).xyz * 2.0 - 1.0;
    mapNormal.xy *= uNormalScale;
    return normalize(mat3(T, B, N) * mapNormal);
}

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

void main()
{
    vec4 baseColor = uBaseColorFactor;
    if (uHasBaseColorTexture != 0)
        baseColor *= texture(uBaseColorTexture, vTextureCoordinates);

    if (uAlphaCutout != 0 && baseColor.a < 0.35)
        discard;

    if (uIsBlended == 0 && baseColor.a < 0.05)
        discard;

    vec3 albedo = baseColor.rgb;
    float metallic = clamp(uMetallicFactor, 0.0, 1.0);
    float roughness = clamp(uRoughnessFactor, 0.04, 1.0);
    if (uHasMetallicRoughnessTexture != 0)
    {
        vec4 mr = texture(uMetallicRoughnessTexture, vTextureCoordinates);
        roughness = clamp(roughness * mr.g, 0.04, 1.0);
        metallic = clamp(metallic * mr.b, 0.0, 1.0);
    }

    float ao = 1.0;
    if (uHasOcclusionTexture != 0)
    {
        float occ = texture(uOcclusionTexture, vTextureCoordinates).r;
        ao = mix(1.0, occ, clamp(uOcclusionStrength, 0.0, 1.0));
    }

    vec3 emissive = uEmissiveFactor;
    if (uHasEmissiveTexture != 0)
        emissive *= texture(uEmissiveTexture, vTextureCoordinates).rgb;

    vec3 N = resolveNormal();
    vec3 geomNormal = normalize(vNormal);
    if (!gl_FrontFacing)
        geomNormal = -geomNormal;

    vec3 V = normalize(uCameraPosition - vWorldPosition);
    vec3 L = normalize(uSunDirection);
    vec3 H = normalize(V + L);
    vec3 R = reflect(-V, N);

    float NdotV = max(dot(N, V), 1e-4);
    float NdotL = max(dot(N, L), 0.0);
    float NdotH = max(dot(N, H), 0.0);
    float HdotV = max(dot(H, V), 0.0);
    float shadow = computeShadow(vWorldPosition, geomNormal, max(dot(geomNormal, L), 0.0));

    vec3 F0 = mix(vec3(0.04), albedo, metallic);

    // Direct sunlight Cook-Torrance BRDF
    float NDF = distributionGGX(NdotH, roughness);
    float G = geometrySmith(NdotV, NdotL, roughness);
    vec3 F = fresnelSchlick(HdotV, F0);

    vec3 specularDirect = (NDF * G * F) / max(4.0 * NdotV * NdotL, 1e-4);
    vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
    vec3 directLighting = (kD * albedo / PI + specularDirect) * uSunRadiance * NdotL * (1.0 - shadow);

    // Indirect IBL
    vec3 F_ibl = fresnelSchlickRoughness(NdotV, F0, roughness);
    vec3 kD_ibl = (vec3(1.0) - F_ibl) * (1.0 - metallic);
    vec3 irradiance = texture(uIrradianceMap, N).rgb;
    vec3 diffuseIbl = irradiance * albedo;

    vec3 prefilteredColor = textureLod(uPrefilterMap, R, roughness * MAX_REFLECTION_LOD).rgb;
    vec2 brdf = texture(uBrdfLut, vec2(NdotV, roughness)).rg;
    vec3 specularIbl = prefilteredColor * (F_ibl * brdf.x + brdf.y);

    vec3 ambient = (kD_ibl * diffuseIbl + specularIbl) * ao;
    vec3 color = ambient + directLighting + computeHeadlightLighting(vWorldPosition, N, albedo);

    // Automotive clearcoat layer (KHR_materials_clearcoat)
    float clearcoat = clamp(uClearcoatFactor, 0.0, 1.0);
    if (clearcoat > 0.0)
    {
        float ccRoughness = clamp(uClearcoatRoughnessFactor, 0.04, 1.0);
        float Fc = fresnelSchlick(NdotV, vec3(0.04)).r * clearcoat;
        float FcDirect = fresnelSchlick(HdotV, vec3(0.04)).r * clearcoat;

        float ccNDF = distributionGGX(NdotH, ccRoughness);
        float ccG = geometrySmith(NdotV, NdotL, ccRoughness);
        float ccDirect = (ccNDF * ccG * FcDirect) / max(4.0 * NdotV * NdotL, 1e-4);

        vec3 ccPrefiltered = textureLod(uPrefilterMap, R, ccRoughness * MAX_REFLECTION_LOD).rgb;
        vec2 ccBrdf = texture(uBrdfLut, vec2(NdotV, ccRoughness)).rg;
        vec3 ccIbl = ccPrefiltered * (Fc * ccBrdf.x + ccBrdf.y) * ao;

        color = color * (1.0 - Fc) + vec3(ccDirect) * uSunRadiance * NdotL * (1.0 - shadow) + ccIbl;
    }

    color += emissive;

    float outAlpha = baseColor.a;
    if (uIsBlended != 0)
    {
        float fresnelGlass = fresnelSchlick(NdotV, vec3(0.04)).r;
        outAlpha = clamp(baseColor.a + fresnelGlass * (1.0 - baseColor.a), 0.0, 1.0);
    }

    float cameraDistance = length(uCameraPosition - vWorldPosition);
    vec3 viewDir = normalize(vWorldPosition - uCameraPosition);
    float sunCos = max(dot(viewDir, L), 0.0);
    vec3 aerialFog = mix(uHorizonColor, uSunHazeColor, pow(sunCos, 5.0) * 0.75);
    float heightDensity = exp(-max(vWorldPosition.y, 0.0) * 0.008);
    float fogAmount = clamp(1.0 - exp(-pow(cameraDistance * 0.0019 * (0.7 + 0.3 * heightDensity), 2.0)), 0.0, 1.0);

    fragmentColor = vec4(mix(color, aerialFog, fogAmount), outAlpha);
}
