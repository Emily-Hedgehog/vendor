#version 330 core
in vec2 uv;
uniform sampler2D apparition;
out vec4 color;

void main() {
    color = texture(apparition, uv);
    if (color.a < 0.004) discard;
}
