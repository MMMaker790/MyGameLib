#version 330

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 3) in vec3 inSmoothNormal;

uniform mat4 uWorldTransform;
uniform mat4 uViewProj;

uniform float uOutlineWidth;
uniform mat4 uView;
uniform mat4 uProjection;

out vec3 fragNormal;
out vec3 fragWorldPos;

void main()
{
    vec4 worldPos = vec4(inPosition, 1.0) * uWorldTransform;
    vec3 smoothWorldNormal = normalize(inSmoothNormal * transpose(inverse(mat3(uWorldTransform))));
    worldPos.xyz += smoothWorldNormal * uOutlineWidth;

    fragWorldPos = worldPos.xyz;
    gl_Position = worldPos * uViewProj;

    fragNormal = normalize(inNormal * transpose(inverse(mat3(uWorldTransform))));
}