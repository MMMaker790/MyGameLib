#version 330

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;

uniform mat4 uWorldTransform;
uniform mat4 uViewProj;

uniform float uOutlineWidth;

void main()
{
    vec3 outlinePos = inPosition + inNormal * uOutlineWidth;
    vec4 pos = vec4(outlinePos, 1.0);
    pos = pos * uWorldTransform;
    gl_Position = pos * uViewProj;
}