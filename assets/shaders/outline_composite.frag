#version 330 core
uniform sampler2D uMaskTexture;
uniform vec2 uTexelSize;
uniform vec4 uOutlineColor;
uniform float uOutlineWidth;
in vec2 vUv;
out vec4 FragColor;

void main()
{
    float mask = texture(uMaskTexture, vUv).r;
    if (mask >= 1.0) discard;
    float outer = 0.0;
    // Fractional coverage from the resolved mask and a round, pixel-sized kernel.
    for (int i = 0; i < 16; ++i)
    {
        float a = 0.39269908 * float(i);
        vec2 delta = vec2(cos(a), sin(a)) * uTexelSize * uOutlineWidth;
        outer = max(outer, texture(uMaskTexture, vUv + delta).r);
        if (i % 2 == 0) outer = max(outer, texture(uMaskTexture, vUv + delta * 0.5).r);
    }
    FragColor = vec4(uOutlineColor.rgb, uOutlineColor.a * outer * (1.0 - mask));
}
