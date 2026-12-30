#version 330 core

in vec2 vTexCoord;

uniform sampler2D uSourceTexture;
uniform vec2 uFilterRadius;

out vec4 fragmentColor;

void main()
{
    float x = uFilterRadius.x;
    float y = uFilterRadius.y;

    vec3 a = texture(uSourceTexture, vTexCoord + vec2(-x,  y)).rgb;
    vec3 b = texture(uSourceTexture, vTexCoord + vec2(0.0, y)).rgb;
    vec3 c = texture(uSourceTexture, vTexCoord + vec2( x,  y)).rgb;

    vec3 d = texture(uSourceTexture, vTexCoord + vec2(-x,  0.0)).rgb;
    vec3 e = texture(uSourceTexture, vTexCoord).rgb;
    vec3 f = texture(uSourceTexture, vTexCoord + vec2( x,  0.0)).rgb;

    vec3 g = texture(uSourceTexture, vTexCoord + vec2(-x, -y)).rgb;
    vec3 h = texture(uSourceTexture, vTexCoord + vec2(0.0,-y)).rgb;
    vec3 i = texture(uSourceTexture, vTexCoord + vec2( x, -y)).rgb;

    vec3 upsample = e * 4.0;
    upsample += (b + d + f + h) * 2.0;
    upsample += (a + c + g + i);
    upsample *= (1.0 / 16.0);

    fragmentColor = vec4(max(upsample, vec3(0.0)), 1.0);
}
