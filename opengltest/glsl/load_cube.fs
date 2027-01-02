#version 330 core

out vec4 FragColor;

in VS_OUT
{
    vec3 FragPos;
    vec3 Normal;
    mat3 TBN;
    vec2 TexCoords[4];
} fs_in;


struct SpotLight
{
    vec3 position;
    vec3 direction;

    float constant;
    float linear;
    float quadratic;

    float cutOff;
    float outerCutOff;
};

uniform SpotLight spotLight;
uniform bool spotLightEnabled;

uniform bool fog_open;
// ==========================================
// Material factors
// ==========================================

uniform vec4 baseColorFactor;

uniform float metallicFactor;
uniform float roughnessFactor;

uniform vec3 emissiveFactor;


// ==========================================
// Textures
// ==========================================

uniform sampler2D baseColorMap;
uniform sampler2D metallicRoughnessMap;
uniform sampler2D normalMap;
uniform sampler2D aoMap;
uniform sampler2D emissiveMap;


// ==========================================
// Texture switches
// ==========================================

uniform bool hasBaseColorMap;
uniform bool hasMetallicRoughnessMap;
uniform bool hasNormalMap;
uniform bool hasAOMap;
uniform bool hasEmissiveMap;


// ==========================================
// UV indices
// ==========================================

uniform int baseColorUV;
uniform int metallicRoughnessUV;
uniform int normalUV;
uniform int aoUV;
uniform int emissiveUV;


// ==========================================
// Camera and lighting
// ==========================================

uniform vec3 camPos;

struct PointLight {
    vec3 position;

    float constant;
    float linear;
    float quadratic;

    vec3 ambient;
    vec3 diffuse;
    vec3 specular;

    float intensity;
    bool is_open;
};  
uniform float far_plane;

#define NR_POINT_LIGHTS 4
uniform PointLight pointLights[NR_POINT_LIGHTS];
uniform samplerCube depthMap0;
uniform samplerCube depthMap1;
uniform samplerCube depthMap2;
uniform samplerCube depthMap3;

// RGB radiant intensity, or a consistent
// relative intensity in your renderer.
uniform vec3 lightIntensity;
uniform float amblightIntensity;

//COntroller
uniform bool red_only;

// ==========================================
// Constants
// ==========================================

const float PI = 3.14159265359;


//
// uniform int alphaMode;
// uniform float alphaCutoff;

// ==========================================
// UV selection
// ==========================================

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


float ShadowCalculation(
    vec3 fragPos,
    vec3 lightPos,
    samplerCube depthMap,
    float farPlane,
    vec3 normal,
    vec3 lightDir
)
{
     vec3 fragToLight = fragPos - lightPos;
    float closestDepth = texture(depthMap, fragToLight).r;
    closestDepth *= farPlane;

    float currentDepth = length(fragToLight);
    float bias = max(0.05 * (1.0 - dot(normal, lightDir)), 0.005);
    float shadow = currentDepth - bias > closestDepth ? 1.0 : 0.0;

    return shadow;
}

// ==========================================
// Normal Distribution Function
// GGX / Trowbridge-Reitz
// ==========================================

float DistributionGGX(
    vec3 N,
    vec3 H,
    float roughness
)
{
    float a = roughness * roughness;
    float a2 = a * a;

    float NdotH = max(dot(N, H), 0.0);

    float NdotH2 = NdotH * NdotH;

    float denominator =
        NdotH2 * (a2 - 1.0) + 1.0;

    denominator = PI * denominator * denominator;

    return a2 / max(denominator, 0.000001);
}


// ==========================================
// Geometry Function
// Schlick-GGX
// ==========================================

float GeometrySchlickGGX(
    float NdotV,
    float roughness
)
{
    float r = roughness + 1.0;

    float k = (r * r) / 8.0;

    return NdotV / (NdotV * (1.0 - k) + k);
}


// ==========================================
// Smith Geometry
// ==========================================

float GeometrySmith(
    vec3 N,
    vec3 V,
    vec3 L,
    float roughness
)
{
    float NdotV = max(dot(N, V), 0.0);
    float NdotL = max(dot(N, L), 0.0);

    float ggx1 = GeometrySchlickGGX(NdotV, roughness);
    float ggx2 = GeometrySchlickGGX(NdotL, roughness);

    return ggx1 * ggx2;
}


// ==========================================
// Fresnel
// Schlick approximation
// ==========================================

vec3 FresnelSchlick(
    float cosTheta,
    vec3 F0
)
{
    return F0 + (1.0 - F0) *
        pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}


// ==========================================
// Main
// ==========================================

void main()
{
    // --------------------------------------
    // 1. Base Color
    // --------------------------------------

    vec4 baseColor = baseColorFactor;

    if (hasBaseColorMap)
    {
        baseColor *= texture(
            baseColorMap,
            getUV(baseColorUV)
        );
    }


    // --------------------------------------
    // 2. Metallic / Roughness
    // --------------------------------------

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

    // 避免完全为 0 导致微表面计算不稳定
    roughness = clamp(roughness, 0.045, 1.0);


    // --------------------------------------
    // 3. Normal
    // --------------------------------------

    vec3 N = normalize(fs_in.Normal);

    if (hasNormalMap)
    {
        vec3 normalSample = texture(
            normalMap,
            getUV(normalUV)
        ).rgb;

        normalSample = normalSample * 2.0 - 1.0;

        N = normalize(fs_in.TBN * normalSample);
    }

    // --------------------------------------
    // 4. AO
    // --------------------------------------

    float ao = 1.0;

    if (hasAOMap)
    {
        ao = texture(
            aoMap,
            getUV(aoUV)
        ).r;
    }

    
    // --------------------------------------
    // 5. Emissive
    // --------------------------------------

    vec3 emissive = emissiveFactor;

    if (hasEmissiveMap)
    {
        emissive *= texture(
            emissiveMap,
            getUV(emissiveUV)
        ).rgb;
    }


    // --------------------------------------
    // 6. View direction
    // --------------------------------------

    vec3 V = normalize(camPos - fs_in.FragPos);


    // --------------------------------------
    // 7. Spot light
    // --------------------------------------

    vec3 L = spotLight.position - fs_in.FragPos;

    float distance = length(L);

    L = normalize(L);

    // 聚光灯方向
    vec3 spotDir = normalize(spotLight.direction);

    // 计算片段与聚光灯方向之间的夹角余弦
    float theta = dot(-L, spotDir);

    // 内外锥之间的平滑衰减
    float epsilon =
        spotLight.cutOff - spotLight.outerCutOff;

    float intensity = clamp(
        (theta - spotLight.outerCutOff) / epsilon,
        0.0,
        1.0
    );

    // 距离衰减
    float attenuation = 1.0 /
        (
            spotLight.constant +
            spotLight.linear * distance +
            spotLight.quadratic * distance * distance
        );

    vec3 radiance = vec3(0.0);

    if (spotLightEnabled)
    {
        radiance =
            lightIntensity * attenuation * intensity;
    }

    vec3 H = normalize(V + L);



    // --------------------------------------
    // 8. Cook-Torrance BRDF
    // --------------------------------------

    vec3 F0 = vec3(0.04);

    F0 = mix(F0, baseColor.rgb, metallic);

    vec3 F = FresnelSchlick(
        max(dot(H, V), 0.0),
        F0
    );

    float D = DistributionGGX(
        N,
        H,
        roughness
    );

    float G = GeometrySmith(
        N,
        V,
        L,
        roughness
    );

    vec3 numerator = D * G * F;

    float denominator =
        4.0 *
        max(dot(N, V), 0.0) *
        max(dot(N, L), 0.0);

    vec3 specular = numerator / max(denominator, 0.001);


    // --------------------------------------
    // 9. Diffuse
    // --------------------------------------

    vec3 kS = F;

    vec3 kD = vec3(1.0) - kS;

    kD *= 1.0 - metallic;

    vec3 diffuse =
        kD * baseColor.rgb / PI;


    // --------------------------------------
    // 10. Outgoing radiance
    // --------------------------------------

    float NdotL = max(dot(N, L), 0.0);

    vec3 Lo =
    (diffuse + specular) *
    radiance *
    NdotL;

    for (int i = 0; i < NR_POINT_LIGHTS; i++)
    {
        if (!pointLights[i].is_open)continue;

        float pointDistance =
            length(pointLights[i].position - fs_in.FragPos);

        float pointDenominator =
            pointLights[i].constant +
            pointLights[i].linear * pointDistance +
            pointLights[i].quadratic *
            pointDistance * pointDistance;

        if (pointDenominator > 0.000001)
        {
            vec3 pointL = normalize(
                pointLights[i].position - fs_in.FragPos
            );

            float pointAttenuation =
                1.0 / pointDenominator;

            vec3 pointH = normalize(V + pointL);

            vec3 pointF = FresnelSchlick(
                max(dot(pointH, V), 0.0),
                F0
            );

            float pointD = DistributionGGX(
                N,
                pointH,
                roughness
            );

            float pointG = GeometrySmith(
                N,
                V,
                pointL,
                roughness
            );

            vec3 pointNumerator = pointD * pointG * pointF;

            float pointBRDFDenominator =
                4.0 *
                max(dot(N, V), 0.0) *
                max(dot(N, pointL), 0.0);

            vec3 pointSpecular =
                pointNumerator /
                max(pointBRDFDenominator, 0.001);

            vec3 pointKS = pointF;
            vec3 pointKD = (vec3(1.0) - pointKS) *
                (1.0 - metallic);

            vec3 pointDiffuse =
                pointKD * baseColor.rgb / PI;

            float pointNdotL = max(dot(N, pointL), 0.0);
            float pointShadow = 0.0;
            if (i == 0)
            {
                pointShadow = ShadowCalculation(
                    fs_in.FragPos,
                    pointLights[i].position,
                    depthMap0,
                    far_plane,
                    N,
                    pointL
                );
            }
            else if (i == 1)
            {
                pointShadow = ShadowCalculation(
                    fs_in.FragPos,
                    pointLights[i].position,
                    depthMap1,
                    far_plane,
                    N,
                    pointL
                );
            }
            else if (i == 2)
            {
                pointShadow = ShadowCalculation(
                    fs_in.FragPos,
                    pointLights[i].position,
                    depthMap2,
                    far_plane,
                    N,
                    pointL
                );
            }
            else if (i == 3)
            {
                pointShadow = ShadowCalculation(
                    fs_in.FragPos,
                    pointLights[i].position,
                    depthMap3,
                    far_plane,
                    N,
                    pointL
                );
            }

            Lo +=
                (
                    pointDiffuse *
                    pointLights[i].diffuse +
                    pointSpecular *
                    pointLights[i].specular
                ) *
                pointAttenuation *
                pointNdotL *
                pointLights[i].intensity *
                (1.0 - pointShadow);
        }
    }


    // --------------------------------------
    // 11. Ambient approximation
    // --------------------------------------

    // 第一版仅用简单环境光近似。
    // 后续会由 IBL 替代。
    vec3 ambient =
        vec3(amblightIntensity) * baseColor.rgb * ao;


    // --------------------------------------
    // 12. Combine
    // --------------------------------------

    vec3 color = ambient + Lo + emissive;


    // --------------------------------------
    // 13. Tone mapping
    // --------------------------------------

    // Reinhard tone mapping
    color = color / (color + vec3(1.0));

    // Linear -> sRGB
    color = pow(color, vec3(1.0 / 1.8));

    if(red_only)
    {
        FragColor = vec4(color.x,0.0,0.0,1.0);
    }
    else 
        FragColor = vec4(color,baseColor.a);

    if (fog_open)
    {
        float fogEnd = 10.0;
        vec3 fogColor = vec3(0.1,0.1,0.1);
        float fogStart = 2.0;
        float dist = length(camPos - fs_in.FragPos);
        float fogfactor = clamp((fogEnd - dist) / (fogEnd - fogStart),0.0,1.0);

        FragColor = vec4(mix(fogColor,FragColor.rgb,fogfactor),FragColor.a);
    }

}