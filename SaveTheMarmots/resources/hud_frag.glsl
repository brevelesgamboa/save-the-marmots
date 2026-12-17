#version 330 core

uniform sampler2D fontTex;
uniform vec4 uColor;
uniform int useTexture;

in vec2 vUV;
out vec4 color;

void main()
{
    if (useTexture == 0) {
        color = uColor;
        return;
    }
    float alpha = texture(fontTex, vUV).r;
    if (alpha < 0.5) discard;
    color = vec4(uColor.rgb, uColor.a * alpha);
}
