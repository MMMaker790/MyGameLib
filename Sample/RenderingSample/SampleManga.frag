#version 330 core

in vec2 fragTexCoord;
out vec4 fragColor;

uniform sampler2D uTexture;
uniform vec2 uResolution;

uniform float uColorLevels = 4.0;
uniform float uEdgeThreshold = 0.1;
uniform float uEdgeStrength = 0.3;

float GetLuminance(vec3 color)
{
    return dot(color, vec3(0.299, 0.587, 0.114));
}

void main()
{
    vec2 texel = 1.0 / uResolution;

    vec3 color = texture(uTexture, fragTexCoord).rgb;

    // 1. 色の階調化
    vec3 posterized =
        floor(color * uColorLevels) /
        (uColorLevels - 1.0);

    posterized = clamp(posterized, 0.0, 1.0);

    // 2. 輪郭線抽出
    float left = GetLuminance(
        texture(uTexture, fragTexCoord - vec2(texel.x, 0.0)).rgb
    );

    float right = GetLuminance(
        texture(uTexture, fragTexCoord + vec2(texel.x, 0.0)).rgb
    );

    float up = GetLuminance(
        texture(uTexture, fragTexCoord + vec2(0.0, texel.y)).rgb
    );

    float down = GetLuminance(
        texture(uTexture, fragTexCoord - vec2(0.0, texel.y)).rgb
    );

    float edge =
        abs(left - right) +
        abs(up - down);

    edge = smoothstep(
        uEdgeThreshold,
        uEdgeThreshold + 0.1,
        edge
    );

    // 3. 黒い輪郭線を合成
    vec3 finalColor = mix(
        posterized,
        vec3(0.0),
        edge * uEdgeStrength
    );

    fragColor = vec4(finalColor, 1.0);
}