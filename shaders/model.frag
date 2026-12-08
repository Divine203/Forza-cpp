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

    vec3 skyAmbient = pow(vec3(0.45, 0.65, 0.92), vec3(2.2)) * 0.85;
    vec3 groundAmbient = pow(vec3(0.28, 0.26, 0.22), vec3(2.2)) * 0.55;
    vec3 ambient = mix(groundAmbient, skyAmbient, normal.y * 0.5 + 0.5);
    vec3 sunLight = vec3(2.4, 2.3, 2.1) * diffuse;

    vec3 viewDirection = normalize(uCameraPosition - vWorldPosition);
    vec3 halfwayDirection = normalize(sunDirection + viewDirection);
    float ndotv = max(dot(normal, viewDirection), 0.0);
    float fresnel = mix(0.04, 0.65, pow(1.0 - ndotv, 5.0));
    float specular = pow(max(dot(normal, halfwayDirection), 0.0), 96.0);

    vec3 color = baseColor.rgb * (ambient + sunLight);
    color += mix(vec3(0.0), skyAmbient * 0.55, fresnel);
    color += vec3(3.2, 3.0, 2.75) * (specular * (0.35 + fresnel));

    float cameraDistance = length(uCameraPosition - vWorldPosition);
    float fogAmount = 1.0 - exp(-pow(cameraDistance * 0.0025, 2.0));
    fogAmount = clamp(fogAmount, 0.0, 1.0);
    vec3 linearFogColor = pow(uFogColor, vec3(2.2));

    fragmentColor = vec4(mix(color, linearFogColor, fogAmount), baseColor.a);
}
