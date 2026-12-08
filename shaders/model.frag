#version 330 core

in vec3 vWorldPosition;
in vec3 vNormal;
in vec2 vTextureCoordinates;

uniform sampler2D uBaseColorTexture;
uniform bool uHasTexture;
uniform vec4 uBaseColorFactor;
uniform vec3 uSunDirection;
uniform vec3 uCameraPosition;
uniform vec3 uFogColor;

out vec4 fragmentColor;

void main()
{
    vec4 baseColor = uBaseColorFactor;
    if (uHasTexture)
        baseColor *= texture(uBaseColorTexture, vTextureCoordinates);

    if (baseColor.a < 0.05)
        discard;

    vec3 normal = normalize(vNormal);
    if (!gl_FrontFacing)
        normal = -normal;

    vec3 sunDirection = normalize(uSunDirection);
    float diffuse = max(dot(normal, sunDirection), 0.0);
    vec3 color = baseColor.rgb * (0.60 + diffuse * 0.40);

    vec3 viewDirection = normalize(uCameraPosition - vWorldPosition);
    vec3 halfwayDirection = normalize(sunDirection + viewDirection);
    float specular = pow(max(dot(normal, halfwayDirection), 0.0), 64.0);
    color += vec3(0.30) * specular;

    float cameraDistance = length(uCameraPosition - vWorldPosition);
    float fogAmount = 1.0 - exp(-pow(cameraDistance * 0.0025, 2.0));
    fogAmount = clamp(fogAmount, 0.0, 1.0);

    fragmentColor = vec4(mix(color, uFogColor, fogAmount), baseColor.a);
}
