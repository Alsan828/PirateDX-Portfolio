#pragma once

// Pixel-only artwork. Palette alpha 0..2 carries illustration controls;
// alpha 3 remains owned by long-wave normals. Signed body alpha preserves
// the original custom-body flag while abs(alpha)-1 carries foam strength.
inline constexpr const char* kOceanIllustrationShader = R"(
float OceanArtFoamStrength()
{
    return clamp(abs(waterBodyColor.w)-1.0f,0.0f,2.0f)*saturate(waterLookAccents.z);
}
float3 OceanArtStampRandom(float2 cell)
{
    float3 h=frac(cell.xyx*float3(.1031f,.1030f,.0973f));
    h+=dot(h,h.yxz+33.33f);
    return frac((h.xxy+h.yzz)*h.zyx);
}
float3 OceanPrintLayer(float2 p,float height,float footprint,bool woodcut)
{
    // Warp material-space marks with the actual wave relief. There is no
    // independent animation clock, so the artwork cannot slide over a wave.
    float bend=sin(p.x*.73f+height*.35f)*.32f+sin(p.x*1.43f-p.y*.19f)*.13f;
    float phase=p.y*.61f+bend+height*.16f;
    float frequency=woodcut?2.7f:1.0f;
    float linePhase=phase*frequency+sin(phase*1.37f+p.x*.19f)*.16f;
    float aa=max(fwidth(linePhase)*.65f,.008f);
    float lineDistance=abs(frac(linePhase+.5f)-.5f);
    float stroke=1-smoothstep(.024f,.050f+aa,lineDistance);
    float dash=smoothstep(-.30f,.40f,sin(p.x*1.31f+phase*.28f));
    float lineResolved=1-smoothstep(.12f,.44f,max(footprint*frequency,fwidth(linePhase)));

    // Each stamp has a different lean, width and curvature. The empty margin
    // uses the original cell coordinates, before jitter/flip, so neighbouring
    // stamps always meet through zero and never expose a rectangular seam.
    float2 stamp=float2(p.x*.27f,p.y*.32f)+float2(bend*.17f,height*.035f);
    float2 cell=floor(stamp);
    float2 local=frac(stamp)-.5f;
    float3 random=OceanArtStampRandom(cell);
    float margin=1-smoothstep(.34f,.49f,max(abs(local.x),abs(local.y)));
    float2 q=local-(random.xy-.5f)*.20f;
    q.x+=q.y*(random.z-.5f)*.7f;
    q.x*=random.x<.5f?-1.0f:1.0f;
    q/=lerp(.80f,1.16f,random.z);
    q.y*=lerp(.88f,1.24f,random.y);
    float stampFootprint=max(length(ddx(stamp)),length(ddy(stamp)));
    float stampAA=max(stampFootprint*1.05f,.006f);
    float stampResolved=1-smoothstep(.16f,.48f,stampFootprint);
    float mark=0;
    if(woodcut) {
        float angle=atan2(q.y,dot(q,q)<1e-10f?1e-5f:q.x);
        float radius=length(q);
        float curlRadius=.055f+random.y*.04f+lerp(.030f,.047f,random.z)*(angle+3.14159265f);
        float curlDistance=abs(radius-curlRadius);
        float taper=smoothstep(-2.9f,-1.8f,angle)*(1-smoothstep(1.7f,2.95f,angle));
        mark=(1-smoothstep(.012f,.023f+stampAA,curlDistance))*taper;
    } else {
        // Cel highlights are tapered open arcs, not the woodcut's spirals.
        // A sparse second lip gives some arcs a broken double-brush shape.
        float taper=1-smoothstep(.19f,.39f,abs(q.x));
        float arc=q.y+.10f-(.45f+random.z*.55f)*q.x*q.x;
        float width=lerp(.012f,.045f,taper);
        float mainArc=1-smoothstep(width,width+stampAA,abs(arc));
        float secondArc=(1-smoothstep(.009f,.018f+stampAA,abs(arc+.095f)))*
            smoothstep(.55f,.82f,random.y)*smoothstep(-.21f,.0f,q.x);
        mark=max(mainArc,secondArc*.65f)*taper;
    }
    mark*=margin*stampResolved;
    stroke*=dash*lineResolved;
    return float3(woodcut?max(stroke*.90f,mark*.78f):max(stroke*.24f,mark*.48f),
        woodcut?max(mark,stroke*.34f):max(mark,stroke*.30f),max(lineResolved,stampResolved));
}
float3 OceanIllustrationPattern(float2 worldXZ,float height,float distanceToEye,bool woodcut)
{
    float2 along=normalize(oceanFlowParams.zw+float2(.001f,0));
    float2 across=float2(along.y,-along.x);
    float scale=max(waterLookAccents.w,.25f)*3.0f;
    float2 p=float2(dot(worldXZ,across),dot(worldXZ,along))/scale;
    float footprint=max(length(ddx(p)),length(ddy(p)));
    float3 fine=OceanPrintLayer(p,height/scale,footprint,woodcut);
    // Offset and skew the broad layer instead of repeating the same stamp at
    // an exact four-times scale. Its direction still follows the same swell.
    float2 broadP=float2(p.x*.23f+p.y*.037f,p.y*.28f-p.x*.021f)+float2(13.7f,-7.9f);
    float3 broad=OceanPrintLayer(broadP,height/(scale*4),footprint*.31f,woodcut);
    // Broad marks survive after the fine engraving becomes subpixel. Palette
    // identity is never faded out with distance; shared fog handles the horizon.
    float broadWeight=lerp(woodcut?.46f:.65f,1.0f,1-fine.z);
    return float3(max(fine.x,broad.x*broadWeight),max(fine.y,broad.y*broadWeight),max(fine.z,broad.z));
}
float3 OceanIllustratedReflection(float3 color,bool woodcut)
{
    float e=max(dot(color,float3(.30f,.59f,.11f)),0);
    float aa=max(fwidth(e)*.65f,.008f);
    float value=.12f*smoothstep(.055f-aa,.055f+aa,e)+
        .25f*smoothstep(.22f-aa,.22f+aa,e)+.38f*smoothstep(.52f-aa,.52f+aa,e)+max(e-.85f,0)*.55f;
    float3 shaped=color*(value/max(e,.0001f));
    return lerp(color,shaped,saturate(waterLookAccents.z)*saturate(waterStylePalette[0].w)*(woodcut?.90f:.78f));
}
float3 OceanIllustratedHighlight(float3 radiance,float3 pattern,bool woodcut)
{
    float energy=max(dot(radiance,float3(.30f,.59f,.11f)),0);
    float aa=max(fwidth(energy)*.65f,.008f);
    float stepped=.14f*smoothstep(.028f-aa,.028f+aa,energy)+
        .42f*smoothstep(.14f-aa,.14f+aa,energy)+max(energy-.48f,0);
    float brush=woodcut?lerp(.62f,1.0f,pattern.y)*(1-pattern.x*.18f):lerp(.68f,1.0f,pattern.y);
    float breakup=lerp(1,brush,pattern.z);
    // Zero radiance remains zero; caller still applies direct sun occlusion.
    float3 shaped=radiance*(stepped/max(energy,.0001f))*breakup;
    return lerp(radiance,shaped,saturate(waterLookAccents.z));
}
float OceanArtIllumination()
{
    return saturate(dot(skyColor.rgb,float3(.30f,.59f,.11f))*2.0f+sunColorIntensity.a*.32f);
}
float3 OceanPaintPattern(float2 worldXZ,float height,bool graphic)
{
    float2 along=normalize(oceanFlowParams.zw+float2(.001f,0));
    float2 across=float2(along.y,-along.x);
    float scale=max(waterLookAccents.w,.25f)*4.0f;
    float2 p=float2(dot(worldXZ,across),dot(worldXZ,along))/scale;
    float footprint=max(length(ddx(p)),length(ddy(p)));
    float broad=Noise2D(float2(p.x*.42f,p.y*1.18f+height*.06f));
    float resolved=1-smoothstep(.18f,.65f,footprint);
    if(graphic) {
        // Two irregularly valued triangles per material-space cell. Blend
        // cell rims towards a continuous field before minification can alias.
        float2 cell=floor(p),q=frac(p);
        float3 random=OceanArtStampRandom(cell+float2(31.7f,-9.3f));
        float diagonal=q.x+q.y-1;
        float triangleBlend=smoothstep(-max(footprint,.012f),max(footprint,.012f),diagonal);
        float facet=lerp(random.x,random.y,triangleBlend);
        float rim=min(min(q.x,1-q.x),min(q.y,1-q.y));
        facet=lerp(broad,facet,smoothstep(0,max(footprint*1.3f,.015f),rim)*resolved);
        return float3(facet,0,resolved);
    }
    // Broad gouache strokes follow the swell; fine bristle marks only disturb
    // their interiors. Both scales are anchored to the wave material domain.
    float2 brushP=float2(p.x*.72f,p.y*2.4f+sin(p.x*.8f)*.25f+height*.12f);
    float brush=Noise2D(brushP)*.68f+Noise2D(brushP*float2(.47f,1.8f)+13.7f)*.32f;
    float bristlePhase=p.y*14.0f+Noise2D(p*.7f)*2.2f+height*.17f;
    float bristles=sin(bristlePhase)*.5f+.5f;
    float bristleFade=1-smoothstep(.6f,2.1f,fwidth(bristlePhase));
    float stroke=smoothstep(.38f,.68f,brush)*lerp(.72f,1,bristles*bristleFade);
    return float3(lerp(broad,brush,resolved*.72f),stroke*resolved,resolved);
}
float3 OceanGraphicNormal(float3 normal)
{
    float2 slope=normal.xz*5.0f;
    float2 footprint=fwidth(slope);
    float2 aa=min(.49f,max(footprint*.7f,lerp(.24f,.045f,saturate(waterStylePalette[1].w))));
    float2 snapped=(floor(slope)+smoothstep(.5f-aa,.5f+aa,frac(slope)))/5.0f;
    float resolved=1-smoothstep(.5f,1.5f,max(footprint.x,footprint.y));
    return normalize(lerp(normal,float3(snapped,max(normal.y,.16f)),resolved));
}
float3 OceanPaintedReflection(float3 color,bool graphic)
{
    [branch] if(waterLookAccents.z<=0) return color;
    float energy=max(dot(color,float3(.30f,.59f,.11f)),0);
    float aa=max(fwidth(energy)*.7f,.02f);
    float level=.11f*smoothstep(.07f-aa,.07f+aa,energy)+
        .25f*smoothstep(.28f-aa,.28f+aa,energy)+.40f*smoothstep(.62f-aa,.62f+aa,energy);
    float shaped=graphic?level+max(energy-.9f,0)*.7f:energy/(1+energy*.32f);
    return lerp(color,color*(shaped/max(energy,.0001f)),
        saturate(waterLookAccents.z)*(graphic?.72f:.55f));
}
float3 ApplyPaintedOceanGrade(float3 color,float3 pattern,float3 normal,
    float macroHeight,float bodyShadow,bool graphic)
{
    float luminance=max(dot(color,float3(.30f,.59f,.11f)),0);
    float2 axis=normalize(sunDirection.xz+oceanFlowParams.zw*.3f+float2(.001f,0));
    float marks=clamp(waterStylePalette[2].w,0,2);
    float tone=saturate(.48f+dot(normal.xz,axis)*2.4f+clamp(macroHeight,-1.5f,1.5f)*.13f+
        (pattern.x-.5f)*(graphic?.34f:.42f)*marks);
    float aa=max(fwidth(tone)*.7f,lerp(.19f,.012f,saturate(waterStylePalette[1].w)));
    float lower=smoothstep(.33f-aa,.33f+aa,tone);
    float upper=smoothstep(.69f-aa,.69f+aa,tone);
    float3 dark=WaterBodyPaletteColor(waterStylePalette[0].rgb);
    float3 middle=WaterBodyPaletteColor(waterStylePalette[1].rgb);
    float3 light=WaterBodyPaletteColor(waterStylePalette[2].rgb);
    float3 palette=lerp(lerp(dark,middle,lower),light,upper);
    float illumination=OceanArtIllumination()*smoothstep(0,.028f,luminance)*bodyShadow;
    float3 painted=palette*illumination;
    if(!graphic) {
        float brush=pattern.y*smoothstep(.36f,.86f,tone)*marks;
        painted=lerp(painted,lerp(light,waterStylePalette[3].rgb,.14f)*illumination,saturate(brush*.42f));
        painted*=1+(pattern.x-.5f)*marks*.18f;
    }
    // Preserve real reflected silhouettes without erasing the palette bands.
    painted=lerp(painted,color,graphic?.13f:.22f)+max(color-1,0)*.65f;
    return lerp(color,painted,saturate(waterLookAccents.z)*saturate(waterStylePalette[0].w));
}
float OceanPaintedFoam(float original,float3 pattern,bool graphic)
{
    original=saturate(original);
    float strength=OceanArtFoamStrength();
    [branch] if(strength<=0) return original;
    float aa=max(fwidth(original)*.7f,.018f);
    float edge=(graphic?.10f:lerp(.045f,.17f,pattern.x))/max(strength,1);
    float shape=smoothstep(edge-aa,edge+aa,original)*smoothstep(0,.025f,original);
    if(!graphic)shape*=lerp(.65f,1.0f,pattern.y);
    // No new foam is generated outside an existing nonzero foam carrier.
    return lerp(original,saturate(shape*(1+max(strength-1,0)*.25f)),saturate(strength));
}
float3 ApplyIllustratedOceanGrade(float3 color,float3 pattern,float3 normal,
    float macroHeight,float bodyShadow,bool woodcut)
{
    float luminance=max(dot(color,float3(.30f,.59f,.11f)),0);
    float2 lightingAxis=normalize(sunDirection.xz+oceanFlowParams.zw*.25f+float2(.001f,0));
    float facing=dot(normal.xz,lightingAxis);
    float tone=saturate(.48f+facing*2.8f+clamp(macroHeight,-1.5f,1.5f)*.13f+
        (luminance/(luminance+.22f)-.5f)*.24f);
    float hardness=saturate(waterStylePalette[1].w);
    float aa=max(fwidth(tone)*.6f,lerp(.14f,.009f,hardness));
    float lower=smoothstep(.34f-aa,.34f+aa,tone);
    float upper=smoothstep(.66f-aa,.66f+aa,tone);
    float3 dark=WaterBodyPaletteColor(waterStylePalette[0].rgb);
    float3 middle=WaterBodyPaletteColor(waterStylePalette[1].rgb);
    float3 light=WaterBodyPaletteColor(waterStylePalette[2].rgb);
    float3 paper=WaterBodyPaletteColor(waterStylePalette[3].rgb);
    float3 bands=lerp(lerp(dark,middle,lower),light,upper);
    // Lighting is a shared envelope, never a per-band normalization that
    // restores the original continuous gradients. No emissive night floor.
    float illumination=OceanArtIllumination()*smoothstep(0,.028f,luminance)*bodyShadow;
    float3 painted=bands*illumination;
    float contourDistance=min(abs(tone-.34f),abs(tone-.66f));
    float contourAA=max(fwidth(tone)*.6f,.008f);
    float outline=1-smoothstep(.012f,.026f+contourAA,contourDistance);
    float strokes=clamp(waterStylePalette[2].w,0,2)*saturate(waterLookAccents.z);
    if(woodcut) {
        float ink=saturate(pattern.x*(.52f+(1-upper)*.24f)+outline*.72f);
        painted=lerp(painted,dark*illumination*.44f,saturate(ink*strokes));
        float engraving=pattern.y*upper*.35f*strokes;
        painted=lerp(painted,light*illumination*1.25f,saturate(engraving));
    } else {
        painted=lerp(painted,dark*illumination*.8f,outline*.20f*saturate(strokes));
        float ribbon=pattern.y*smoothstep(.45f,.82f,tone)*strokes;
        painted=lerp(painted,lerp(light,paper,.36f)*illumination,saturate(ribbon*.65f));
    }
    // Retain a small contribution from actual reflected silhouettes plus HDR
    // light excess. Their resolution, hit tests and texture reads are unchanged.
    painted=lerp(painted,color,woodcut?.10f:.16f)+max(color-1.0f,0)*.65f;
    return lerp(color,painted,saturate(waterLookAccents.z)*saturate(waterStylePalette[0].w));
}
float OceanIllustratedFoam(float mask,float3 pattern,bool woodcut)
{
    float original=saturate(mask);
    float aa=max(fwidth(original)*.6f,.015f);
    float threshold=woodcut?.105f:.075f;
    float flat=smoothstep(threshold-aa,threshold+aa,original)*smoothstep(0,.025f,original);
    // Carve only the opaque interior: edges keep their stable silhouette,
    // while white curls bridge the ink channels instead of becoming noise.
    float interior=smoothstep(.20f,.65f,original);
    float cuts=smoothstep(.20f,.80f,pattern.x)*(1-pattern.y*.62f)*interior;
    float holes=1-cuts*(woodcut?.68f:.26f);
    float shaped=saturate(flat*holes+original*.06f);
    return saturate(lerp(original,shaped,saturate(OceanArtFoamStrength())));
}
float OceanIllustratedCrest(float lip,float shoulder,float3 pattern,bool woodcut)
{
    // Authored relief follows the real crest/shoulder, including quiet water.
    // Existing whitewater toggles, land/depth masks and wake sweep apply outside.
    float carrier=max(lip,shoulder*(woodcut?.86f:.60f));
    float aa=max(fwidth(carrier)*.65f,.02f);
    float crest=smoothstep(.12f-aa,.30f+aa,carrier)*smoothstep(0,.035f,carrier);
    float core=smoothstep(.22f,.70f,carrier);
    float cuts=pattern.x*(1-pattern.y*.65f)*core;
    float shape=woodcut?(.58f+.42f*pattern.y)*(1-cuts*.48f):(.82f+.18f*pattern.y)*(1-cuts*.15f);
    return saturate(crest*shape*OceanArtFoamStrength());
}
float3 OceanIllustratedFoamColor(float foamLight)
{
    return max(waterStylePalette[3].rgb,0)*OceanArtIllumination()*lerp(.9f,1.18f,foamLight);
}
)";
