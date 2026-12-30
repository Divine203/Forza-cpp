#version 330 core

in vec2 vTexCoord;

uniform sampler2D uSourceTexture;
uniform vec2 uSourceTexelSize;
uniform int uMipLevel;
uniform float uThreshold;
uniform float uSoftKnee;

out vec4 fragmentColor;

float karisWeight(vec3 color)
{
    vec3 srgb = pow(max(color, vec3(0.0)), vec3(1.0 / 2.2));
    float luma = dot(srgb, vec3(0.2126, 0.7152, 0.0722));
    return 1.0 / (1.0 + luma);
}

vec3 prefilter(vec3 color)
{
    color = max(color, vec3(0.0));
    float brightness = max(color.r, max(color.g, color.b));
    float knee = uThreshold * uSoftKnee + 1e-5;
    float soft = clamp(brightness - uThreshold + knee, 0.0, 2.0 * knee);
    soft = (soft * soft) / (4.0 * knee);
    float contribution = max(soft, brightness - uThreshold) / max(brightness, 1e-5);
    return color * max(contribution, 0.0);
}

void main()
{
    float x = uSourceTexelSize.x;
    float y = uSourceTexelSize.y;

    vec3 a = texture(uSourceTexture, vTexCoord + vec2(-2.0 * x,  2.0 * y)).rgb;
    vec3 b = texture(uSourceTexture, vTexCoord + vec2( 0.0,      2.0 * y)).rgb;
    vec3 c = texture(uSourceTexture, vTexCoord + vec2( 2.0 * x,  2.0 * y)).rgb;

    vec3 d = texture(uSourceTexture, vTexCoord + vec2(-2.0 * x,  0.0)).rgb;
    vec3 e = texture(uSourceTexture, vTexCoord).rgb;
    vec3 f = texture(uSourceTexture, vTexCoord + vec2( 2.0 * x,  0.0)).rgb;

    vec3 g = texture(uSourceTexture, vTexCoord + vec2(-2.0 * x, -2.0 * y)).rgb;
    vec3 h = texture(uSourceTexture, vTexCoord + vec2( 0.0,     -2.0 * y)).rgb;
    vec3 i = texture(uSourceTexture, vTexCoord + vec2( 2.0 * x, -2.0 * y)).rgb;

    vec3 j = texture(uSourceTexture, vTexCoord + vec2(-x,  y)).rgb;
    vec3 k = texture(uSourceTexture, vTexCoord + vec2( x,  y)).rgb;
    vec3 l = texture(uSourceTexture, vTexCoord + vec2(-x, -y)).rgb;
    vec3 m = texture(uSourceTexture, vTexCoord + vec2( x, -y)).rgb;

    vec3 downsample;
    if (uMipLevel == 0)
    {
        vec3 group0 = (a + b + d + e) * 0.25;
        vec3 group1 = (b + c + e + f) * 0.25;
        vec3 group2 = (d + e + g + h) * 0.25;
        vec3 group3 = (e + f + h + i) * 0.25;
        vec3 group4 = (j + k + l + m) * 0.25;

        float w0 = karisWeight(group0) * 0.125;
        float w1 = karisWeight(group1) * 0.125;
        float w2 = karisWeight(group2) * 0.125;
        float w3 = karisWeight(group3) * 0.125;
        float w4 = karisWeight(group4) * 0.5;

        downsample = (group0 * w0 + group1 * w1 + group2 * w2 + group3 * w3 + group4 * w4) /
                     max(w0 + w1 + w2 + w3 + w4, 1e-5);
        downsample = prefilter(downsample);
    }
    else
    {
        downsample = e * 0.125;
        downsample += (a + c + g + i) * 0.03125;
        downsample += (b + d + f + h) * 0.0625;
        downsample += (j + k + l + m) * 0.125;
        downsample = max(downsample, vec3(0.0));
    }

    fragmentColor = vec4(downsample, 1.0);
}
