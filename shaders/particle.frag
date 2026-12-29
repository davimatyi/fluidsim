#version 330 core

in float vSpeed;
in vec3 vViewPos;

uniform mat4 uProjection;
uniform float uParticleRadius;

out vec4 FragColor;

void main()
{
    vec2 coord = gl_PointCoord * 2.0 - 1.0;
    coord.y = -coord.y;

    float r2 = dot(coord, coord);
    if(r2 > 1.0)
        discard;

    float z = sqrt(1.0 - r2);
    vec3 normal = normalize(vec3(coord, z));

    vec3 lightDir = normalize(vec3(0.4, 0.8, 0.6));
    float diffuse = max(dot(normal, lightDir), 0.0);
    float ambient = 0.28;

    vec3 deepBlue = vec3(0.08, 0.38, 0.82);
    vec3 foamCyan = vec3(0.65, 0.92, 1.00);
    vec3 baseColor = mix(deepBlue, foamCyan, clamp(vSpeed / 4.5, 0.0, 1.0));

    vec3 color = baseColor * (ambient + 0.72 * diffuse);
    FragColor = vec4(color, 1.0);

    vec4 clipPos = uProjection * vec4(vViewPos + normal * uParticleRadius, 1.0);
    float ndcDepth = clipPos.z / clipPos.w;
    gl_FragDepth = ndcDepth * 0.5 + 0.5;
}