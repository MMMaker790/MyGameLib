#version 330

// 頂点属性（PosNormTexレイアウト: loc0=位置vec3, loc2=テクスチャ座標vec2）
layout(location = 0) in vec3 inPosition;
layout(location = 2) in vec2 inTexCoord;

out vec2 fragTexCoord;

void main()
{
    // スクリーンクアッドをフルスクリーンに展開（位置は±0.5なので×2）
    gl_Position = vec4(inPosition.xy * 2.0, 0.0, 1.0);

    // テクスチャ座標
    fragTexCoord = inTexCoord;
}