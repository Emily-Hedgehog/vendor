#version 330 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec3 aTangent;
layout (location = 3) in vec3 aBitangent;

layout (location = 4) in vec2 aUV0;
layout (location = 5) in vec2 aUV1;
layout (location = 6) in vec2 aUV2;
layout (location = 7) in vec2 aUV3;

out VS_OUT
{
    vec3 FragPos;
    vec3 Normal;
    mat3 TBN;
    vec2 TexCoords[4];
} vs_out;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    vec4 worldPos = model * vec4(aPos, 1.0);

    vs_out.FragPos = worldPos.xyz;

    // 法线矩阵
    mat3 normalMatrix = transpose(inverse(mat3(model)));

    vec3 N = normalize(normalMatrix * aNormal);

    // 切线变换
    vec3 T = normalize(mat3(model) * aTangent);

    // 正交化
    T = normalize(T - dot(T, N) * N);

    vec3 B = cross(N, T);

    // 保留原模型的切线空间方向
    if (dot(B, mat3(model) * aBitangent) < 0.0)
        B = -B;

    vs_out.Normal = N;
    vs_out.TBN = mat3(T, B, N);

    vs_out.TexCoords[0] = aUV0;
    vs_out.TexCoords[1] = aUV1;
    vs_out.TexCoords[2] = aUV2;
    vs_out.TexCoords[3] = aUV3;

    gl_Position = projection * view * worldPos;
}