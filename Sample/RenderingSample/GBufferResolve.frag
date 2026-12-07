#version 330

// vertから
in vec2 fragTexCoord;

// uniform
uniform sampler2D uTexDiffuse;    // テクスチャユニット0
uniform sampler2D uTexNormal;     // テクスチャユニット1
uniform sampler2D uTexWorldPos;   // テクスチャユニット2
uniform vec3 uLightDir;
uniform vec3 uLightColor;
uniform vec3 uAmbientLight;

out vec4 fragColor;

void main()
{
    // Gバッファから読み出し
    vec4 diffuse = texture(uTexDiffuse, fragTexCoord);
    vec3 normal  = normalize(texture(uTexNormal, fragTexCoord).rgb);
    vec3 worldPos = texture(uTexWorldPos, fragTexCoord).xyz;

    // 遅延ライティング（平行光源＋環境光）
    float diff = max(dot(normal, normalize(uLightDir)), 0.0);
    vec3 lighting = uAmbientLight + uLightColor * diff;

    fragColor = vec4(diffuse.rgb * lighting, diffuse.a);
}