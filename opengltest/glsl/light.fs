#version 330 core
in vec4 FragPos;

uniform vec3 lightPos;
uniform float far_plane;

void main()
{
    //以光源到每一片元的直线距离为Z-buffer
    float distance = length(lightPos.xyz - FragPos.xyz);
    gl_FragDepth = distance / far_plane;
}