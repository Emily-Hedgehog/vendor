#version 330 core

out vec4 FragColor;

uniform sampler2D screenTexture;

void main()
{
    // 读取屏幕正中心的像素
    vec3 centerColor = texelFetch(
        screenTexture,
        textureSize(screenTexture, 0) / 2,
        0
    ).rgb;

    // 颜色取反
    vec3 crosshairColor = vec3(1.0) - centerColor;

    FragColor = vec4(crosshairColor, 1.0);
}