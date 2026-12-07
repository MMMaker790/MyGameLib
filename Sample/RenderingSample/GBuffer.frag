#version 330

// vertから
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec3 fragWorldPos;

// uniform
uniform sampler2D uTexture;

// Gバッファへの出力
layout(location = 0) out vec4 outDiffuse;   // 拡散色＋アルファ
layout(location = 1) out vec4 outNormal;    // 法線
layout(location = 2) out vec4 outWorldPos;  // ワールド座標

void main()
{
    vec4 texColor = texture(uTexture, fragTexCoord);

    // 拡散色（アルファチャンネルもそのまま）
    outDiffuse = texColor;

    // 法線（正規化して符号付きのまま格納）
    outNormal = vec4(normalize(fragNormal), 1.0);

    // ワールド座標
    outWorldPos = vec4(fragWorldPos, 1.0);
}