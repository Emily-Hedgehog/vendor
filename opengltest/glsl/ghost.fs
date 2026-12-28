#version 330 core
in vec2 coord;
uniform sampler2D ghost;
out vec4 FragColor;

void main()
{    
    vec4 color = texture(ghost, coord);
    if (color.a < 0.1)
        discard;

    FragColor = color;
}

