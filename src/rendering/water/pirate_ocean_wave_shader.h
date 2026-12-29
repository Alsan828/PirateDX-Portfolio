#pragma once

// Canonical wave endpoint support shared by runtime and offline shader assembly.
inline constexpr const char* kOceanWaveTuningShader=R"WAVETUNE(
// Endpoint 0 is the previous complete wave field; endpoint 1 is the target.
// Only phase coordinates change. Coast queries, LOD distances and the physical
// world datum always retain the unmodified world-space parameter coordinate.
float4 WaveTuneBandsFor(int endpoint)
{return endpoint == 0 ? waveTunePreviousBands : waveTuneBands;}
float4 WaveTuneScalesFor(int endpoint)
{return endpoint == 0 ? waveTunePreviousScales : waveTuneScales;}
float4 WaveTuneGroupsFor(int endpoint)
{return endpoint == 0 ? waveTunePreviousGroups : waveTuneGroups;}
float4 WaveTuneShapeFor(int endpoint)
{return endpoint == 0 ? waveTunePreviousShape : waveTuneShape;}
float4 WaveTuneOpticsFor(int endpoint)
{return endpoint == 0 ? waveTunePreviousOptics : waveTuneOptics;}
float4 WaveTuneSeedFor(int endpoint)
{return endpoint == 0 ? waveTunePreviousSeed : waveTuneSeed;}
float WaveTuneBlend(float realTime)
{
    if (waveTuneTransition.z > 0.0f) {
        float t=saturate((realTime - waveTuneTransition.y) / waveTuneTransition.z);
        return t*t*(3.0f-2.0f*t);
    }
    return saturate(waveTuneTransition.x);
}
float4 WaveTuneLerp4(float4 a,float4 b,float t)
{return float4(lerp(a.x,b.x,t),lerp(a.y,b.y,t),lerp(a.z,b.z,t),lerp(a.w,b.w,t));}
bool WaveTuneGeometryActive(int endpoint)
{
    float4 bands=WaveTuneBandsFor(endpoint),scales=WaveTuneScalesFor(endpoint);
    float4 groups=WaveTuneGroupsFor(endpoint),shape=WaveTuneShapeFor(endpoint);
    float4 optics=WaveTuneOpticsFor(endpoint),seed=WaveTuneSeedFor(endpoint);
    return bands.w > 0.5f && (bands.x!=1.0f || bands.y!=1.0f || bands.z!=1.0f ||
        scales.x!=1.0f || scales.y!=1.0f || scales.z!=1.0f ||
        scales.w!=cameraPositionTime.w || seed.y!=1.0f || seed.x!=0.0f ||
        groups.x!=1.0f || groups.y!=1.0f || groups.z!=0.0f || groups.w!=1.0f ||
        shape.x!=1.0f || shape.y!=1.0f || shape.z!=1.0f || shape.w!=0.24f || optics.z!=1.0f);
}
float WaveTunePhaseTime(float realTime,int endpoint)
{
    if (WaveTuneBandsFor(endpoint).w <= 0.5f) return realTime;
    float4 scales=WaveTuneScalesFor(endpoint),seed=WaveTuneSeedFor(endpoint);
    if (scales.w==cameraPositionTime.w && seed.y==1.0f) return realTime;
    return scales.w+(realTime-cameraPositionTime.w)*seed.y;
}
float2 WaveTuneRotate(float2 direction,int endpoint)
{
    if (WaveTuneBandsFor(endpoint).w <= 0.5f) return direction;
    float angle=WaveTuneGroupsFor(endpoint).z;
    if (angle==0.0f) return direction;
    return float2(direction.x*cos(angle)+direction.y*sin(angle),
        direction.y*cos(angle)-direction.x*sin(angle));
}
float WaveTuneBandValue(float wavelength,float3 values)
{
    if(values.x==1.0f && values.y==1.0f && values.z==1.0f) return 1.0f;
    float longWeight=smoothstep(12.0f,28.0f,wavelength);
    float fineWeight=1.0f-smoothstep(5.0f,10.0f,wavelength);
    float middleWeight=1.0f-longWeight-fineWeight;
    return values.x*longWeight+values.y*middleWeight+values.z*fineWeight;
}
float WaveTuneAmplitude(float wavelength,int endpoint)
{
    float4 bands=WaveTuneBandsFor(endpoint);
    if(bands.w<=0.5f) return 1.0f;
    return WaveTuneBandValue(wavelength,float3(bands.x,bands.y,bands.z));
}
float WaveTuneWavelength(float wavelength,int endpoint)
{
    if(WaveTuneBandsFor(endpoint).w<=0.5f) return wavelength;
    float4 scales=WaveTuneScalesFor(endpoint);
    return wavelength*WaveTuneBandValue(wavelength,float3(scales.x,scales.y,scales.z));
}
float WaveTuneSeedPhase(int index,int endpoint)
{
    if(WaveTuneBandsFor(endpoint).w<=0.5f) return 0.0f;
    float seed=WaveTuneSeedFor(endpoint).x;
    if(seed==0.0f) return 0.0f;
    return (frac(seed*0.61803399f+float(index)*0.41421356f)-0.5f)*6.28318531f;
}
float2 WaveTuneSeedDomain(float2 worldXZ,int endpoint)
{
    if(WaveTuneBandsFor(endpoint).w<=0.5f) return worldXZ;
    float seed=WaveTuneSeedFor(endpoint).x;
    if(seed==0.0f) return worldXZ;
    return worldXZ+float2(frac(seed*0.61803399f),frac(seed*0.41421356f))*640.0f;
}
// A conservative all-component carrier bound, not a claim of a proof for every
// coastline gradient. CPU contact inversion still validates its actual residual.
// One uniform scale avoids introducing a spatially varying limiter into d(q).
float WaveTuneHorizontalSafety(int endpoint)
{
    if(!WaveTuneGeometryActive(endpoint)) return 1.0f;
    float4 b=WaveTuneBandsFor(endpoint),sc=WaveTuneScalesFor(endpoint);
    float4 g=WaveTuneGroupsFor(endpoint),sh=WaveTuneShapeFor(endpoint);
    // Phase clocks, seed, a rigid direction offset and vertical-only sculpting
    // do not strengthen d(q). They must not silently change horizontal chop.
    if(b.x==1.0f && b.y==1.0f && b.z==1.0f &&
       sc.x==1.0f && sc.y==1.0f && sc.z==1.0f &&
       g.x==1.0f && g.y==1.0f && g.w==1.0f &&
       WaveTuneOpticsFor(endpoint).z==1.0f && sh.x==1.0f) return 1.0f;
    float tightness=WaveTuneShapeFor(endpoint).x;
    float groupScale=max(WaveTuneGroupsFor(endpoint).y,0.5f);
    float gradientBound=0.0f;
    [unroll] for(int i=0;i<4;++i)
    {
        float originalWavelength=max(gerstnerWaveData0[i].z,0.1f);
        float wavelength=WaveTuneWavelength(originalWavelength,endpoint);
        float amplitude=abs(gerstnerWaveData0[i].w)*WaveTuneAmplitude(originalWavelength,endpoint);
        float chop=min(gerstnerWaveData1[i].y*1.24f,0.92f)*tightness;
        gradientBound+=amplitude*chop*(1.40f*6.28318531f/max(wavelength,0.1f)+
            0.20f/groupScale+0.45f);
    }
    return min(1.0f,0.58f/max(gradientBound,0.0001f));
}

// Optional evolving-motion candidate. Rates hold (multiplier - 1) for fine,
// middle and long octaves plus a morph rate; offsets keep every band phase
// continuous across edits. Exact zeros return the original clock.
float WaveMotionBandShift(int octave,float realTime)
{
    float rate=octave==0?waveMotionRate.z:(octave==1?waveMotionRate.y:waveMotionRate.x);
    float offset=octave==0?waveMotionOffset.z:(octave==1?waveMotionOffset.y:waveMotionOffset.x);
    if(rate==0.0f && offset==0.0f) return 0.0f;
    return rate*realTime+offset;
}
float WaveMotionMorphPhase(float realTime)
{
    if(waveMotionRate.w==0.0f && waveMotionOffset.w==0.0f) return 0.0f;
    return waveMotionRate.w*realTime+waveMotionOffset.w;
}

// Two energy peaks. Each bin is split into two travelling directions.
float4 OceanSpectrumBandShader(int index)
{
    if(index==0) return float4(41.7f,0.066f,3.81f,0.62f);
    if(index==1) return float4(33.4f,0.09f,1.31f,0.65f);
    if(index==2) return float4(26.3f,0.073f,5.13f,0.59f);
    if(index==3) return float4(19.6f,0.043f,2.54f,0.52f);
    if(index==4) return float4(12.7f,0.04f,4.66f,0.51f);
    if(index==5) return float4(9.15f,0.059f,0.32f,0.53f);
    if(index==6) return float4(7.42f,0.049f,2.84f,0.49f);
    if(index==7) return float4(5.77f,0.033f,5.68f,0.43f);
    if(index==8) return float4(4.67f,0.023f,1.23f,0.38f);
    if(index==9) return float4(3.63f,0.015f,4.4f,0.33f);
    if(index==10) return float4(2.86f,0.011f,2.51f,0.3f);
    if(index==11) return float4(2.19f,0.008f,0.17f,0.25f);
    return float4(10.0f,0.02f,0.0f,0.4f);
}
)WAVETUNE";
