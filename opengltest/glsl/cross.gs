#version 330 core

layout(points) in;
layout(line_strip, max_vertices = 4) out;

void main()
{
    float halfWidth  = 16.0 / 2000.0;
    float halfHeight = 16.0 / 1200.0;

    // 水平线
    gl_Position = vec4(-halfWidth, 0.0, 0.0, 1.0);
    EmitVertex();

    gl_Position = vec4(halfWidth, 0.0, 0.0, 1.0);
    EmitVertex();

    EndPrimitive();

    // 垂直线
    gl_Position = vec4(0.0, -halfHeight, 0.0, 1.0);
    EmitVertex();

    gl_Position = vec4(0.0, halfHeight, 0.0, 1.0);
    EmitVertex();

    EndPrimitive();
}