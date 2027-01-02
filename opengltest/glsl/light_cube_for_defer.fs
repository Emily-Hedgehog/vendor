#version 330 core

out vec4 FragColor;

in vec2 TexCoords;

uniform bool fog_open;

// ==========================================
// GBuffer
// ==========================================

uniform sampler2D gPosition;
uniform sampler2D gNormal;
uniform sampler2D gAlbedo;
uniform sampler2D gMaterial;
uniform sampler2D gEmissive;
uniform sampler2D gDepth;


// ==========================================
// Spot Light
// ==========================================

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


// ==========================================
// Point Light
// ==========================================

struct PointLight
{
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

#define NR_POINT_LIGHTS 4

uniform PointLight pointLights[NR_POINT_LIGHTS];

uniform samplerCube depthMap0;
uniform samplerCube depthMap1;
uniform samplerCube depthMap2;
uniform samplerCube depthMap3;

uniform float far_plane;


// ==========================================
// Camera / Lighting
// ==========================================

uniform vec3 camPos;

uniform vec3 lightIntensity;

uniform float amblightIntensity;


// Debug
uniform bool red_only;


// ==========================================
// Constants
// ==========================================

const float PI = 3.14159265359;


// ==========================================
// PBR Functions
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


float GeometrySchlickGGX(
    float NdotV,
    float roughness
)
{
    float r = roughness + 1.0;

    float k = (r * r) / 8.0;

    return NdotV / (NdotV * (1.0 - k) + k);
}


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


vec3 FresnelSchlick(
    float cosTheta,
    vec3 F0
)
{
    return F0 + (1.0 - F0) *
        pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}


// ==========================================
// PBR Direct Lighting
// ==========================================

// diffuseRadiance 和 specularRadiance 分开传入，
// 保留原来 PointLight 的 diffuse/specular 配置。

vec3 CalculatePBR(
    vec3 N,
    vec3 V,
    vec3 L,
    vec3 albedo,
    float metallic,
    float roughness,
    vec3 diffuseRadiance,
    vec3 specularRadiance
)
{
    vec3 H = normalize(V + L);

    vec3 F0 = vec3(0.04);
    F0 = mix(F0, albedo, metallic);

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

    vec3 specular =
        numerator / max(denominator, 0.001);

    vec3 kS = F;

    vec3 kD = vec3(1.0) - kS;
    kD *= 1.0 - metallic;

    vec3 diffuse =
        kD * albedo / PI;

    float NdotL = max(dot(N, L), 0.0);

    return (
        diffuse * diffuseRadiance +
        specular * specularRadiance
    ) * NdotL;
}


// ==========================================
// Point Shadow
// ==========================================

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

    float closestDepth = texture(
        depthMap,
        fragToLight
    ).r;

    closestDepth *= farPlane;

    float currentDepth = length(fragToLight);

    float bias = max(
        0.05 * (1.0 - dot(normal, lightDir)),
        0.005
    );

    return currentDepth - bias > closestDepth ? 1.0 : 0.0;
}


// ==========================================
// Main
// ==========================================

void main()
{
    // --------------------------------------
    // 1. Background Check
    // --------------------------------------

    float depth = texture(gDepth, TexCoords).r;

    // 没有几何体的像素直接丢弃
    if (depth >= 1.0)
        discard;


    // --------------------------------------
    // 2. Read GBuffer
    // --------------------------------------

    vec3 FragPos = texture(
        gPosition,
        TexCoords
    ).rgb;

    vec3 N = normalize(texture(
        gNormal,
        TexCoords
    ).rgb);

    vec3 albedo = texture(
        gAlbedo,
        TexCoords
    ).rgb;

    vec3 material = texture(
        gMaterial,
        TexCoords
    ).rgb;

    vec3 emissive = texture(
        gEmissive,
        TexCoords
    ).rgb;


    float metallic = material.r;
    float roughness = material.g;
    float ao = material.b;


    // --------------------------------------
    // 3. View Direction
    // --------------------------------------

    vec3 V = normalize(camPos - FragPos);


    // --------------------------------------
    // 4. Spot Light
    // --------------------------------------

    vec3 Lo = vec3(0.0);

    if (spotLightEnabled)
    {
        vec3 L = spotLight.position - FragPos;

        float distance = length(L);

        L = normalize(L);

        vec3 spotDir = normalize(spotLight.direction);

        float theta = dot(-L, spotDir);

        float epsilon =
            spotLight.cutOff - spotLight.outerCutOff;

        float intensity = clamp(
            (theta - spotLight.outerCutOff) /
            max(epsilon, 0.000001),
            0.0,
            1.0
        );

        float attenuation = 1.0 /
        (
            spotLight.constant +
            spotLight.linear * distance +
            spotLight.quadratic * distance * distance
        );

        vec3 radiance =
            lightIntensity * attenuation * intensity;

        Lo += CalculatePBR(
            N,
            V,
            L,
            albedo,
            metallic,
            roughness,
            radiance,
            radiance
        );
    }


    // --------------------------------------
    // 5. Point Lights
    // --------------------------------------

    for (int i = 0; i < NR_POINT_LIGHTS; i++)
    {
        if (!pointLights[i].is_open)
            continue;

        float pointDistance = length(
            pointLights[i].position - FragPos
        );

        float denominator =
            pointLights[i].constant +
            pointLights[i].linear * pointDistance +
            pointLights[i].quadratic *
            pointDistance * pointDistance;

        if (denominator <= 0.000001)
            continue;

        vec3 pointL = normalize(
            pointLights[i].position - FragPos
        );

        float attenuation = 1.0 / denominator;

        vec3 pointDiffuseRadiance =
            pointLights[i].diffuse *
            attenuation *
            pointLights[i].intensity;

        vec3 pointSpecularRadiance =
            pointLights[i].specular *
            attenuation *
            pointLights[i].intensity;


        // ----------------------------------
        // Point Shadow
        // ----------------------------------

        float pointShadow = 0.0;

        if (i == 0)
        {
            pointShadow = ShadowCalculation(
                FragPos,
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
                FragPos,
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
                FragPos,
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
                FragPos,
                pointLights[i].position,
                depthMap3,
                far_plane,
                N,
                pointL
            );
        }


        // ----------------------------------
        // Point PBR
        // ----------------------------------

        vec3 pointLo = CalculatePBR(
            N,
            V,
            pointL,
            albedo,
            metallic,
            roughness,
            pointDiffuseRadiance,
            pointSpecularRadiance
        );

        Lo += pointLo * (1.0 - pointShadow);
    }


    // --------------------------------------
    // 6. Ambient
    // --------------------------------------

    vec3 ambient =
        vec3(amblightIntensity) * albedo * ao;


    // --------------------------------------
    // 7. Combine
    // --------------------------------------

    vec3 color = ambient + Lo + emissive;


    // --------------------------------------
    // 8. Output HDR Linear Color
    // --------------------------------------

    if (red_only)
    {
        FragColor = vec4(color.r, 0.0, 0.0, 1.0);
    }
    else
    {
        FragColor = vec4(color, 1.0);
    }

    if (fog_open)
    {
        float fogEnd = 10.0;
        vec3 fogColor = vec3(0.1,0.1,0.1);
        float fogStart = 2.0;
        float dist = length(camPos - FragPos);
        float fogfactor = clamp((fogEnd - dist) / (fogEnd - fogStart),0.0,1.0);

        FragColor = vec4(mix(fogColor,FragColor.rgb,fogfactor),FragColor.a);
    }

}