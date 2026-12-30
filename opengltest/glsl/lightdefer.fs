#version 330 core

in VS_OUT
{
    vec3 FragPos;
    vec3 Normal;
    mat3 TBN;
    vec2 TexCoords[4];
} fs_in;


// GBuffer Outputs

layout (location = 0) out vec3 gPosition;
layout (location = 1) out vec3 gNormal;
layout (location = 2) out vec3 gAlbedo;
layout (location = 3) out vec3 gMaterial;
layout (location = 4) out vec3 gEmissive;


// Material Factors

uniform vec4 baseColorFactor;

uniform float metallicFactor;
uniform float roughnessFactor;

uniform vec3 emissiveFactor;


// Textures

uniform sampler2D baseColorMap;
uniform sampler2D metallicRoughnessMap;
uniform sampler2D normalMap;
uniform sampler2D aoMap;
uniform sampler2D emissiveMap;


// Texture Switches

uniform bool hasBaseColorMap;
uniform bool hasMetallicRoughnessMap;
uniform bool hasNormalMap;
uniform bool hasAOMap;
uniform bool hasEmissiveMap;


// UV Indices

uniform int baseColorUV;
uniform int metallicRoughnessUV;
uniform int normalUV;
uniform int aoUV;
uniform int emissiveUV;


vec2 getUV(int index)
{
    if (index == 1)
        return fs_in.TexCoords[1];

    if (index == 2)
        return fs_in.TexCoords[2];

    if (index == 3)
        return fs_in.TexCoords[3];

    return fs_in.TexCoords[0];
}


// Main

void main()
{

    vec4 baseColor = baseColorFactor;

    if (hasBaseColorMap)
    {
        baseColor *= texture(
            baseColorMap,
            getUV(baseColorUV)
        );
    }

    float metallic = metallicFactor;
    float roughness = roughnessFactor;

    if (hasMetallicRoughnessMap)
    {
        vec4 mr = texture(
            metallicRoughnessMap,
            getUV(metallicRoughnessUV)
        );

        roughness *= mr.g;
        metallic *= mr.b;
    }

    metallic = clamp(metallic, 0.0, 1.0);
    roughness = clamp(roughness, 0.045, 1.0);


    vec3 N = normalize(fs_in.Normal);

    if (hasNormalMap)
    {
        vec3 normalSample = texture(
            normalMap,
            getUV(normalUV)
        ).rgb;

        normalSample = normalSample * 2.0 - 1.0;

        // 切线空间变换到世界空间
        N = normalize(fs_in.TBN * normalSample);
    }


    float ao = 1.0;

    if (hasAOMap)
    {
        ao = texture(
            aoMap,
            getUV(aoUV)
        ).r;
    }


    vec3 emissive = emissiveFactor;

    if (hasEmissiveMap)
    {
        emissive *= texture(
            emissiveMap,
            getUV(emissiveUV)
        ).rgb;
    }

    //Write GBuffer
    gPosition = fs_in.FragPos;

    gNormal = N;

    gAlbedo = baseColor.rgb;

    gMaterial = vec3(
        metallic,
        roughness,
        ao
    );

    gEmissive = emissive;
}