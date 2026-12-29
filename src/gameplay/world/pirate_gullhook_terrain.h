#pragma once

// Pure functions of the island snapshot, safe inside off-thread mesh jobs.
// The prologue's private descriptor is issued by SetupIsland only.
namespace PirateGullhook
{
inline constexpr float WaterRadius = 86.92774f; // 64.8 m on the southerly ray of coast profile 1.
template<class T> inline bool IsCove(const T& island)
{
    return island.seed == 0x47554C4Cu && island.gridX == kFirstContractIslandGridX &&
           island.gridZ == kFirstContractIslandGridZ && island.radius == 90.0f && !island.stableIslandId;
}
inline float Ramp(float a, float b, float x)
{
    const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
inline float Sand(float x, float z)
{
    return Ramp(.53f, .82f, -z / std::max(1.f, std::sqrt(x*x + z*z)));
}
inline float ReturnPathX(float z)
{
    // Follow the exact return waypoints so that both the compacted
    // footpath and the vegetation exclusion agree with the walking line.
    return -16.f * std::clamp(std::min((z+59.f)/29.f,(43.f-z)/22.f),0.f,1.f);
}
// Interpolated value noise in metres. No tile texture, mutable state or
// trigonometric hash. The same signed field drives rock strata and moss.
inline float Field(float x,float z)
{
    const int ix=int(std::floor(x)),iz=int(std::floor(z));
    const float u=Ramp(0,1,x-float(ix)),v=Ramp(0,1,z-float(iz));
    const auto sample=[](int a,int b){
        uint32_t k=uint32_t(a)*0x8da6b343u ^ uint32_t(b)*0xd8163841u;
        k=(k^(k>>16))*0x7feb352du;
        k=(k^(k>>15))*0x846ca68bu;
        return float(k>>8)*(1.f/8388608.f)-1.f;
    };
    return (1-v)*((1-u)*sample(ix,iz)+u*sample(ix+1,iz))+
               v*((1-u)*sample(ix,iz+1)+u*sample(ix+1,iz+1));
}
inline float Height(float x, float z, float coast)
{
    const float d = coast - std::sqrt(x*x + z*z);
    const float sand = Sand(x,z);
    if (d <= 0.f)
    {
        // A narrow wading zone joins an eroded subtidal slope. Deepen
        // continuously into the skirt; there is no constant-depth plate.
        const float off=-d;
        const float shelf=Field(.094f*x,.073f*z)+.36f*Field(.23f*x,.21f*z);
        const float slope=.195f-.109f*sand;
        const float edge=3.2f+1.3f*sand+1.45f*shelf;
        const float plunge=std::max(0.f,off-edge);
        return -(slope*off+plunge*plunge*(.084f+.021f*shelf));
    }

    // The tidal strip stays continuous at mean sea level. The two paths up
    // the saddle have the same gentle grade. Relief is confined to the flanks.
    const float shore = d * (.205f - .125f*sand);
    const float saddle = 1.04f + 1.36f*Ramp(-50.f,-9.f,z) + 8.1f*Ramp(5.f,39.f,z);
    const float side = Ramp(10.f,31.f,x) + Ramp(20.f,42.f,-x);
    const auto peak = [x,z](float cx, float cz, float w, float h)
    {
        const float u = (x-cx)/w, v=(z-cz)/h;
        return std::exp(-u*u-v*v);
    };
    const float hills = 23.f*peak(51.f,17.f,21.f,33.f) + 12.f*peak(59.f,-25.f,13.f,20.f)
        + 15.f*peak(-47.f,30.f,19.f,26.f) + 7.f*peak(-38.f,-17.f,15.f,22.f);
    float inland=saddle+.8f*peak(-12.f,62.f,27.f,13.f);
    if(side>0.f){
        const float longFold=Field(.087f*x+.035f*z,.058f*z);
        const float ribs=1.f-std::abs(Field(.16f*x-.045f*z,.11f*z));
        const float cleft=peak(42.f,-12.f,6.f,23.f)+.8f*peak(-38.f,18.f,7.f,11.f);
        const float ledge=11.f*peak(49.f,10.f,9.f,12.f)+7.f*peak(-50.f,5.f,8.f,18.f);
        // Incised channels bend across the ridge. Keep both grades and
        // the entire intertidal mesh on their existing height functions.
        // The crest is part of the heightfield. Its collision and topsoil
        // follow the same saddle instead of extending into a detached cap.
        inland+=4.7f*peak(49.f,12.f,8.f,10.f)+2.85f*peak(55.f,16.f,6.f,7.f);
        const float gully=Field(x*.125f+longFold*.4f,z*.068f+x*.04f);
        const float seam=1.f-Ramp(.025f,.28f,std::abs(gully));
        const float folds=Field(x*.19f+.33f*ribs,z*.12f+.44f*longFold);
        inland+=side*Ramp(26.f,39.f,std::abs(x))*Ramp(4.f,21.f,hills)
                 *(2.35f*folds-2.66f*seam-.94f*ribs);
        inland+=side*(hills*(.86f+.21f*longFold+.24f*ribs-.43f*cleft)+ledge
            +.47f*Field(.37f*x,.32f*z)+.38f*longFold);
    }
    // Retain both playable grades, including the complete combat clearing.
    const float fringe=Ramp(4.f,10.f,std::min(std::abs(x),std::abs(x-ReturnPathX(z))));
    inland+=fringe*(.38f*Field(.125f*x,.09f*z)+.11f*Field(.28f*x,.32f*z));
    return shore + (inland-shore)*Ramp(5.f + 7.f*sand, 26.f,d);
}
// Attenuate warm sand below the breaker line. The distant apron uses
// exactly the same transfer function, including at its shared rim.
inline XMFLOAT3 Submerged(float x,float z,float depth,const XMFLOAT3& wet)
{
    const float mottling=Field(.17f*x,.15f*z);
    const float channel=Field(.065f*x-.04f*z,.096f*z);
    const float path=depth*(1.62f+.34f*mottling+.26f*channel);
    const XMFLOAT3 reef=LerpColor({.023f,.094f,.09f},{.065f,.22f,.19f},
        Ramp(-.92f,.92f,channel+.38f*mottling));
    const XMFLOAT3 dark={.007f,.021f,.038f};
    return LerpColor(LerpColor(wet,reef,Ramp(0.f,.72f,path)),
        dark,Ramp(.33f,3.7f,path));
}
inline XMFLOAT3 Ground(float x,float y,float z,float d)
{
    const float sand = Sand(x,z);
    const float grain=Field(.67f*x,1.1f*z);
    const float fleck=.6f*Field(.23f*x,.27f*z)+.4f*grain;
    const float patch=Ramp(-.57f,.64f,Field(.104f*x,.127f*z)+.48f*fleck);
    const XMFLOAT3 sandTint=LerpColor({.72f,.448f,.194f},{1.16f,.945f,.65f},.23f+.47f*patch+.22f*grain);
    const float layers=Ramp(-.6f,.73f,Field(.07f*x,1.3f*y+.053f*z)+fleck);
    const XMFLOAT3 rock=LerpColor({.093f,.087f,.076f},{.59f,.46f,.304f},.52f*layers+.46f*patch);
    const XMFLOAT3 grass=LerpColor({.042f,.103f,.031f},{.448f,.537f,.101f},.20f+.57f*patch+.19f*fleck);
    const XMFLOAT3 beach = LerpColor(rock, sandTint, sand);
    if (d < 0.f)
        return Submerged(x,z,-y,LerpColor({.205f,.104f,.045f},beach,.42f));
    const float track = std::min(std::abs(x-1.3f*std::sin(.14f*z)),std::abs(x-ReturnPathX(z)));
    const float footpath = (1.f-Ramp(.86f,3.45f,track+.64f*fleck)) * (1.f-Ramp(44.f,54.f,z));
    const float camp = 1.f-Ramp(6.f,13.f,std::sqrt(x*x+z*z)+.8f*fleck);
    const float altar = 1.f-Ramp(6.f,10.f,std::hypot(x,z-43.f)+.45f*fleck);
    const XMFLOAT3 soil = LerpColor({.318f,.157f,.058f},sandTint,.22f+.35f*patch+.16f*fleck);
    XMFLOAT3 land = LerpColor(grass,rock,Ramp(5.f,18.f,y+7.f*fleck)*Ramp(11.f,20.f,std::abs(x)));
    land = LerpColor(land,soil,std::max(footpath,camp));
    land = LerpColor(land,LerpColor(soil,rock,.6f),altar);
    const float line=d+.63f*Field(.22f*x,.08f*z)+.22f*grain;
    const float tide=Ramp(2.55f,4.35f,line);
    const float wrack=(1-Ramp(.15f,1.11f,std::abs(line-4.22f)))*(.33f+.29f*fleck);
    const XMFLOAT3 wet=LerpColor({.205f,.104f,.045f},beach,.42f+.58f*tide-wrack);
    return LerpColor(wet,land,Ramp(4.f+4.f*sand,10.f+5.f*sand,d+2.6f*fleck));
}
}
