#version 330 core
in vec3 vNearPoint;
in vec3 vFarPoint;
out vec4 FragColor;

uniform mat4 uVP;
uniform vec3 uEye;
uniform vec4 uGridColorMinor;
uniform vec4 uGridColorMajor;
uniform float uCellSize;

float lines(vec2 uv)
{
    vec2 d = max(fwidth(uv), vec2(0.000001));
    vec2 distancePx = abs(fract(uv - 0.5) - 0.5) / d;
    vec2 weight = (1.0 - smoothstep(vec2(0.0), vec2(1.0), distancePx))
                * (1.0 - smoothstep(vec2(0.08), vec2(0.25), d));
    return max(weight.x, weight.y);
}

void main()
{
    vec3 ray = vFarPoint - vNearPoint;
    float z = abs(ray.z) > 0.00001 ? ray.z : 0.00001;
    float t = -vNearPoint.z / z;
    vec3 hit = vNearPoint + t * ray;
    vec2 uv = hit.xy / max(uCellSize, 0.001);
    float minor = lines(uv);
    float major = lines(uv / 8.0);
    if (abs(ray.z) < 0.00001 || t < 0.0 || t > 1.0) discard;
    float fade = 1.0 - smoothstep(150.0, 920.0, distance(uEye, hit));
    float alpha = max(minor * uGridColorMinor.a, major * uGridColorMajor.a) * fade;
    if (alpha < 0.004) discard;
    vec4 clip = uVP * vec4(hit, 1.0);
    gl_FragDepth = clip.z / clip.w * 0.5 + 0.500001;
    FragColor = vec4(mix(uGridColorMinor.rgb, uGridColorMajor.rgb, major), alpha);
}
