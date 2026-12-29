#version 330 core

in float vSpeed;
in vec3 vViewPos;

uniform mat4 uProjection;
uniform float uParticleRadius;
uniform samplerCube uSkybox;
uniform mat4 uInvView;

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

    vec3 viewDir = normalize(-vViewPos);
    vec3 reflView = reflect(-viewDir, normal);
    vec3 reflWorld = mat3(uInvView) * reflView;
    vec3 skyColor = texture(uSkybox, reflWorld).rgb;

    float fresnel = 0.20 + 0.70 * pow(1.0 - max(dot(normal, viewDir), 0.0), 2.5);
    float spec = pow(max(dot(reflView, lightDir), 0.0), 32.0) * 0.45;

    vec3 litWater = baseColor * (ambient + 0.72 * diffuse);

    vec3 color = mix(litWater, skyColor, fresnel) + vec3(spec);
    FragColor = vec4(color, 1.0);

    vec4 clipPos = uProjection * vec4(vViewPos + normal * uParticleRadius, 1.0);
    float ndcDepth = clipPos.z / clipPos.w;
    gl_FragDepth = ndcDepth * 0.5 + 0.5;
}