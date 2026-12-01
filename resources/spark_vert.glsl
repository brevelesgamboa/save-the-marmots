#version 330 core

layout(location = 0) in vec3 vertPos;
layout(location = 1) in vec4 vertColor;
uniform mat4 P;
uniform mat4 V;
uniform float viewportHeight;
out vec4 particleColor;

void main()
{
    vec4 eyePosition = V * vec4(vertPos, 1.0);
    gl_Position = P * eyePosition;
    // Scale point size with distance; point sprites already face the camera.
    gl_PointSize = clamp(0.14 * viewportHeight * P[1][1]
                        / (2.0 * max(-eyePosition.z, 0.1)), 1.0, 32.0);
    particleColor = vertColor;
}
