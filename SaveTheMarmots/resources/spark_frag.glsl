#version 330 core

uniform sampler2D alphaTexture;
in vec4 particleColor;
out vec4 color;

void main()
{
    // From reference: alpha.bmp's red channel gives the soft particle shape.
    // Multiply by the particle's fading alpha.
    float alpha = texture(alphaTexture, gl_PointCoord).r * particleColor.a;
    color = vec4(particleColor.rgb, alpha);
}
