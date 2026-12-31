#version 330 core
uniform mat4 uInverseVP;
out vec3 vNearPoint;
out vec3 vFarPoint;

void main()
{
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
    vec4 a = uInverseVP * vec4(p, -1.0, 1.0);
    vec4 b = uInverseVP * vec4(p,  1.0, 1.0);
    vNearPoint = a.xyz / a.w;
    vFarPoint = b.xyz / b.w;
    gl_Position = vec4(p, 0.0, 1.0);
}
