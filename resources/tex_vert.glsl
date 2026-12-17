#version 330 core
layout(location = 0) in vec3 vertPos;
layout(location = 1) in vec3 vertNor;
layout(location = 2) in vec2 vertTex;

uniform mat4 P;
uniform mat4 V;
uniform mat4 M;
uniform vec3 lightPos;
uniform vec3 uvBoxScale = vec3(1.0);
uniform float uvTileSize = 0.0;

out vec2 vTexCoord;
out vec3 fragNor;
out vec3 lightDir;
out vec3 EPos;

void main()
{
    // Use the same view space as the untextured shader.
    vec4 position = V * M * vec4(vertPos, 1.0);
    EPos = position.xyz;
    // Transform normals for both the ground and scaled props.
    fragNor = transpose(inverse(mat3(V * M))) * vertNor;
    lightDir = (V * vec4(lightPos, 1.0)).xyz - EPos;
    vec2 uv = vertTex;
    if (uvTileSize > 0.0) {
        // Pick the two box dimensions tangent to whichever cube face normal points outward,
        // then tile UVs in world units so scaled buildings and roads don't stretch textures.
        vec3 n = abs(vertNor);
        vec2 faceSize = n.y > 0.5 ? uvBoxScale.xz : (n.x > 0.5 ? uvBoxScale.zy : uvBoxScale.xy);
        uv *= faceSize / uvTileSize;
    }
    vTexCoord = uv;
    gl_Position = P * position;
}
