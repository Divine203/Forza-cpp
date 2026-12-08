#version 330 core

in vec3 vWorldPosition;
in vec3 vNormal;

uniform vec3 uSunDirection;
uniform vec3 uCameraPosition;
uniform vec3 uFogColor;
uniform bool uUseSurfaceColor;
uniform vec3 uSurfaceColor;

out vec4 fragmentColor;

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

    float diffuse = max(dot(normal, normalize(uSunDirection)), 0.0);
    vec3 skyAmbient = pow(vec3(0.45, 0.65, 0.92), vec3(2.2)) * 0.85;
    vec3 groundAmbient = pow(vec3(0.28, 0.26, 0.22), vec3(2.2)) * 0.55;
    vec3 ambient = mix(groundAmbient, skyAmbient, normal.y * 0.5 + 0.5);
    vec3 sunLight = vec3(2.4, 2.3, 2.1) * diffuse;

    vec3 litColor = linearAlbedo * (ambient + sunLight);

    float cameraDistance = length(uCameraPosition - vWorldPosition);
    float fogAmount = 1.0 - exp(-pow(cameraDistance * 0.0025, 2.0));
    fogAmount = clamp(fogAmount, 0.0, 1.0);

    fragmentColor = vec4(mix(litColor, linearFogColor, fogAmount), 1.0);
}
