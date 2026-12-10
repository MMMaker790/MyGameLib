#version 330 core

in vec2 fragTexCoord;

out vec4 fragColor;

uniform sampler2D uTexture;

void main()
{
    vec4 color = texture(uTexture, fragTexCoord);

    vec3 sepia = vec3(
        dot(color.rgb, vec3(0.393, 0.769, 0.189)),
        dot(color.rgb, vec3(0.349, 0.686, 0.168)),
        dot(color.rgb, vec3(0.272, 0.534, 0.131))
    );

    fragColor = vec4(clamp(sepia, 0.0, 1.0), color.a);
}