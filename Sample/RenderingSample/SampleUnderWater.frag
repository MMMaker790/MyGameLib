
#version 330

in vec2 fragTexCoord;

out vec4 fragColor;

uniform sampler2D uTexture;
uniform float uTime;
uniform vec2 uResolution;
uniform float uIntensity = 0.5;

// 水中の色
const vec3 WATER_COLOR = vec3(0.02, 0.30, 0.48);

void main()
{
    vec2 uv = fragTexCoord;

    // 水の屈折による画面の歪み
    float waveX = sin(uv.y * 20.0 + uTime * 1.5) * 0.7;
    float waveY = cos(uv.x * 16.0 + uTime * 1.2) * 0.7;

    vec2 distortion = vec2(
        waveX * 0.004,
        waveY * 0.003
    );

    uv += distortion * uIntensity;

    // シーンの色を取得
    vec3 sceneColor = texture(uTexture, uv).rgb;

    // 青緑色の色調補正
    vec3 tintedColor = sceneColor * vec3(0.35, 0.75, 1.0);

    tintedColor = mix(tintedColor, WATER_COLOR, 0.15);

    // 水中フォグ
    float fog = 0.25;

    vec3 finalColor = mix(tintedColor, WATER_COLOR, fog);

    // エフェクト強度
    finalColor = mix(sceneColor,finalColor,uIntensity);

    fragColor = vec4(finalColor, 1.0);
}
