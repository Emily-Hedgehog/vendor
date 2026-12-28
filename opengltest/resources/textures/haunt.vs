#version 330 core
layout(location=1) in vec2 texCoord;
uniform mat4 model;
uniform mat4 viewProjection;
uniform float aspect;
out vec2 uv;

void main() {
    uv = texCoord;
    vec3 local = vec3((uv - 0.5) * vec2(1.8 * aspect, 1.8), 0.0);
    gl_Position = viewProjection * model * vec4(local, 1.0);
}
