#pragma once
inline const char* kGhostWaterShader=R"(
cbuffer GhostWaterFrame : register(b9)
{
    float4 ghostControls;
    float4 ghostWakeColor, ghostCannonColor, ghostExitColor;
    float4 ghostLocations[24];
    float4 ghostEnergies[24];
    float4 inkMaterial; // paper share, ink density, mass scale, wet edge
    float4 inkDetail; // dry brush, fibre, reflection retention, near detail
    float4 inkStampControls;
    float4 inkStampLocations[32];
    float4 inkStampShapes[32];
};
// Stable world-space cells at adjacent power-of-two scales. Stars are sized
// in projected pixels, so a distant emergence does not lose the whole field.
float GhostStarLayer(float2 worldXZ,float2 dx,float2 dy,float spacing,float minimumPixels,float time)
{
    float determinant=dx.x*dy.y-dx.y*dy.x;
    float inverseDet=(determinant<0?-1.0f:1.0f)/max(abs(determinant),1e-8f);
    float pixelArea=sqrt(max(abs(determinant),1e-8f));
    float footprint=max(max(length(dx),length(dy)),.0001f);
    float size=clamp(ghostExitColor.w,.025f,.12f);
    float radius=max(minimumPixels,min(5.0f,min(spacing*size/pixelArea,spacing/footprint*.20f)));
    float2 cell=floor(worldXZ/spacing);
    float result=0;
    // Neighbours let a filtered point cross a cell boundary without clipping.
    [unroll] for(int y=-1;y<=1;++y) {
        [unroll] for(int x=-1;x<=1;++x) {
            float2 key=cell+float2(x,y);
            float3 hash=frac(float3(key.x,key.y,key.x)*float3(.1031f,.1030f,.0973f));
            hash+=dot(hash,hash.yzx+33.33f);
            float2 random=frac((hash.xx+hash.yz)*hash.zy);
            float2 center=(key+.08f+random*.84f)*spacing;
            float2 delta=worldXZ-center;
            float2 screen=float2(delta.x*dy.y-delta.y*dy.x,dx.x*delta.y-dx.y*delta.x)*inverseDet;
            float hero=step(.76f,random.x);
            float r=radius*(.80f+.30f*random.y+hero*.16f);
            float core=1-smoothstep(max(.1f,r-.65f),r+.65f,length(screen));
            // Most points remain tiny; only sparse primary stars carry rays.
            // A fixed diagonal alternative avoids identical screen-space crosses.
            float2 raySpace=lerp(screen,float2(screen.x+screen.y,screen.y-screen.x)*.7071068f,
                step(.5f,random.y));
            float2 crossWidth=1-smoothstep(max(.05f,r*.14f-.5f),r*.14f+.5f,abs(raySpace));
            float2 crossLength=1-smoothstep(r*.55f,r*(2.2f+random.y),abs(raySpace));
            float rays=max(crossWidth.x*crossLength.y,crossWidth.y*crossLength.x);
            float pulse=.5f+.5f*sin(time*(1.05f+random.y*1.20f)+random.x*6.2831853f);
            float glint=pulse*pulse;glint*=glint;
            float twinkle=lerp(.65f+.45f*pulse,.52f+1.50f*glint,hero);
            float starPoint=max(core,rays*hero*(.18f+glint*.92f));
            result=max(result,starPoint*twinkle*lerp(.65f,1.0f,random.y)*step(.22f,random.y));
        }
    }
    return result;
}
float GhostExitStars(float2 worldXZ,float2 dx,float2 dy,float minimumPixels)
{
    float baseSpacing=max(ghostCannonColor.w,.5f);
    float footprint=max(max(length(dx),length(dy)),.0001f);
    float lod=max(0,log2(footprint*max(18.0f,minimumPixels*7.0f)/baseSpacing));
    float spacing=baseSpacing*exp2(floor(lod));
    float blend=smoothstep(0,1,frac(lod));
    float fine=GhostStarLayer(worldXZ,dx,dy,spacing,minimumPixels,cameraPositionTime.w);
    [branch] if(blend>.001f) {
        float coarse=GhostStarLayer(worldXZ,dx,dy,spacing*2,minimumPixels,cameraPositionTime.w);
        return lerp(fine,coarse,blend);
    }
    return fine;
}
float3 GhostWaterEmission(float2 worldXZ,float4 material)
{
    float lifetime=max(ghostControls.z,.25f);
    float wake=saturate(max(material.r,max(material.g,material.b)));
    float fresh=exp2(-saturate(material.a)*6.0f/lifetime);
    float3 light=0;
    // Derivatives remain outside all varying event/mask branches.
    float2 dx=ddx(worldXZ),dy=ddy(worldXZ);
    float2 footprint=abs(dx)+abs(dy);
    // Broken luminous veins follow the existing turbulent material contours.
    // They cannot create trails where the real wake history is empty. Subpixel
    // strands resolve to their mean instead of becoming a distant shimmer.
    float wakePhase=wake*23.0f-material.a*3.0f+
        sin(dot(worldXZ,float2(.37f,.29f)))*1.7f;
    float vein=.5f+.5f*sin(wakePhase);
    vein*=vein;vein*=vein;
    float veinResolved=1-smoothstep(.6f,2.6f,abs(ddx(wakePhase))+abs(ddy(wakePhase)));
    vein=lerp(.2734375f,vein,veinResolved);
    float aeration=saturate(material.g/max(material.b,.001f));
    float wakeEnergy=wake*sqrt(wake)*fresh*ghostControls.y;
    float3 wakeTint=lerp(ghostWakeColor.rgb,ghostWakeColor.rgb*float3(.72f,1.0f,1.28f),aeration*.65f);
    float3 wakeLight=wakeTint*(wakeEnergy*(.35f+vein*1.80f));
    float exitVeil=0,exitMask=0,starEnergy=0,minimumPixels=2;
    [loop] for(int i=0;i<(int)ghostControls.w;++i) {
        float4 event=ghostLocations[i];
        float age=event.w;
        float t=saturate(age/lifetime);
        float radius=max(.25f,event.z)*(1.0f+.32f*sqrt(max(age,0)));
        float2 delta=(worldXZ-event.xy)/radius;
        float d2=dot(delta,delta);
        [branch] if(d2<1.0f) {
            float fade=(1-t)*(1-t)*(1-smoothstep(.78f,1.0f,t));
            float core=1-d2;core*=core;
            float phase=dot(delta,float2(8.1f,6.7f))+sin(delta.x*4.3f-delta.y*5.1f)-age*2.3f;
            float filterWidth=dot(footprint,footprint)*200.0f/(radius*radius);
            float ripple=.72f+.28f*cos(phase)/(1+filterWidth);
            [branch] if(ghostEnergies[i].y>.5f) {
                float mask=(1-smoothstep(.55f,1,d2))*(1-smoothstep(.12f,1,t));
                exitMask=max(exitMask,mask*saturate(ghostEnergies[i].x));
                // Overlapping skin contacts cannot wash out the point field.
                exitVeil=max(exitVeil,core*ripple*fade*ghostEnergies[i].x*ghostEnergies[i].z);
                starEnergy=max(starEnergy,mask*ghostEnergies[i].x);
                minimumPixels=ghostEnergies[i].w;
            } else {
                // An expanding, broken luminous rim reads as a splash instead
                // of a flat blue disk. The short central flash dies first.
                float radial=sqrt(d2);
                float edgeWidth=max(.024f,sqrt(dot(footprint,footprint))/radius);
                float rimRadius=.16f+.64f*sqrt(t);
                float breakup=.5f+.5f*sin(dot(delta,float2(18.3f,-13.7f))+
                    sin(dot(delta,float2(8.4f,11.6f)))*1.8f);
                breakup=lerp(.5f,breakup,1/(1+filterWidth));
                float rim=(1-smoothstep(edgeWidth,edgeWidth*2.4f,abs(radial-rimRadius)))*
                    (1-smoothstep(.82f,1,d2));
                float flash=core*exp2(-t*13.0f);
                float splash=flash*.70f+rim*(.18f+breakup*1.05f)+core*ripple*.13f;
                light+=ghostCannonColor.rgb*(splash*fade*ghostEnergies[i].x);
            }
        }
    }
    light+=wakeLight*(1-exitMask*.78f)+ghostExitColor.rgb*exitVeil;
    light=max(light*ghostControls.x,0);
    light=light/(1+light*.08f);
    [branch] if(starEnergy>0 && ghostWakeColor.w>0 && ghostControls.x>0) {
        float stars=GhostExitStars(worldXZ,dx,dy,minimumPixels);
        float3 color=lerp(ghostExitColor.rgb,float3(.72f,.86f,1.0f),.72f);
        float3 points=color*(stars*starEnergy*ghostWakeColor.w*ghostControls.x);
        // Preserve point/veil contrast instead of compressing them together.
        light+=points/(1+points*.025f);
    }
    return light;
}
)";
