#pragma once

// Included inside PiratePerformanceSuite. This variant changes visual wave
// geometry deliberately; only A/A and B/B stability can certify this comparison.
namespace Quiet
{
inline bool WaveShapeMode(){return Detail::request.variant=="wave_shape_v1";}
inline OceanWaveTuning::Settings WaveParameters(bool candidate)
{
    OceanWaveTuning::Settings value{};
    if(candidate) {
        value.enabled=true;value.alignedNormals=true;
        value.longAmplitude=1.18f;value.longScale=1.15f;value.midAmplitude=1.12f;
        value.groupContrast=1.18f;value.crossing=1.25f;value.directionality=.85f;
        value.crestTightness=1.20f;value.crestSharpness=1.18f;value.troughWidth=1.10f;
    }
    return value;
}
inline uint64_t WaveParameterHash(const OceanWaveTuning::Settings& value)
{
    uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& field){hash=CloudComparison::Hash(hash,&field,sizeof(field));};
    const uint8_t enabled=value.enabled?1:0,aligned=value.alignedNormals?1:0;
    add(enabled);add(aligned);
#define PIRATE_QUIET_WAVE_FLOAT(member) add(value.member)
    PIRATE_QUIET_WAVE_FLOAT(longAmplitude);PIRATE_QUIET_WAVE_FLOAT(midAmplitude);PIRATE_QUIET_WAVE_FLOAT(detailAmplitude);
    PIRATE_QUIET_WAVE_FLOAT(longScale);PIRATE_QUIET_WAVE_FLOAT(midScale);PIRATE_QUIET_WAVE_FLOAT(detailScale);
    PIRATE_QUIET_WAVE_FLOAT(groupContrast);PIRATE_QUIET_WAVE_FLOAT(groupScale);PIRATE_QUIET_WAVE_FLOAT(directionDegrees);
    PIRATE_QUIET_WAVE_FLOAT(directionality);PIRATE_QUIET_WAVE_FLOAT(crossing);PIRATE_QUIET_WAVE_FLOAT(crestTightness);
    PIRATE_QUIET_WAVE_FLOAT(crestSharpness);PIRATE_QUIET_WAVE_FLOAT(troughWidth);PIRATE_QUIET_WAVE_FLOAT(detailDecay);
    PIRATE_QUIET_WAVE_FLOAT(speed);PIRATE_QUIET_WAVE_FLOAT(transitionSeconds);PIRATE_QUIET_WAVE_FLOAT(macroNormalWeight);
#undef PIRATE_QUIET_WAVE_FLOAT
    const int32_t seed=value.seed,diagnostic=value.diagnostic;add(seed);add(diagnostic);
    const uint8_t smoothJoins=value.smoothCrestJoins?1:0;add(smoothJoins);
    const uint8_t roundLong=value.roundLongCrests?1:0;add(roundLong);
    const uint8_t roundTips=value.roundSeascapeTips?1:0;add(roundTips);
    const uint8_t longSwell=value.seascapeLongSwell?1:0;add(longSwell);
    add(value.longCrestStrength);
    return hash;
}
inline std::string WaveParameterJson(const OceanWaveTuning::Settings& value)
{
    std::ostringstream out;out.imbue(std::locale::classic());out<<std::setprecision(9);
    out<<"{\"enabled\":"<<(value.enabled?"true":"false")<<",\"alignedNormals\":"<<(value.alignedNormals?"true":"false");
#define PIRATE_QUIET_WAVE_JSON(member) out<<",\"" #member "\":"<<value.member
    PIRATE_QUIET_WAVE_JSON(longAmplitude);PIRATE_QUIET_WAVE_JSON(midAmplitude);PIRATE_QUIET_WAVE_JSON(detailAmplitude);
    PIRATE_QUIET_WAVE_JSON(longScale);PIRATE_QUIET_WAVE_JSON(midScale);PIRATE_QUIET_WAVE_JSON(detailScale);
    PIRATE_QUIET_WAVE_JSON(groupContrast);PIRATE_QUIET_WAVE_JSON(groupScale);PIRATE_QUIET_WAVE_JSON(directionDegrees);
    PIRATE_QUIET_WAVE_JSON(directionality);PIRATE_QUIET_WAVE_JSON(crossing);PIRATE_QUIET_WAVE_JSON(crestTightness);
    PIRATE_QUIET_WAVE_JSON(crestSharpness);PIRATE_QUIET_WAVE_JSON(troughWidth);PIRATE_QUIET_WAVE_JSON(detailDecay);
    PIRATE_QUIET_WAVE_JSON(speed);PIRATE_QUIET_WAVE_JSON(transitionSeconds);PIRATE_QUIET_WAVE_JSON(macroNormalWeight);
    PIRATE_QUIET_WAVE_JSON(seed);PIRATE_QUIET_WAVE_JSON(diagnostic);
    out<<",\"smoothCrestJoins\":"<<(value.smoothCrestJoins?"true":"false");
    out<<",\"roundLongCrests\":"<<(value.roundLongCrests?"true":"false");
    out<<",\"roundSeascapeTips\":"<<(value.roundSeascapeTips?"true":"false");
    out<<",\"seascapeLongSwell\":"<<(value.seascapeLongSwell?"true":"false");
    PIRATE_QUIET_WAVE_JSON(longCrestStrength);
#undef PIRATE_QUIET_WAVE_JSON
    out<<'}';return out.str();
}
inline std::array<OceanWaveTuning::Settings,4> legWaveParameters{};
inline std::array<uint64_t,4> legWaveHashes{};
inline std::vector<unsigned char> candidatePixels;
inline bool repeatVisualEqual=true;
struct CrestInputSettings
{
    bool particles=false,spray=false,spindrift=false;
    float density=0;
};
inline CrestInputSettings crestInputSettings{};
inline bool crestInputInitialized=false,crestInputEnabled=false;
inline float crestInputTime=0;
inline uint64_t crestInitialResets=0;
inline std::array<uint64_t,4> legCrestParticleHashes{},legCrestResetCounts{};
inline std::array<bool,4> legCrestObserved{},legCrestCanDraw{};
inline CrestInputSettings ReadCrestInputSettings()
{
    const auto& s=PirateGraphics::showcase;
    return {s.particles,s.oceanCrestSpray,s.oceanSpindrift,s.crestSprayDensity};
}
inline void CheckCrestInput(bool afterRender)
{
    const auto s=ReadCrestInputSettings();
    if(!std::isfinite(s.density)||s.particles!=crestInputSettings.particles||
       s.spray!=crestInputSettings.spray||s.spindrift!=crestInputSettings.spindrift||
       s.density!=crestInputSettings.density||g_game.timeSeconds!=crestInputTime||
       CrestSpray::resets!=crestInitialResets)
        throw std::runtime_error("Quiet frozen crest input settings, clock or reset count changed");
    if(!crestInputEnabled) {
        if(CrestSpray::CanDraw())throw std::runtime_error("Quiet disabled crest input still draws");
        return;
    }
    if(!CrestSpray::valid||CrestSpray::resetRequested||!CrestSpray::frameValid||
       CrestSpray::updatedSerial!=CrestSpray::serial||CrestSpray::previousTime!=crestInputTime||
       CrestSpray::current>=CrestSpray::particles.size()||
       !CrestSpray::particles[CrestSpray::current].resource||!CrestSpray::CanDraw()||
       (afterRender&&(CrestSpray::frame.step.x!=crestInputTime||CrestSpray::frame.step.y!=0)))
        throw std::runtime_error("Quiet crest input lacks a valid complete frozen particle frame");
}
inline void PreserveCrestBeforeWaveCommit()
{
    if(!crestInputInitialized) {
        crestInputSettings=ReadCrestInputSettings();
        crestInputEnabled=crestInputSettings.particles&&
            (crestInputSettings.spray||crestInputSettings.spindrift)&&crestInputSettings.density>0;
        crestInputTime=g_game.timeSeconds;crestInitialResets=CrestSpray::resets;
        crestInputInitialized=true;
    }
    CheckCrestInput(false);
    if(crestInputEnabled&&CrestSpray::waveGeometryRevision!=OceanWaveTuning::geometryRevision)
        throw std::runtime_error("Quiet crest particles do not belong to the pre-switch wave generation");
}
inline void ObserveCrestParticles(unsigned leg)
{
    CheckCrestInput(true);
    legCrestResetCounts[leg]=CrestSpray::resets;
    legCrestCanDraw[leg]=CrestSpray::CanDraw();
    if(crestInputEnabled) {
        auto* source=CrestSpray::particles[CrestSpray::current].resource.Get();
        D3D11_BUFFER_DESC desc{};source->GetDesc(&desc);
        if(desc.ByteWidth!=CrestSpray::ParticleCount*48u||desc.StructureByteStride!=48u)
            throw std::runtime_error("Quiet crest particle buffer differs from its complete 48-byte ABI");
        const UINT bytes=desc.ByteWidth;
        desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        desc.MiscFlags=0;desc.StructureByteStride=0;
        ComPtr<ID3D11Buffer> staging;
        ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,nullptr,&staging),"Quiet crest readback allocation failed");
        g_renderer.context->CopyResource(staging.Get(),source);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        ThrowIfFailed(g_renderer.context->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped),"Quiet crest readback failed");
        struct Unmap {ID3D11Buffer* buffer;~Unmap(){g_renderer.context->Unmap(buffer,0);}} unmap{staging.Get()};
        legCrestParticleHashes[leg]=CloudComparison::Hash(14695981039346656037ull,mapped.pData,bytes);
    }
    legCrestObserved[leg]=true;
}
inline bool CrestInputPreserved()
{
    if(!crestInputInitialized)return false;
    for(unsigned leg=0;leg<4;++leg) {
        if(!legCrestObserved[leg]||legCrestResetCounts[leg]!=crestInitialResets||
           legCrestCanDraw[leg]!=crestInputEnabled)return false;
        if(crestInputEnabled&&(legCrestParticleHashes[leg]==0||
           legCrestParticleHashes[leg]!=legCrestParticleHashes[0]))return false;
    }
    return true;
}
inline void WriteCrestInputReport(std::ostream& out,bool complete)
{
    out<<",\"crest_input_enabled\":"<<(crestInputEnabled?"true":"false")
       <<",\"crest_input_mode\":"<<Detail::Quote(crestInputEnabled?"frozen_particles":"disabled_by_settings")
       <<",\"crest_input_settings\":{\"particles\":"<<(crestInputSettings.particles?"true":"false")
       <<",\"spray\":"<<(crestInputSettings.spray?"true":"false")
       <<",\"spindrift\":"<<(crestInputSettings.spindrift?"true":"false")
       <<",\"density\":"<<std::setprecision(9)<<crestInputSettings.density<<"},\"leg_crest_particle_hashes\":[";
    for(unsigned leg=0;leg<4;++leg){if(leg)out<<',';
        if(crestInputEnabled&&legCrestObserved[leg])out<<Detail::Quote(std::to_string(legCrestParticleHashes[leg]));
        else out<<"null";}
    out<<"],\"leg_crest_reset_counts\":[";
    for(unsigned leg=0;leg<4;++leg){if(leg)out<<',';out<<legCrestResetCounts[leg];}
    out<<"],\"leg_crest_can_draw\":[";
    for(unsigned leg=0;leg<4;++leg){if(leg)out<<',';out<<(legCrestCanDraw[leg]?"true":"false");}
    out<<"],\"crest_input_preserved\":"<<(complete&&CrestInputPreserved()?"true":"false");
}
inline void ApplyWaveParameters(unsigned leg)
{
    PreserveCrestBeforeWaveCommit();
    OceanWaveTuning::settings=WaveParameters(leg>=2);
    OceanWaveTuning::Commit(g_game.timeSeconds,true);
    const auto frame=OceanWaveTuning::Resolve(g_game.timeSeconds);
    // Test-only ownership: the same warmed, frozen particles must reach both
    // wave variants. Production geometry-change reset logic is unchanged.
    if(crestInputEnabled)CrestSpray::waveGeometryRevision=frame.geometryRevision;
    legWaveParameters[leg]=frame.to.values;
    legWaveHashes[leg]=WaveParameterHash(frame.to.values);
    if(!OceanWaveTuning::Same(frame.to.values,WaveParameters(leg>=2)))
        throw std::runtime_error("Quiet wave leg did not apply its complete parameter manifest");
}
}
