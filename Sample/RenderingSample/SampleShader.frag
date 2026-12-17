#version 330

// vertから
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec3 fragWorldPos;

// uniform
uniform sampler2D uTexture;

layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec4 outNormal;
layout(location = 2) out vec4 outWorldPos;

void main()
{
    vec4 texColor = texture(uTexture, fragTexCoord);
    
    fragColor = texColor;

    // 法線（正規化して符号付きのまま格納）
    outNormal = vec4(normalize(fragNormal), 1.0);

    // ワールド座標
    outWorldPos = vec4(fragWorldPos, 1.0);
}