#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace OceanQuery
{
struct float2
{
    float x=0,y=0;
    float2()=default;
    explicit float2(float v):x(v),y(v){}
    float2(float a,float b):x(a),y(b){}
    float2& operator+=(float v){x+=v;y+=v;return *this;}
};
struct float3
{
    float x=0,y=0,z=0;
    float3()=default;
    explicit float3(float v):x(v),y(v),z(v){}
    float3(float a,float b,float c):x(a),y(b),z(c){}
};
struct float4
{
    float x=0,y=0,z=0,w=0;
    float4()=default;
    float4(float a,float b,float c,float d):x(a),y(b),z(c),w(d){}
    float2 xy()const{return {x,y};}
    float2 xz()const{return {x,z};}
    float2 yz()const{return {y,z};}
    float2 zw()const{return {z,w};}
};
inline float2 operator+(float2 a,float2 b){return {a.x+b.x,a.y+b.y};}
inline float2 operator-(float2 a,float2 b){return {a.x-b.x,a.y-b.y};}
inline float2 operator*(float2 a,float2 b){return {a.x*b.x,a.y*b.y};}
inline float2 operator*(float2 a,float b){return {a.x*b,a.y*b};}
inline float2 operator*(float a,float2 b){return b*a;}
inline float2 operator/(float2 a,float b){return {a.x/b,a.y/b};}
inline float2 operator+(float2 a,float b){return a+float2(b);}
inline float2 operator-(float2 a,float b){return a-float2(b);}
inline float2 operator-(float a,float2 b){return float2(a)-b;}
inline float4 operator*(float4 a,float b){return {a.x*b,a.y*b,a.z*b,a.w*b};}
inline float4 lerp(float4 a,float4 b,float t){return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t,a.w+(b.w-a.w)*t};}
inline float3 operator/(float3 a,float b){return {a.x/b,a.y/b,a.z/b};}
inline float3& operator*=(float3& a,float3 b){a.x*=b.x;a.y*=b.y;a.z*=b.z;return a;}
using std::sin;using std::cos;using std::sqrt;using std::pow;using std::atan2;
using std::floor;using std::abs;using std::min;using std::max;
inline float2 sin(float2 a){return {std::sin(a.x),std::sin(a.y)};}
inline float2 cos(float2 a){return {std::cos(a.x),std::cos(a.y)};}
inline float2 abs(float2 a){return {std::abs(a.x),std::abs(a.y)};}
inline float2 floor(float2 a){return {std::floor(a.x),std::floor(a.y)};}
inline float frac(float a){return a-std::floor(a);}
inline float2 frac(float2 a){return {frac(a.x),frac(a.y)};}
inline float saturate(float a){return std::clamp(a,0.f,1.f);}
inline float dot(float2 a,float2 b){return a.x*b.x+a.y*b.y;}
inline float length(float2 a){return std::sqrt(dot(a,a));}
inline float2 normalize(float2 a){return a/std::max(length(a),.000001f);}
inline float lerp(float a,float b,float t){return a+(b-a)*t;}
inline float2 lerp(float2 a,float2 b,float t){return a+(b-a)*t;}
inline float2 lerp(float2 a,float2 b,float2 t){return a+(b-a)*t;}
inline float3 lerp(float3 a,float3 b,float t){return {lerp(a.x,b.x,t),lerp(a.y,b.y,t),lerp(a.z,b.z,t)};}
inline float clamp(float a,float lo,float hi){return std::clamp(a,lo,hi);}
inline float exp(float a){return std::exp(a);}
inline float GoldenwakeCoastRadius(float angle){return ::GoldenwakeCoastRadius(angle);}
inline float smoothstep(float a,float b,float x){const float t=saturate((x-a)/(b-a));return t*t*(3.f-2.f*t);}
inline float Smooth01(float x){x=saturate(x);return x*x*(3.f-2.f*x);}

// Shader-local constants become immutable per-query members, without a GPU or mutable global context.
struct Math
{
    float4 waterParams{},waterLightingParams{},oceanFlowParams{},cameraPositionTime{};
    float4 stormSwellData0{},stormSwellData1{};
    float4 gerstnerWaveData0[4]{},gerstnerWaveData1[4]{};
    float4 islandData[8]{},islandShapeData[8]{};
    float4 waveTuneBands{}, waveTuneScales{}, waveTuneGroups{}, waveTuneShape{}, waveTuneOptics{};
    float4 waveTuneSeed{0,1,1,0};
    float4 waveTunePreviousBands{}, waveTunePreviousScales{}, waveTunePreviousGroups{}, waveTunePreviousShape{}, waveTunePreviousOptics{};
    float4 waveTunePreviousSeed{0,1,1,0};
    float4 waveTuneTransition{};
    float4 waveMotionRate{}, waveMotionOffset{};
    // The immutable field is shared by all samples in one hull grid. Phase,
    // displacement and shore attenuation still use each sample's position.
    struct SpectrumDirections
    {
        explicit SpectrumDirections(const Math& input) : field(input) {}
        SpectrumDirections(Math&&) = delete;
        const Math& field;
        struct Band { float2 direction; float gain; };
        Band bands[2][12];
        unsigned populated[2]{};

        float2 Resolve(float2 base, float wavelength, int index, float& gain, int endpoint)
        {
            const unsigned bit = 1u << index;
            auto& band = bands[endpoint][index];
            if (!(populated[endpoint] & bit)) {
                band.direction = field.ResolveOceanWaveDirectionShaderTuned(base, wavelength, index, band.gain, endpoint);
                populated[endpoint] |= bit;
            }
            gain = band.gain;
            return band.direction;
        }
    };
    // Shared while the world-space inverse solver is evaluating one point.
    // An accepted Gerstner iteration, the spectrum and storm swell all query
    // the identical wave-group phase at that point and time.
    struct WaveGroupSample
    {
        const Math& field;
        float2 position;
        const float time;
        unsigned populated=0;
        float values[2]{};
        void MoveTo(float2 next) { position=next; populated=0; }
        float Value(int endpoint)
        {
            const unsigned bit=1u<<endpoint;
            if (!(populated&bit)) {
                values[endpoint]=field.OceanWaveSetShaderTuned(position,time,endpoint);
                populated|=bit;
            }
            return values[endpoint];
        }
    };
#include "pirate_ocean_query_math.generated.inl"
};
}
