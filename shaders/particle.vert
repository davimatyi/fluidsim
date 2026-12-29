#version 330 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in float aSpeed;

uniform mat4 uView;
uniform mat4 uProjection;
uniform float uParticleRadius;
uniform float uViewportHeight;

out float vSpeed;
out vec3 vViewPos;

void main()
{
    vec4 viewPos = uView * vec4(aPos, 1.0);
    vViewPos = viewPos.xyz;
    vSpeed = aSpeed;

    gl_Position = uProjection * viewPos;

    float dist = max(-viewPos.z, 0.05);
    gl_PointSize = (uParticleRadius * uViewportHeight * uProjection[1][1]) / dist;
}