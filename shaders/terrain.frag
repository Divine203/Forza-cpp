#version 330 core

in vec3 vWorldPosition;
in vec3 vNormal;

uniform vec3 uSunDirection;
uniform vec3 uCameraPosition;
uniform vec3 uFogColor;

out vec4 fragmentColor;

void main()
{
    vec3 normal = normalize(vNormal);
    vec3 groundColor = vec3(0.24, 0.40, 0.16);

    float diffuse = max(dot(normal, normalize(uSunDirection)), 0.0);
    vec3 litColor = groundColor * (0.55 + diffuse * 0.45);

    float cameraDistance = length(uCameraPosition - vWorldPosition);
    float fogAmount = 1.0 - exp(-pow(cameraDistance * 0.0022, 2.0));
    fogAmount = clamp(fogAmount, 0.0, 1.0);

    fragmentColor = vec4(mix(litColor, uFogColor, fogAmount), 1.0);
}
