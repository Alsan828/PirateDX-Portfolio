#pragma once

// Authored volume layout for the user's reference. This is editable cloud data,
// not a sky photograph or a billboard. Constructing/saving it does not apply it.
namespace CloudBrushAlternative
{
inline constexpr const char* Name="\xE5\xA4\x87\xE9\x80\x89\xE4\xB8\x80";
inline float Sat(float x){return std::clamp(x,0.0f,1.0f);}
inline float Smooth(float a,float b,float x){const float t=Sat((x-a)/(b-a));return t*t*(3-2*t);}
inline float Hash(int x,int z)
{
    std::uint32_t h=std::uint32_t(x)*0x8da6b343u^std::uint32_t(z)*0xd8163841u;
    h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;
    return float(h&0xffffffu)/16777215.0f;
}
inline float Noise(float x,float z)
{
    const int a=int(std::floor(x)),b=int(std::floor(z));
    const float u=Smooth(0,1,x-a),v=Smooth(0,1,z-b);
    const float p=Hash(a,b)+(Hash(a+1,b)-Hash(a,b))*u;
    const float q=Hash(a,b+1)+(Hash(a+1,b+1)-Hash(a,b+1))*u;
    return p+(q-p)*v;
}
inline CloudBrush::Snapshot Layout(float centerX=0,float centerZ=0)
{
    auto result=std::make_shared<CloudBrush::Layout>();
    result->minimumX=std::clamp(centerX-CloudBrush::Span*.5f,-1000000.0f,1000000.0f);
    result->minimumZ=std::clamp(centerZ-CloudBrush::Span*.5f,-1000000.0f,1000000.0f);
    constexpr float bases[8]={100,170,250,340,430,520,640,70};
    constexpr float depths[8]={140,150,160,170,180,180,180,90};
    constexpr float radii[6]={1660,1440,1190,960,710,490};
    for(int layer=0;layer<CloudBrush::LayerCount;++layer)
    {
        auto& band=result->layers[layer];band.base=bases[layer];band.depth=depths[layer];
        for(int z=1;z<CloudBrush::Size-1;++z)for(int x=1;x<CloudBrush::Size-1;++x)
        {
            const float px=(x+.5f)*CloudBrush::Cell-CloudBrush::Span*.5f;
            const float pz=(z+.5f)*CloudBrush::Cell-CloudBrush::Span*.5f;
            const float radius=std::sqrt(px*px+pz*pz),angle=std::atan2(pz,px);
            const float broad=Noise(px/220+layer*13.7f,pz/220-layer*8.3f);
            const float fine=Noise(px/72-layer*7.9f,pz/72+layer*11.1f);
            float mask=0;
            if(layer<6)
            {
                const float spiral=65*std::sin(angle*3+layer*.55f)+
                    35*std::sin(angle*7-layer*.8f)+(broad-.5f)*95;
                const float width=175+(layer<2?55.0f:20.0f)+(fine-.5f)*60;
                mask=1-Smooth(.28f,1.0f,std::abs(radius-radii[layer]-spiral)/width);
                mask*=.72f+.28f*broad;
            }
            else if(layer==6)
                mask=(1-Smooth(310,570,radius+(fine-.5f)*85))*(.72f+.20f*broad);
            else
                mask=(1-Smooth(110,310,std::abs(radius-1660+(broad-.5f)*150)))*
                    Sat((fine-.48f)*3.5f)*.58f;
            band.pixels[z*CloudBrush::Size+x]=Sat(mask*.96f);
        }
    }
    CloudBrush::Rebuild(*result);return result;
}
inline PirateGraphicsPresets::Snapshot Parameters(bool current)
{
    namespace P=PirateGraphicsPresets;
    auto value=current?P::Capture():P::Defaults();
    float x=0,z=0;
    if(current)
    {
        const auto& camera=PirateGraphics::flyCamera;
        const auto& pose=camera.enabled&&camera.initialized?camera.pose:camera.seed;
        if(camera.seedReady||camera.initialized){x=pose.position[0];z=pose.position[2];}
    }
    value.brush=Layout(x,z);
    const auto set=[&](const char* key,double number){value.at(P::IndexOf(key))=number;};
    set("cloudBrush.rotationSpeed",.16);set("cloudBrush.storm",1);set("cloudBrush.stormInterval",10);
    set("game.debugCloudLightningEnabled",1);set("game.debugCloudLightningDensity",3);
    set("cloudBrush.enabled",1);set("cloudBrush.layer",0);set("cloudBrush.mode",0);
    set("cloudMaterial.variant.x",0);set("environment.original",1);set("environment.followWater",0);
    set(P::CirrocumulusKey,0);
    set(P::MetricAltitudeKey,0);
    set(P::CloudVisibilityKey,0);
    set(P::MarineFogKey,0);
    set("cloudMaterial.shape0.y",1.10);set("cloudMaterial.shape0.z",.65);set("cloudMaterial.shape0.w",1.30);
    set("cloudMaterial.shape1.y",1.15);set("cloudMaterial.shape1.z",1.12);set("cloudMaterial.shape1.w",.50);
    set("cloudMaterial.lighting.x",1.25);set("cloudMaterial.lighting.y",.72);set("cloudMaterial.lighting.z",.80);
    set("cloudMaterial.lighting.w",.94);set("cloudMaterial.unifiedGeometry.y",900);
    set("cloudMaterial.unifiedGeometry.z",.40);set("cloudMaterial.unifiedGeometry.w",.34);
    set("cloudMaterial.unifiedHumidity.z",.86);set("cloudMaterial.unifiedHumidity.w",.70);
    set("cloudMaterial.unifiedShape.z",.075);set("cloudMaterial.unifiedShape.w",.18);
    set("cloudMaterial.variant.y",.80);set("cloudMaterial.variant.z",.65);set("cloudMaterial.variant.w",.75);
    set("cloudMaterial.tint.r",.62);set("cloudMaterial.tint.g",.72);set("cloudMaterial.tint.b",.90);
    set("game.debugWeatherManual",1);set("game.debugWeatherTimeOfDay",.83);
    set("game.debugWeatherCloudCover",0);set("game.debugWeatherRain",0);set("game.debugWeatherFog",.025);
    set("game.debugWeatherStorm",0);set("game.debugWeatherMoisture",.86);set("game.debugNightDarkness",.80);
    set("game.debugVolumetricCloudsEnabled",1);set("workbench.freezeDaylight",1);
    set("sampling.cloudMaxDistance",3000);set("sampling.cloudFadeStart",2600);
    return value;
}
inline bool Save(bool current,std::string& file,std::string& error)
{
    try
    {
        auto value=Parameters(current);
        if(!PirateGraphicsPresets::Validate(value,error))return false;
        return PirateGraphicsPresets::Storage::Save(PirateGraphicsPresets::ToDocument(value,Name),false,file,error);
    }
    catch(const std::exception& failure){error=failure.what();return false;}
}
inline bool LoadOrCreate(std::string& error)
{
    namespace P=PirateGraphicsPresets;
    const auto file=P::Storage::Detail::NameFile(Name);
    const auto path=P::Storage::Detail::Directory()/P::Storage::Detail::Wide(file);
    if(!std::filesystem::exists(path))
    {
        std::string saved;
        if(!Save(true,saved,error))return false;
    }
    P::Storage::Document document;P::Snapshot value;
    return P::Storage::Load(file,document,error)&&P::FromDocument(document,value,error)&&P::Apply(value,error);
}
}
