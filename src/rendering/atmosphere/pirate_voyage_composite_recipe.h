#pragma once

// Only the optional full-resolution atmosphere uses this recipe. The build tool reads these
// same before/after pairs when generating its source-based DXBC cache key.
namespace VoyageCompositeRecipe {
inline constexpr bool needsMetricMaterial=true;
struct Edit { const char* before; const char* after; };
inline constexpr std::array<Edit,5> edits{{
{R"TRACEOLD(cbuffer WorldCurvatureFrame : register(b8)
{
    float4 curvatureEyeEnabled;
    float4 curvatureRightProjectionX;
    float4 curvatureUpProjectionY;
)TRACEOLD",R"TRACENEW(cbuffer WorldCurvatureFrame : register(b8)
{
    float4 sourceCurvatureEyeEnabled;
    float4 curvatureRightProjectionX;
    float4 curvatureUpProjectionY;
)TRACENEW"},
{R"TRACEOLD(    matrix curvaturePreviousViewProjection;
};
bool WorldCurvatureEnabled() { return curvatureEyeEnabled.w > .5f; }
float2 WorldCurvatureWeatherUv(float2 unwrappedUv)
)TRACEOLD",R"TRACENEW(    matrix curvaturePreviousViewProjection;
};
#define curvatureEyeEnabled float4(sourceCurvatureEyeEnabled.xyz,1.f)

bool WorldCurvatureEnabled() { return curvatureEyeEnabled.w > .5f; }
float2 WorldCurvatureWeatherUv(float2 unwrappedUv)
)TRACENEW"},
{R"TRACEOLD(    float4 renderStepControls;
    float4 cloudLodDistanceControls;
    float4 cloudHighDistanceControls;
    float4 cloudDistanceLodControls;
    float4 marineUniformField;
    float4 marineUniformCloud;
};
#define cloudRegimeDebugParams float4(0.f, sourceCloudRegimeDebugParams.yzw)

)TRACEOLD",R"TRACENEW(    float4 renderStepControls;
    float4 cloudLodDistanceControls;
    float4 sourceCloudHighDistanceControls;
    float4 sourceCloudDistanceLodControls;
    float4 marineUniformField;
    float4 marineUniformCloud;
};
#define cloudDistanceLodControls float4(sourceCloudDistanceLodControls.xy,1.f,sourceCloudDistanceLodControls.w)

#define cloudHighDistanceControls float4(sourceCloudHighDistanceControls.xyz,asfloat(0x3eec983eu))

#define cloudRegimeDebugParams float4(0.f, sourceCloudRegimeDebugParams.yzw)

)TRACENEW"},
{R"TRACEOLD(cbuffer CloudMaterialConstants : register(b2)
{
    float4 cloudMaterialShape0;
    float4 cloudMaterialShape1;
    float4 cloudMaterialLighting;
    float4 cloudMaterialTint;
    float4 cloudMaterialStormTint;
)TRACEOLD",R"TRACENEW(cbuffer CloudMaterialConstants : register(b2)
{
    float4 sourceCloudMaterialShape0;
    float4 sourceCloudMaterialShape1;
    float4 sourceCloudMaterialLighting;
    float4 cloudMaterialTint;
    float4 cloudMaterialStormTint;
)TRACENEW"},
{R"TRACEOLD(    float4 sourceCloudVariant; // mode; unified height erosion, thin wisps, bottom occlusion
};
#define cloudVariant float4(-1.f, sourceCloudVariant.yzw)

)TRACEOLD",R"TRACENEW(    float4 sourceCloudVariant; // mode; unified height erosion, thin wisps, bottom occlusion
};
#define cloudMaterialLighting float4(1.f,1.f,1.f,1.f)

#define cloudMaterialShape1 float4(0.f,1.f,1.f,sourceCloudMaterialShape1.w)

#define cloudMaterialShape0 float4(0.f,1.f,1.f,1.f)

#define cloudVariant float4(-1.f, sourceCloudVariant.yzw)

)TRACENEW"},
}};
inline std::string Source(std::string source)
{
    for(const auto& edit:edits) {
        const size_t at=source.find(edit.before);
        if(at==std::string::npos || source.find(edit.before,at+1)!=std::string::npos)return {};
        source.replace(at,std::strlen(edit.before),edit.after);
    }
    return source;
}
}
