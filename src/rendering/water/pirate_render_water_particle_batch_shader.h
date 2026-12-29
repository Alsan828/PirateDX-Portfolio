#pragma once

#include <regex>
#include <stdexcept>
#include <string>

// Transport the complete existing per-object constants without changing any
// original vertex/pixel calculations. The offline builder reads these same
// literals and performs the same checked substitutions for runtime cache keys.
namespace WaterParticleBatchShader
{
inline constexpr unsigned kCapacity = 64;
inline constexpr unsigned kConstantBufferSlot = 13;
inline constexpr const char* kFields = R"WATERBATCH(
    matrix world;
    matrix view;
    matrix projection;
    matrix lightViewProjection;
    float4 cameraPositionTime;
    float4 fogColor;
    float4 fogParams;
    float4 volumeFogParams;
    float4 fogSunDirection;
    float4 fogSunColorIntensity;
    float4 fogAmbientColor;
    float4 fogNoiseParams;
    float4 fogShadowParams;
    float4 fogPhysicalParams;
    float4 localLightPositionRadius;
    float4 localLightColorIntensity;
    float4 localLightParams;
    float4 sceneLightDirection;
    float4 sceneLightColorIntensity;
    float4 sceneLightingParams;
    float4 sceneMaterialParams;
    float4 sceneCloudShadowParams;
    float4 sceneWindParams;
    float4 sailAnimParams;
    float4 grassInteractionParams;
    float4 weatherResolveParams;
    float4 rainSurfaceParams;
    float4 rainDetailParams;
    float4 rainMotionParams;
)WATERBATCH";
inline constexpr const char* kInstanceMember = R"WATERBATCH(
    nointerpolation uint waterInstance : TEXCOORD15;
)WATERBATCH";
inline constexpr const char* kVertexWrapper = R"WATERBATCH(
VSOut VSWaterParticleBatch(VSIn input, uint instance : SV_InstanceID)
{
    LoadWaterBatchConstants(instance);
    VSOut output = VSMain(input);
    output.waterInstance = instance;
    return output;
}
)WATERBATCH";
inline constexpr const char* kPixelWrapper = R"WATERBATCH(
float4 PSWaterParticleBatch(PSIn input) : SV_TARGET
{
    LoadWaterBatchConstants(input.waterInstance);
    return PSMain(input);
}
)WATERBATCH";

inline std::string CompactDeclarations(std::string source)
{
    source = std::regex_replace(source, std::regex(R"(/\*[\s\S]*?\*/|//[^\r\n]*)"), "");
    source = std::regex_replace(source, std::regex(R"(\bfloat4x4\b)"), "matrix");
    return std::regex_replace(source, std::regex(R"(\s+)"), "");
}

inline std::string BuildWaterParticleBatchShader(const std::string& original, bool vertex)
{
    if (original.find("waterInstance") != std::string::npos ||
        original.find("LoadWaterBatchConstants") != std::string::npos)
        throw std::runtime_error("Water batch source already contains its reserved adapter.");
    const std::regex constants(R"(cbuffer\s+[A-Za-z_][A-Za-z0-9_]*\s*:\s*register\s*\(\s*b0\s*\)\s*\{([^}]+)\}\s*;)");
    std::smatch cb;
    if (!std::regex_search(original, cb, constants) ||
        std::regex_search(cb.suffix().str(), constants))
        throw std::runtime_error("Water batch source needs exactly one original b0.");
    std::string expected = CompactDeclarations(kFields);
    if (!vertex)
    {
        // The current scalar effect PS reads the unchanged 592-byte prefix.
        // Transport the full current 656-byte mesh row for VS and PS.
        const auto legacyEnd = expected.find("float4weatherResolveParams;");
        if (legacyEnd == std::string::npos) throw std::runtime_error("Missing water batch prefix.");
        expected.erase(legacyEnd);
    }
    if (CompactDeclarations(cb[1].str()) != expected)
        throw std::runtime_error("Water batch source constants changed from the original 656/592-byte layout.");

    std::string globals;
    std::string loads;
    const std::string fields = kFields;
    const std::regex field(R"((matrix|float4)\s+([A-Za-z_][A-Za-z0-9_]*)\s*;)");
    for (std::sregex_iterator i(fields.begin(), fields.end(), field), end; i != end; ++i)
    {
        globals += "static " + (*i)[1].str() + " " + (*i)[2].str() + ";\n";
        loads += "    " + (*i)[2].str() + " = item." + (*i)[2].str() + ";\n";
    }
    const std::string replacement = globals +
        "\nstruct WaterParticleBatchConstants\n{" + fields +
        "};\ncbuffer WaterParticleBatchBuffer : register(b" + std::to_string(kConstantBufferSlot) +
        ")\n{\n    WaterParticleBatchConstants waterBatchConstants[" + std::to_string(kCapacity) +
        "];\n};\nvoid LoadWaterBatchConstants(uint instance)\n{\n" +
        "    WaterParticleBatchConstants item = waterBatchConstants[instance];\n" + loads + "}\n";
    std::string source = original;
    source.replace(static_cast<size_t>(cb.position()), static_cast<size_t>(cb.length()), replacement);
    const std::regex output(vertex ? R"(struct\s+VSOut\s*\{([^}]+)\}\s*;)" :
        R"(struct\s+PSIn\s*\{([^}]+)\}\s*;)");
    std::smatch match;
    if (!std::regex_search(source, match, output) ||
        std::regex_search(match.suffix().str(), output) ||
        match[1].str().find("TEXCOORD15") != std::string::npos)
        throw std::runtime_error("Water batch source output/input struct changed.");
    source.insert(static_cast<size_t>(match.position(1) + match.length(1)), kInstanceMember);
    source += vertex ? kVertexWrapper : kPixelWrapper;
    return source;
}
} // namespace WaterParticleBatchShader
