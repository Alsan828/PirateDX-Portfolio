#pragma once

inline constexpr const char* kInkWashWaterShader = R"INK_WASH(
float InkWashHash(float2 cell)
{
    float3 p=frac(float3(cell.xyx)*.1031f);
    p+=dot(p,p.yzx+33.33f);
    return frac((p.x+p.y)*p.z);
}

float InkWashNoise(float2 uv)
{
    float2 cell=floor(uv);
    float2 f=frac(uv);
    f=f*f*(3-2*f);
    float lower=lerp(InkWashHash(cell),InkWashHash(cell+float2(1,0)),f.x);
    float upper=lerp(InkWashHash(cell+float2(0,1)),InkWashHash(cell+1),f.x);
    return lerp(lower,upper,f.y);
}

float InkWashFilteredNoise(float2 uv,float footprint)
{
    return lerp(InkWashNoise(uv),.5f,smoothstep(.24f,.82f,footprint));
}

// A wet stain and its pooled pigment expand from the actual water contact.
float2 InkWashEventMarks(float2 worldXZ,float pixelSpan)
{
    float2 marks=0;
    [loop] for(int i=0;i<(int)ghostControls.w;++i)
    {
        float4 location=ghostLocations[i];
        float2 delta=worldXZ-location.xy;
        bool bodyExit=ghostEnergies[i].y>.5f;
        float age=saturate(location.w/max(ghostControls.z,.5f));
        float extent=location.z*lerp(bodyExit?.85f:.75f,1.04f,smoothstep(0,.45f,age));
        float margin=clamp(pixelSpan/max(extent,.1f),.025f,.22f);
        if(dot(delta,delta)>extent*extent*2.25f)continue;
        float2 p=delta/max(extent,.1f);
        float r=length(p);
        float torn=InkWashFilteredNoise(p*3.6f+location.xy*.19f,margin*3.6f);
        float lobes=(p.x*p.x-p.y*p.y)/max(r*r,.04f);
        float raggedRadius=r+(torn-.5f)*(bodyExit?.50f:.32f)+lobes*.13f;
        float opacity=saturate(ghostEnergies[i].x)*(1-smoothstep(.29f,1.0f,age))*
            (1-smoothstep(1.12f,1.48f,r));
        float softEdge=.10f+inkMaterial.w*.19f+margin;
        float stain=1-smoothstep(.86f-softEdge,1.03f+margin,raggedRadius);
        float rim=1-smoothstep(.045f,.17f+margin,abs(raggedRadius-(bodyExit?.69f:.86f)));
        float pooledRim=rim*smoothstep(.28f,.68f,torn);
        float freshCenter=(1-smoothstep(.12f,.46f,raggedRadius))*(1-smoothstep(.05f,.36f,age));
        float pooled=bodyExit?pooledRim:max(freshCenter,pooledRim*.72f);
        marks=max(marks,float2(stain,pooled)*opacity);
    }
    return marks;
}

float2 InkWashDepositedStrokes(float2 worldXZ,float pixelSpan)
{
    float2 marks=0;
    [loop] for(int i=0;i<(int)inkStampControls.x;++i)
    {
        float4 location=inkStampLocations[i];
        float4 shape=inkStampShapes[i];
        float2 delta=worldXZ-location.xy;
        float reach=shape.z+location.z*1.5f;
        if(dot(delta,delta)>reach*reach)continue;
        float along=clamp(dot(delta,shape.xy),-shape.z,shape.z);
        float2 offset=delta-shape.xy*along;
        float age=saturate(location.w/max(ghostControls.z,.5f));
        float width=location.z*lerp(1.0f,1.12f,smoothstep(0,.36f,age));
        float margin=clamp(pixelSpan/max(width,.1f),.025f,.24f);
        float edge=length(offset)/max(width,.1f);
        float feather=lerp(.12f,.25f,saturate(inkMaterial.w))+margin;
        float wash=1-smoothstep(1-feather,1.06f+margin,edge);
        float core=1-smoothstep(.30f,.76f+margin,edge);
        float opacity=saturate(shape.w)*(1-smoothstep(.34f,1.0f,age));
        marks=max(marks,float2(wash*.82f,core*.76f)*opacity);
    }
    return marks;
}

float3 ApplyInkWashWater(float3 base,float2 materialXZ,float2 worldXZ,
    float2 macroSlope,float macroHeight,float crest,float distanceToEye,
    float shadow,float3 wakeMasks,float waveFoam)
{
    float distant=smoothstep(130.0f,960.0f,distanceToEye);
    float light=OceanArtIllumination();
    float daylight=smoothstep(-.12f,.16f,sunDirection.y);
    float paperLight=lerp(max(.055f,light*.77f),lerp(1.04f,1.19f,light),daylight);
    float paperShadow=lerp(.88f,1.0f,saturate((shadow-.38f)/.62f));
    float3 paperColor=waterStylePalette[2].rgb;
    float3 diluteInk=waterStylePalette[1].rgb;
    float3 denseInk=waterStylePalette[0].rgb;
    float3 dryPaper=waterStylePalette[3].rgb;
    float2 worldDx=ddx(worldXZ);
    float2 worldDy=ddy(worldXZ);
    float pixelSpan=max(length(worldDx),length(worldDy));

    // Only real surface disturbances can put pigment on the paper.
    float steepness=length(macroSlope);
    float paperReserve=saturate(inkMaterial.x);
    float slopeStart=lerp(.006f,.034f,paperReserve);
    float face=smoothstep(slopeStart,slopeStart+.048f,steepness);
    float raisedFace=face*smoothstep(-.13f,.38f,macroHeight);
    float waveSupport=max(raisedFace*.60f,max(crest,waveFoam));
    float3 wake=saturate(wakeMasks*ghostControls.y);
    float wakeSupport=max(wake.x,max(wake.y,wake.z));

    float2 direction=normalize(oceanFlowParams.zw+float2(.001f,.0003f));
    float2 across=float2(direction.y,-direction.x);
    float2 uv=float2(dot(materialXZ,across)*.35f,dot(materialXZ,direction)*1.16f)/
        max(inkMaterial.z,4.0f);
    float footprint=max(length(ddx(uv)),length(ddy(uv)));
    float nearDetail=inkDetail.w*(1-distant);
    float fibreFilter=1-smoothstep(.004f,.017f,footprint);
    float3 sheet=paperColor;
    [branch] if(inkDetail.y*nearDetail*fibreFilter>.001f)
    {
        float fibre=InkWashNoise(uv*float2(31,47));
        sheet*=1+(fibre-.5f)*inkDetail.y*nearDetail*fibreFilter;
    }

    float2 eventMarks=InkWashEventMarks(worldXZ,pixelSpan);
    float2 deposits=InkWashDepositedStrokes(worldXZ,pixelSpan);
    eventMarks=max(eventMarks,deposits);
    float3 body=sheet;
    [branch] if(max(max(waveSupport,wakeSupport),eventMarks.x)>0)
    {
        float bend=InkWashFilteredNoise(uv*float2(1.28f,.56f)+float2(8.3f,3.7f),footprint*1.28f)-.5f;
        float2 bent=uv+float2(bend*.24f,bend*.86f);
        float broad=InkWashFilteredNoise(bent,footprint*1.45f);
        float bleed=InkWashFilteredNoise(bent*float2(1.65f,3.1f)+6.1f,footprint*3.8f);
        float wet=saturate(inkMaterial.w);
        float density=max(inkMaterial.y,0);

        // The wave face carries diluted ink. The wake centre and its narrow
        // filaments deposit dark ink, with a softer stain in the older wake.
        float waveWash=waveSupport*(.34f+.66f*broad);
        float wavePool=max(crest,waveFoam*.55f)*smoothstep(.27f,.70f,bleed)*.60f;
        float wakeCore=smoothstep(.025f,.52f,max(wake.x,wake.z*.82f));
        float wakeBleed=smoothstep(lerp(.065f,.025f,wet),lerp(.51f,.34f,wet),
            max(wake.y,wake.x*.73f))*(.61f+.39f*bleed);
        float wash=max(max(waveWash*.65f,wakeBleed),eventMarks.x*.75f);
        float pooled=max(max(wavePool,wakeCore),eventMarks.y);

        wash=saturate(wash*(.48f+density*.55f))*lerp(1.0f,.21f,distant);
        pooled=saturate(pooled*density)*lerp(1.0f,.065f,distant);
        body=lerp(lerp(sheet,diluteInk,wash),denseInk,pooled);

        // Dry-brush gaps expose the paper only inside deposited ink.
        float dryFilter=1-smoothstep(.012f,.047f,footprint);
        float dryStrength=nearDetail*dryFilter*inkDetail.x;
        [branch] if(dryStrength>.001f)
        {
            float bristles=InkWashNoise(bent*float2(3.0f,23.0f)+4.7f);
            float breaks=smoothstep(.59f,.86f,bristles)*dryStrength;
            body=lerp(body,dryPaper,breaks*max(wavePool,wakeCore*.29f)*.78f);
        }
        float sourceLuminance=dot(max(base,0),float3(.2126f,.7152f,.0722f));
        body=lerp(body,sourceLuminance.xxx/max(paperLight,.055f),
            saturate(inkDetail.z)*max(wash,pooled)*.38f);
    }
    return lerp(base,max(body*paperLight*paperShadow,0),saturate(ghostControls.x));
}
)INK_WASH";
