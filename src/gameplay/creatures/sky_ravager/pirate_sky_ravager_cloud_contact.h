#pragma once
#include "rendering/atmosphere/pirate_unified_cloud_noise.h"
#include "rendering/atmosphere/pirate_cloud_material.h"
#include "rendering/atmosphere/pirate_atmosphere_cut_state.h"

// Near-contact proxy: source mip-0 maps and the exact shared shape formula.
// It excludes camera fading/filtering and uses an inward density margin.
namespace PirateSkyRavager::CloudContact
{
inline std::shared_ptr<const PirateCloudField::Map> planeNoise,heightNoise;
inline bool attempted=false,ready=false;
inline float Sat(float x){return PirateCloudField::saturate(x);}
inline float Smooth(float a,float b,float x){return PirateCloudField::smoothstep(a,b,x);}
inline bool Finite(const XMFLOAT3& p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
inline bool Initialize()
{
    if(attempted)return ready;
    attempted=true;
    try {
        planeNoise=PirateCloudField::LoadMap(L"plane.c2n");
        heightNoise=PirateCloudField::LoadMap(L"height.c2n");ready=true;
    } catch(const std::exception&) {planeNoise.reset();heightNoise.reset();ready=false;}
    return ready;
}
inline void Clear(){planeNoise.reset();heightNoise.reset();ready=attempted=false;}
struct Frame
{
    bool valid=false,enabled=false;
    bool rawBody=false,stormCrown=false;
    std::uint64_t signature=0;
    XMFLOAT2 advection{},wind{};
    float base=0,span=0,top=0,density=0,type=0,rainOrFog=0,cloudTime=0;
    CloudMaterial::Constants material{};
    PirateAtmosphereCut::Snapshot cuts{};
    CloudBrush::Snapshot brush;
    float brushCosine=1,brushSine=0;
};
inline std::uint64_t SettingsSignature(const CloudMaterial::Constants& material)
{
    std::uint64_t result=14695981039346656037ull;
    const auto integer=[&](std::uint64_t value){result^=value;result*=1099511628211ull;};
    const auto number=[&](float value) {
        std::uint32_t bits=0;std::memcpy(&bits,&value,sizeof(bits));integer(bits);
    };
    integer(g_game.worldSeed);integer(PirateAtmosphereCut::epoch);
    integer(CloudBrush::enabled);integer(CloudBrush::revision);
    number(CloudBrush::rotationSpeed);integer(CloudBrush::motionEpoch);
    integer(g_game.debugVolumetricCloudsEnabled);integer(PirateGraphics::showcase.atmosphere);
    integer(PirateGraphics::showcase.clouds);integer(g_game.debugCloudMorphologyView);
    integer(g_game.debugCloudDiagnosticView);
    number(material.middleShape.w);
    integer(g_game.debugCloudDevelopment);integer(g_game.debugCloudQuality);
    integer(CloudVolume::heightVariation);integer(g_game.debugCloudBankAltitude);
    integer(g_game.debugCloudBankHeightSpread);integer(g_game.debugCloudStormRework);
    integer(g_game.debugCloudStormDepthLimit);integer(g_game.debugCloudStormTopTrim);
    integer(g_game.debugCloudLobeDetail);integer(g_game.debugCloudUnErodedBody);
    integer(g_game.debugCloudContinuousDistance);
    for(const auto v:{material.shape0,material.shape1,material.unifiedGeometry,material.unifiedHumidity,material.unifiedShape,material.variant}) {
        number(v.x);number(v.y);number(v.z);number(v.w);
    }
    integer(g_game.debugWeatherManual);integer(g_game.debugWeatherPreset);
    number(g_game.debugWeatherTimeOffset);
    if(g_game.debugWeatherManual) {
        number(g_game.debugWeatherTimeOfDay);number(g_game.debugWeatherCloudCover);
        number(g_game.debugWeatherRain);number(g_game.debugWeatherFog);
        number(g_game.debugWeatherWind);number(g_game.debugWeatherStorm);number(g_game.debugWeatherMoisture);
    }
    // Weather revision/advection/interpolation advance naturally every frame;
    // hashing them would continuously discard the contact history.
    return result;
}
inline Frame ReadFrame()
{
    Frame frame;
    if (CloudBrush::enabled)
    {
        frame.brush=CloudBrush::layout;const float phase=CloudBrush::Phase(g_game.timeSeconds);
        frame.brushCosine=std::cos(phase);frame.brushSine=std::sin(phase);
    }
    frame.material=CloudMaterial::Effective(CloudMaterial::Resolve());frame.signature=SettingsSignature(frame.material);
    frame.stormCrown=CloudVolume::StormOutflow::Enabled(frame.material);
    if(!ready||g_game.weatherFieldRevision==0||g_game.weatherFieldForceImmediate)return frame;
    frame.valid=true;
    if(frame.material.variant.x>=.5f)return frame; // Archived proxy has no legacy contact recipe.
    if(!g_game.debugVolumetricCloudsEnabled||!PirateGraphics::showcase.atmosphere||
        !PirateGraphics::showcase.clouds||g_game.debugCloudMorphologyView==4||frame.material.shape1.z<=0)return frame;
    OriginalVolumetricGameFunctionsCpu source;
    const auto parameters=PirateRender::BuildOriginalVolumetricCloudsCpu(g_game,WeatherStateAtTime(GameClockSeconds()),source);
    frame.base=parameters.clouds1.x;frame.span=frame.material.unifiedGeometry.x;
    frame.rawBody=g_game.debugCloudUnErodedBody;
    frame.top=frame.base+frame.span*(frame.material.variant.x<-.5f?(frame.material.middleShape.w>.5f?3.05f:2.04f):1.0f);
    frame.density=parameters.clouds0.z;frame.type=parameters.clouds0.w;
    if(parameters.clouds0.x<.0001f||!std::isfinite(frame.base)||!std::isfinite(frame.density)) {frame.valid=false;return frame;}
    frame.cloudTime=g_game.timeSeconds;
    if(!std::isfinite(frame.cloudTime)){frame.valid=false;return frame;}
    frame.advection=g_game.atmosphericWind.lowCloud.advection;
    const auto direction=g_game.atmosphericWind.lowCloud.direction;
    const float wx=direction.x+.0001f,wz=direction.y+.0001f;
    const float length=std::sqrt(wx*wx+wz*wz);
    if(!std::isfinite(length)||length<=0||!std::isfinite(frame.advection.x)||!std::isfinite(frame.advection.y)) {frame.valid=false;return frame;}
    frame.wind={wx/length,wz/length};
    const auto focus=WeatherSampleFocusPosition();const auto field=SampleWeatherFieldCpu({focus.x,focus.z});
    const auto cloud=ResolveCloudState(field);
    frame.rainOrFog=std::max(ResolveRainState(field,cloud).precipitation,ResolveFogState(field).nearSurfaceDensity);
    frame.valid=std::isfinite(frame.rainOrFog);frame.enabled=frame.valid;
    frame.cuts=PirateColossusTest::RuntimeEnabled()?PirateAtmosphereCut::Read():PirateAtmosphereCut::Snapshot{};
    return frame;
}
inline bool SameDomain(const Frame& previous,const Frame& current)
{
    if(!previous.valid||!current.valid||!previous.enabled||!current.enabled||
        previous.stormCrown!=current.stormCrown || previous.signature!=current.signature)return false;
    const float dx=(current.advection.x-previous.advection.x)*56;
    const float dz=(current.advection.y-previous.advection.y)*56;
    return std::abs(current.base-previous.base)<=3 &&
        std::abs(current.span-previous.span)<=std::max(4.0f,previous.span*.10f) &&
        std::abs(current.density-previous.density)<=.10f &&
        std::abs(current.type-previous.type)<=.12f &&
        std::abs(current.rainOrFog-previous.rainOrFog)<=.12f &&
        dx*dx+dz*dz<=20*20 &&
        current.wind.x*previous.wind.x+current.wind.y*previous.wind.y>=.5f;
}

inline float CutResidual(const PirateAtmosphereCut::Snapshot& cuts,const XMFLOAT3& point)
{
    float removal=0;
    for(std::size_t i=0;i<std::min<std::size_t>(cuts.count,PirateAtmosphereCut::Capacity);++i) {
        const auto& start=cuts.startRadius[i];const auto& end=cuts.endStrength[i];
        const XMFLOAT3 axis{end.x-start.x,end.y-start.y,end.z-start.z};
        const XMFLOAT3 offset{point.x-start.x,point.y-start.y,point.z-start.z};
        const float square=axis.x*axis.x+axis.y*axis.y+axis.z*axis.z;
        if(!Finite(axis)||!Finite(offset)||!std::isfinite(square)||
            !std::isfinite(start.w)||!std::isfinite(end.w)||square<.0001f||start.w<=.001f||end.w<=0)continue;
        const float axial=(offset.x*axis.x+offset.y*axis.y+offset.z*axis.z)/square;
        if(axial<=0||axial>=1)continue;
        const XMFLOAT3 radial{offset.x-axis.x*axial,offset.y-axis.y*axial,offset.z-axis.z*axial};
        const float radial2=radial.x*radial.x+radial.y*radial.y+radial.z*radial.z;
        float radius2=start.w*start.w;
        if(radial2>=radius2)continue;
        const float length=std::sqrt(square),along=axial*length;
        const float edge=.94f+.06f*std::sin(radial.x*.17f+radial.y*.23f+radial.z*.19f+along*.09f)*
            std::sin(radial.x*-.11f+radial.y*.15f+radial.z*.29f+along*.043f);
        radius2*=edge*edge;
        const float side=1-Smooth(radius2*.4225f,radius2,radial2);
        const float feather=std::min(.18f,start.w*.45f/length);
        const float caps=Smooth(0,feather,axial)*Smooth(0,feather,1-axial);
        removal=std::max(removal,side*caps*Sat(end.w));
    }
    return 1-Sat(removal);
}

inline float SampleBand(const Frame& frame,const XMFLOAT3& point,const WeatherFieldSample& field,
    float base,float depth,float painted,float seed,const CloudBrush::Ink& ink={})
{
    const bool towers=frame.material.variant.x<-.5f && painted==0.0f;
    if(point.y<=base||point.y>=base+depth*(towers?(frame.material.middleShape.w>.5f?3.05f:2.04f):1.0f))return 0;
    auto cloud=ResolveCloudState(field);
    const float editedCoverage=painted>0?painted:field.coverage;
    if(painted>0)cloud.cloudMass=painted;
    if(editedCoverage<.001f||cloud.cloudMass<.001f)return 0;
    const float input=Sat(editedCoverage*.90f);
    const float coverage=input<.5f?input*(1.0f/6+input*(5.0f/3)):input;
    const auto& material=frame.material;
    float u=(point.x-frame.advection.x*56)/material.unifiedGeometry.y+.37f*seed;
    float v=(point.z-frame.advection.y*56)/material.unifiedGeometry.y+.61f*seed;
    float towerDensity=0.0f,deckWeight=1.0f,bankMix=0.f;
    if(towers)
    {
        const auto cell=PirateCloudField::TowerCumulusDomain(u/.68f,v/.68f,field.coverage,
            frame.wind.x,frame.wind.y);
        const float height=(point.y-base)/depth;
        const bool voyageGroups=material.middleShape.w>.5f;
        PirateCloudField::VoyageTowerCluster cluster;
        if(voyageGroups)cluster=PirateCloudField::VoyageTowerArrangement(u,v,field.coverage,frame.wind.x,frame.wind.y,
            field.moisture,field.convection,field.instability,height);
        else {cluster.group=PirateCloudField::CloudGroupDomain(u/.68f,v/.68f,field.coverage,frame.wind.x,frame.wind.y);cluster.height=height;}
        auto group=cluster.group;
        const float groupHeight=cluster.height;
        const float groupGrowth=std::clamp(PirateCloudField::TowerCumulusDevelopment(field.moisture,
            field.convection,field.instability,group.z)+PirateCloudField::TowerThermalChange(group.z,frame.cloudTime*material.shape0.z),0.0f,1.0f);
        group.w*=PirateCloudField::CloudGroupVisibility(groupHeight,groupGrowth,group.z);
        if(std::abs(group.y)>.35f+.024f*material.shape0.w || groupHeight<.105f+.053f*group.z-.080f*material.shape0.w)group.w=0.0f;
        const float development=std::clamp(PirateCloudField::TowerCumulusDevelopment(field.moisture,field.convection,field.instability,cell.z)+PirateCloudField::TowerThermalChange(cell.z,frame.cloudTime*material.shape0.z),0.0f,1.0f);
        const bool local=cell.w>0.0f && height>=.09f && height<1.0f && std::abs(cell.x)<=.48f && std::abs(cell.y)<=.48f &&
            PirateCloudField::TowerMayContain(cell.y,height,development,cell.z,material.shape0.w);
        if((height>=.09f || voyageGroups) && (local || group.w>0.0f))
        {
            float baseStrength=0.f,baseDryness=0.f;
            float relief=0.0f,erosion=0.0f,groupRelief=0.0f;XMFLOAT3 warp{},groupWarp{};
            if(!frame.rawBody)
            {
                const float y=height*depth/material.unifiedGeometry.y;
                const float phase=frame.cloudTime*material.shape0.z;
                const auto broad=heightNoise->Sample(u*1.7f+y*.73f,v*1.7f-y*1.31f);
                const auto curl=heightNoise->Sample(v*2.6f+u*.51f-y*1.77f+.39f,
                    u*-2.4f+y*1.58f+.72f);
                const auto fine=planeNoise->Sample((u*4.6f-y*2.2f)/material.shape1.w+phase*.0013f,
                    (v*4.6f+y*3.1f)/material.shape1.w-phase*.0017f);
                if(voyageGroups) {
                    baseDryness=PirateCloudField::VoyageTowerBaseDryness(broad,curl,fine);
                    const float wet=Smooth(material.unifiedHumidity.x,material.unifiedHumidity.y,field.moisture);
                    baseStrength=PirateCloudField::VoyageTowerBaseStrength(wet,field.convection,field.instability,material.shape0.w);
                }
                const float upper=Smooth(.12f,.48f,(height-(.095f+.052f*cell.z))/
                    PirateCloudField::lerp(.30f,.79f,development))*material.shape0.w;
                const XMFLOAT3 displacement{(broad.x-.5f)*.073f+(curl.y-.5f)*.052f,
                    (broad.w-.5f)*.061f+(curl.x-.5f)*.046f,(broad.y-.5f)*.098f+(curl.z-.5f)*.061f};
                warp={displacement.x*upper,displacement.y*upper,displacement.z*upper};
                const float groupUpper=Smooth(.11f,.44f,groupHeight)*material.shape0.w;
                groupWarp={displacement.x*groupUpper,displacement.y*groupUpper,displacement.z*groupUpper};
                groupRelief=(broad.z-.5f)*.67f*material.shape0.w+(curl.w-.5f)*.73f*groupUpper;
                relief=(broad.z-.5f)*.67f*material.shape0.w+(curl.w-.5f)*.73f*upper;
                erosion=std::max(.55f+material.shape1.x-fine.w,0.0f)*.49f*material.shape1.y;
            }
            float body=local?PirateCloudField::TowerCumulusShape(cell.x+warp.x,cell.y+warp.y,height+warp.z,
                development,cell.z,relief,erosion)*cell.w:0.0f;
            if(voyageGroups) {
                const float h=PirateCloudField::VoyageLocalBaseHeight(cell.x+warp.x,cell.y+warp.y,height+warp.z,development,cell.z);
                body*=PirateCloudField::VoyageTowerBaseCondensate(h,baseDryness,baseStrength);
            }
            if(group.w>0.0f) {
                float regional=PirateCloudField::CloudGroupBody(group.x+.43f*groupWarp.x,
                    group.y+.43f*groupWarp.y,groupHeight+groupWarp.z,groupGrowth,group.z,groupRelief,erosion)*group.w;
                if(voyageGroups) {
                    const float h=PirateCloudField::VoyageGroupBaseHeight(groupHeight+groupWarp.z,groupGrowth,group.z);
                    regional*=PirateCloudField::VoyageTowerBaseCondensate(h,baseDryness,baseStrength);
                }
                body=std::max(body,regional);
            }
            towerDensity=std::max(0.0f,body-.035f)*PirateCloudField::lerp(.55f,.95f,field.moisture)*
                frame.density*material.shape1.z;
        }
        deckWeight=Smooth(material.unifiedHumidity.x,material.unifiedHumidity.y,field.moisture);
        if(material.middleShape.w>.5f && deckWeight>0.f) {
            using namespace PirateCloudField;
            const float convective=BankConvection(field.convection,field.instability);
            bankMix=BankTransition(deckWeight,convective);
            towerDensity*=PirateCloudField::lerp(1.f,BankTowerShare(field.coverage,deckWeight,convective),bankMix);
            if(bankMix>0.f && height<=1.68f) {
                const auto coord=BankMapCoordinates(u,v,frame.wind.x,frame.wind.y);
                const auto region=heightNoise->Sample(coord.x,coord.y);
                const auto rolls=heightNoise->Sample(coord.z,coord.w);
                const float heavy=BankHeavyPatch(deckWeight,convective,region,rolls);
                const auto bank=BankEnvelope(field.coverage,deckWeight,convective,region,rolls,heavy);
                const float vertical=(height-bank.x)/bank.y;
                if(bank.z>0.f && vertical>=-.16f && vertical<=1.22f) {
                    const float y=height*depth/material.unifiedGeometry.y;
                    const auto folds=planeNoise->Sample(u*1.83f+v*.31f+y*.87f,v*2.04f-u*.23f-y*1.31f);
                    const float body=std::max(0.f,BankCondensate(height,bank,folds)*(1.f+.62f*heavy)-.035f);
                    const float density=body*BankMass(field.coverage,cloud.cloudMass,deckWeight,convective)*
                        frame.density*material.shape1.z*bankMix;
                    towerDensity=std::max(towerDensity,density);
                }
            }
            // The regional bank is the only moist sheet in natural R8.
            return towerDensity;
        }
        if(deckWeight<=0.0f || height>=1.0f)return towerDensity;
    }
    const XMFLOAT4 weights{ink[0],ink[1],ink[2],ink[3]};
    if(ink[0]+ink[1]+ink[2]+ink[3]>0)
    {
        const float frequency=PirateCloudField::CloudInkValue(weights,1,.85f,1.40f,.95f,.72f);
        const float stretch=PirateCloudField::CloudInkValue(weights,1,1,1.20f,5,1);
        const float a=(u*frame.wind.x+v*frame.wind.y)/stretch*frequency;
        const float b=(-u*frame.wind.y+v*frame.wind.x)*std::sqrt(stretch)*frequency;
        u=frame.wind.x*a-frame.wind.y*b;v=frame.wind.y*a+frame.wind.x*b;
    }
    const float detailSize=material.shape1.w*PirateCloudField::CloudInkValue(weights,1,.90f,.60f,.50f,1.20f);
    const float along=(u*frame.wind.x+v*frame.wind.y)/detailSize;
    const float across=(-u*frame.wind.y+v*frame.wind.x)/detailSize;
    const float vertical=(point.y-base)/(material.unifiedGeometry.y*detailSize);
    const float phase=frame.cloudTime*material.shape0.z;
    const auto detailA=planeNoise->Sample(along*1.25f+vertical*1.7f+.17f+phase*.0035f,
        across*4.5f-vertical*2.1f+.43f-phase*.0021f);
    const auto detailB=planeNoise->Sample(along*2.0f-vertical*2.3f+.61f-phase*.0027f,
        across*3.5f+vertical*1.3f+.11f+phase*.0039f);
    const XMFLOAT4 detail{Sat((detailA.x+detailB.x-1)*.8f+.5f),Sat((detailA.y+detailB.y-1)*.8f+.5f),
        Sat((detailA.z+detailB.z-1)*.8f+.5f),Sat((detailA.w+detailB.w-1)*.8f+.5f)};
    auto plane=planeNoise->Sample(u,v);
    plane.x=std::max(plane.x,painted);plane.y=std::max(plane.y,painted);
    auto geometry=material.unifiedGeometry;geometry.x=depth;
    const auto elevation=heightNoise->Sample(u,v);
    float bandHeight=(point.y-base)/depth;
    if(towers) {
        const auto shelf=PirateCloudField::TowerMoistShelf(bandHeight,field.coverage,deckWeight,
            field.convection,field.instability,plane,elevation);
        bandHeight=shelf.x;deckWeight*=shelf.y*(1.f-bankMix);
    }
    const float body=PirateCloudField::CloudInkShape(bandHeight,coverage,field.moisture,
        plane,elevation,detail,geometry,material.unifiedHumidity,
        material.unifiedShape,material.shape0,material.shape1,material.variant,weights);
    const float bandDensity=std::max(0.0f,body-.035f)*Smooth(0,.5f,coverage)*Sat(cloud.cloudMass)*
        std::max(frame.density,painted*.65f)*material.shape1.z*
        PirateCloudField::CloudInkValue(weights,1,1,.60f,.38f,1.25f);
    return towers ? std::max(towerDensity,bandDensity*deckWeight) : bandDensity;
}
inline float StormCrown(const Frame& frame,const XMFLOAT3& p)
{
    using namespace PirateCloudField;
    const float h=(p.y-frame.base)/frame.span;
    if(h<.40f || h>2.03f)return 0.f;
    const float forcing=CloudVolume::StormOutflow::At(p.x,p.z);
    if(forcing<.035f)return 0.f;
    const float scale=frame.material.unifiedGeometry.y;
    const float u=(p.x-frame.advection.x*56.f)/scale,v=(p.z-frame.advection.y*56.f)/scale;
    const auto coords=BankMapCoordinates(u,v,frame.wind.x,frame.wind.y);
    const auto envelope=VoyageStormEnvelope(forcing,heightNoise->Sample(coords.x,coords.y),
        heightNoise->Sample(coords.z,coords.w));
    const float vertical=(h-envelope.x)/envelope.y;
    if(envelope.z<=0.f || vertical<-.14f || vertical>1.20f)return 0.f;
    const float y=h*frame.span/scale;
    const auto folds=planeNoise->Sample(u*1.83f+v*.31f+y*.87f,v*2.04f-u*.23f-y*1.31f);
    const float body=std::max(0.f,VoyageStormBody(u,v,y,vertical,envelope,folds)-.035f);
    return body*.83f*frame.density*frame.material.shape1.z;
}
inline float Sample(const Frame& frame,const XMFLOAT3& point)
{
    if(!frame.valid||!frame.enabled||!ready||!Finite(point))return 0;
    const bool natural=point.y>frame.base&&point.y<frame.top;
    const bool painted=frame.brush&&frame.brush->hasPaint&&
        point.y>frame.brush->minimumY&&point.y<frame.brush->maximumY;
    if(!natural&&!painted)return 0;
    const float cut=CutResidual(frame.cuts,point);if(cut<=0)return 0;
    const auto field=SampleWeatherFieldGpuUploadMirror({point.x,point.z});
    if(!std::isfinite(field.coverage)||!std::isfinite(field.moisture)||
        !std::isfinite(field.convection)||!std::isfinite(field.instability))return 0;
    float density=SampleBand(frame,point,field,frame.base,frame.span,0,0),paintDensity=0,erase=1;
    if(frame.stormCrown)
        density=std::max(density,StormCrown(frame,point));
    if(frame.brush&&frame.brush->hasEdits)
        for(int i=0;i<CloudBrush::LayerCount;++i)
        {
            const auto& layer=frame.brush->layers[i];
            if(!layer.hasEdits)continue;
            const float h=(point.y-layer.base)/layer.depth;
            if(h<=0||h>=1)continue;
            const float brush=CloudBrush::Sample(*frame.brush,i,point.x,point.z,frame.brushCosine,frame.brushSine);
            const float feather=Smooth(0,.12f,h)*(1-Smooth(.88f,1,h));
            erase=std::min(erase,1+std::min(brush,0.0f)*feather);
            if(brush>0)paintDensity+=SampleBand(frame,point,field,layer.base,layer.depth,brush,float(i+1),
                CloudBrush::SampleInk(*frame.brush,i,point.x,point.z,frame.brushCosine,frame.brushSine));
        }
    return std::max(density*erase,paintDensity)*cut;
}
}
