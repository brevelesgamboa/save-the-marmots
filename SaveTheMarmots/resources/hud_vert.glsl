#version 330 core
layout(location = 0) in vec2 vertPos;
layout(location = 1) in vec2 vertUV;

uniform vec2 viewport;
out vec2 vUV;

void main()
{
    vec2 ndc = (vertPos / viewport) * 2.0 - 1.0;
    ndc.y = -ndc.y;
    gl_Position = vec4(ndc, 0.0, 1.0);
    vUV = vertUV;
}
