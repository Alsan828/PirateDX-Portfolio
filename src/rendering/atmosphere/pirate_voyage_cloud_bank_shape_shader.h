#pragma once
// Generated from pirate_voyage_cloud_bank_shape.inl.
inline constexpr const char* kVoyageCloudBankShape=R"VBANK(
// A stable marine inversion traps the condensate laterally. Convective
// energy opens channels through that ceiling and restores the embedded towers.
inline float BankConvection(float convection,float instability)
{
    return smoothstep(.23f,.83f,.73f*convection+.27f*instability);
}
inline float BankTowerShare(float coverage,float wet,float convection)
{
    return 1.0f-smoothstep(.32f,.98f,wet)*smoothstep(.12f,.57f,coverage)*(1.0f-convection);
}
inline float BankTransition(float wet,float convection)
{
    // wet is the existing material humidity ramp (.65 through .90 by default).
    // Leave the original broken R8 cloud field intact at moderate humidity.
    // Fully convective wet weather keeps the existing storm field.
    return wet>0.f ? max(smoothstep(.09f,.94f,wet),convection) : 0.f;
}

// Dry entrainment raises the condensation surface in patches. The two broad
// world projections follow the same wind as the cloud; the fine projection
// only loosens their margins. No new texture lookup is needed.
inline float VoyageTowerBaseDryness(float4 broad,float4 curl,float4 fine)
{
    return saturate(.50f+1.45f*(broad.y-.47f)+.81f*(curl.x-.51f)+.29f*(fine.z-.50f));
}
inline float VoyageTowerBaseStrength(float wet,float convection,float instability,float breakup)
{
    return saturate(breakup)*(1.f-smoothstep(.46f,.84f,wet))*
        (1.f-smoothstep(.33f,.64f,.65f*convection+.35f*instability));
}
inline float VoyageTowerBaseCondensate(float h,float dryness,float strength)
{
    float recess=.018f+.185f*dryness*dryness;
    float fringe=.027f+.066f*dryness;
    return lerp(1.f,smoothstep(recess-.55f*fringe,recess+fringe,h),strength);
}
inline float VoyageLocalBaseHeight(float x,float z,float height,float development,float variation)
{
    uint seed=uint(variation*255.f+.5f);
    float baseSeed=float((seed*83u+47u)&255u)/255.f;
    float base=.105f+.080f*baseSeed+.020f*x-.039f*z+.091f*(x+z)*(x-z);
    return (height-base)/lerp(.39f,.82f,development);
}
inline float VoyageGroupBaseHeight(float height,float growth,float seed)
{
    return (height-.105f-.053f*seed)/(1.13f+.59f*growth+.21f*seed);
}

inline float BankHeavyPatch(float wet,float convection,float4 region,float4 rolls)
{
    float district=smoothstep(.40f,.69f,region.y);
    float water=.67f*rolls.z+.33f*rolls.w;
    float mass=smoothstep(.52f,.82f,water);
    return district*mass*smoothstep(.67f,.98f,wet)*(1.f-convection);
}
inline float4 BankMapCoordinates(float u,float v,float windX,float windZ)
{
    float along=u*windX+v*windZ, across=v*windX-u*windZ;
    return float4(along*.21f+across*.043f+.31f,across*.33f-along*.037f+.61f,
        u*.64f+v*.12f+.17f,v*.72f-u*.19f+.42f);
}
inline float4 BankEnvelope(float coverage,float wet,float convection,float4 region,float4 rolls,float heavyPatch)
{
    float footprint=.64f*region.x+.24f*region.y+.12f*rolls.z;
    float cutoff=lerp(.85f,-.09f,smoothstep(.015f,.90f,coverage))+.13f*convection-.11f*wet;
    // As the inversion forms, only the dampest parts of a district join.
    // At saturation its original full-coverage ceiling is recovered.
    float forming=(1.f-smoothstep(.32f,.93f,wet))*(1.f-convection);
    cutoff+=.75f*forming*smoothstep(.18f,.82f,coverage);
    float patch=smoothstep(cutoff-.10f,cutoff+.15f,footprint);
    // The large hanging folds and raised patches continue from column to
    // column. Thickness varies independently of the broad base elevation.
    float base=.24f+.27f*(region.z-.5f)+.24f*(rolls.x-.5f)+.08f*(rolls.w-.5f);
    float thickness=(.24f+.29f*region.w+.21f*rolls.y+.10f*wet)*lerp(.55f,1.0f,patch);
    // Condensate collects in broad cells while the joins between them thin.
    // Patch extent stays continuous in a saturated marine inversion.
    float cell=smoothstep(.28f,.73f,.62f*footprint+.38f*region.w);
    float growth=wet*(1.f-convection)*smoothstep(.28f,.78f,coverage);
    thickness*=lerp(1.f,lerp(.62f,1.27f,cell),growth);
    float lowered=base*heavyPatch*.76f;
    base-=lowered;
    thickness+=lowered+heavyPatch*(.17f+.13f*rolls.y);
    return float4(base,thickness,patch,rolls.z);
}
inline float BankCondensate(float h,float4 bank,float4 folds)
{
    float vertical=(h-bank.x)/bank.y;
    float bottom=vertical+(folds.x-.5f)*.135f+(folds.w-.5f)*.063f;
    float top=1.0f-vertical+(folds.y-.5f)*.24f+(folds.z-.5f)*.09f;
    float material=lerp(.68f,1.0f,.44f*bank.w+.56f*folds.x);
    return bank.z*smoothstep(-.05f,.25f,bottom)*smoothstep(-.04f,.29f,top)*material;
}
inline float BankMass(float coverage,float cloudMass,float wet,float convection)
{
    return wet*smoothstep(.008f,.34f,coverage)*(.23f+.80f*cloudMass)*lerp(1.0f,.68f,convection);
}

// Outflow connects the embedded towers below their strongest shoulders.
// Its broad rise follows local condensate; the existing towers provide
// the high caps. The lit outer skin uses the same rolled shell as R8.
inline float4 VoyageStormEnvelope(float strength,float4 region,float4 rolls)
{
    float mixed=.58f*region.x+.28f*rolls.y+.14f*region.z;
    float bulge=smoothstep(.32f,.81f,mixed);
    float broken=strength+.33f*(region.w-.50f)+.19f*(rolls.z-.5f)+.10f*(bulge-.43f);
    float cover=smoothstep(.14f,.53f,broken)*smoothstep(.05f,.24f,strength);
    float base=.49f+.09f*(region.y-.5f)+.065f*(rolls.x-.5f);
    float top=.68f+.23f*strength+.23f*bulge+.13f*(rolls.y-.5f)+.07f*(region.z-.5f);
    float thickness=(top-base)*lerp(.26f,1.f,cover);
    return float4(base,thickness,cover,.67f*region.w+.33f*rolls.x);
}
inline float VoyageStormBody(float u,float z,float y,float vertical,float4 envelope,float4 folds)
{
    float under=smoothstep(-.04f,.17f,vertical+.12f*(folds.x-.5f));
    float cap=1.f;
    if(vertical>.55f){
        float x=.94f*u+.16f*(folds.x-.5f);
        float w=.94f*z+.14f*(folds.y-.5f);
        float interior=2.3f*(1.f-vertical)+.22f*(folds.y-.5f);
        float erosion=.33f*max(.52f-folds.z,0.f);
        cap=TowerRolledShell(interior,x,w,y,1.f,envelope.w,.38f*(folds.w-.5f),erosion);
    }
    return envelope.z*under*cap*(.66f+.34f*folds.w);
}

// World-space cloud districts. The grid only indexes formations. Each
// formation has its own centre, footprint, orientation and condensation base.
// Both the detailed cloud volume and the remote optical hull use these axes.
inline float4 VoyageGroupAxes(float u,float v)
{
    return float4((.8f*u+.6f*v)/2.60f+.29f,(-.6f*u+.8f*v)/2.60f+.18f,0,0);
}
inline float VoyageGroupAmount(float col,float row,float coverage,uint key)
{
    float rank=float(key&255u)/255.f;
    // Organize groups into elongated moist sectors. Neighbouring cells
    // read the same continuous field. A saturated front keeps its coverage.
    float province=.68f*TowerLayoutRegion(.57f*col+.19f*row,.91f*row-.16f*col)
                  +.32f*TowerLayoutRegion(col*1.24f,row*1.24f);
    // In partly cloudy weather a dry district gets a larger opening and its
    // moist neighbour a closer group. Full cover still spans both districts.
    float clouds=saturate(coverage+(province-.51f)*3.50f*coverage*(1.f-coverage));
    float amount=clouds*(1.50f-.43f*clouds);
    return smoothstep(.08f+.78f*rank,.20f+.78f*rank,amount);
}
inline float4 VoyageGroupPlacement(float col,float row,float coverage)
{
    uint key=TowerLayoutHash(col+53.f,row-17.f);
    return float4(.27f*(float((key>>16u)&255u)/255.f-.5f),
        .27f*(float(key>>24u)/255.f-.5f),float((key>>8u)&255u)/255.f,VoyageGroupAmount(col,row,coverage,key));
}
inline float4 VoyageGroupScale(float seed,float convection,float instability)
{
    uint key=uint(seed*255.f+.5f);
    float size=float((key*73u+19u)&255u)/255.f;
    float breadth=float((key*139u+59u)&255u)/255.f;
    float updraft=float((key*47u+131u)&255u)/255.f;
    float lift=float((key*157u+43u)&255u)/255.f;
    // Small companions generally have a shallower crown; strong local
    // updrafts can still grow narrow towers through the same condensation base.
    // Keep both the remote hull and detailed density on this world-space seed.
    float storm=saturate(.68f*convection+.32f*instability);
    float base=(.025f+.225f*lift)*(1.f-.30f*updraft*storm);
    // Winds stretch shallow fragments much more than mature updrafts.
    // Keep the base and height correlated with the group seen by distant rays.
    float mature=smoothstep(.22f,.90f,.76f*size+.24f*updraft);
    float height=.32f+.29f*mature+updraft*(.41f+(.34f+.10f*storm)*updraft);
    breadth=lerp(breadth,mature,.38f);
    size=lerp(size,mature,.61f);
    return float4(lerp(.33f,1.02f,size),lerp(.38f,.88f,breadth),base,height);
}
inline float4 VoyageGroupCoordinates(float x,float z,float seed,float wx,float wz,float4 scale)
{
    // Reconstruct the displacement in world axes before orienting this cloud.
    float dx=.8f*x-.6f*z,dz=.6f*x+.8f*z;
    float along=dx*wx+dz*wz,across=dz*wx-dx*wz;
    float turn=(seed-.5f)*1.6f,c=cos(turn),s=sin(turn);
    return float4((c*along+s*across)/scale.x,(c*across-s*along)/scale.y,0,0);
}
struct VoyageTowerCluster {float4 group;float height;};
#ifdef __cplusplus
#define VOYAGE_LAYOUT_BRANCH
#else
#define VOYAGE_LAYOUT_BRANCH [branch]
#endif
inline float VoyageGroupSupport(float4 group,float height,float growth)
{
    // Exterior of all five quadrics including the 0.34 selection margin.
    if(group.w<=0.f||abs(group.y)>.331f||group.x<-.545f||group.x>.582f)return 0.f;
    float h=(height-.105f-.053f*group.z)/(1.13f+.59f*growth+.21f*group.z);
    if(h<=0.f||h>1.04f)return 0.f;
    float x=group.x-(.036f+.04f*growth)*h*h,z=group.y;
    float deck=TowerCumulusLobe(x+.024f,z,h-.115f,.449f,.285f,.182f);
    float trunk=TowerCumulusLobe(x+.122f,z-.02f,h-.30f,.223f,.183f,.317f);
    float summit=TowerCumulusLobe(x+.153f,z+.032f-.063f*h,h-.56f-.10f*group.z,.157f,.129f,.29f);
    float shoulder=TowerCumulusLobe(x+.028f,z-.158f,h-.40f,.148f,.12f,.28f);
    float trailing=TowerCumulusLobe(x-.184f,z-.02f,h-.225f,.214f,.164f,.24f);
    return group.w*saturate(max(max(deck,trunk),max(max(summit,shoulder),trailing))+.34f);
}
inline VoyageTowerCluster VoyageTowerArrangement(float u,float v,float coverage,float wx,float wz,
    float moisture,float convection,float instability,float height)
{
    VoyageTowerCluster result;
    result.group=CloudGroupDomain(u/.68f,v/.68f,coverage,wx,wz);
    // Scale around each existing formation's centre. Shrink its support
    // before the cell seam rather than moving a density sample across it.
    float seedA=result.group.z;
    float spanA=seedA*73.f+.157f;spanA-=floor(spanA);
    float towerA=seedA*139.f+.83f;towerA-=floor(towerA);
    float shallow=1.f-smoothstep(.44f,.93f,convection);
    float openAir=shallow*(1.f-smoothstep(.78f,.98f,coverage));
    float matureA=smoothstep(.22f,.78f,.65f*spanA+.35f*towerA);
    result.group.x/=lerp(1.f,.49f+.54f*matureA,openAir);
    result.group.y/=lerp(1.f,.47f+.50f*matureA,openAir);
    float baseLift=(.17f*(spanA-.31f)+.10f*(towerA-.5f))*openAir;
    float growthA=lerp(1.f,.42f+.39f*matureA+.46f*towerA,openAir);
    result.height=.11f+(height-.11f-baseLift)/growthA;
    // The low-cover deck retains the original isolated R8 towers. When
    // there is enough condensate, new districts fill windows between them.
    float wider=smoothstep(.26f,.43f,coverage);
    VOYAGE_LAYOUT_BRANCH if(wider<=0.f)return result;
    float principalGrowth=TowerCumulusDevelopment(moisture,convection,instability,result.group.z);
    float rising=smoothstep(.46f,.94f,result.group.z)*wider*(.57f+.43f*principalGrowth);
    result.height=.11f+(result.height-.11f)/(1.f+.28f*rising);
    float4 axes=VoyageGroupAxes(u,v);
    float col=floor(axes.x+.5f),row=floor(axes.y+.5f);
    float x=axes.x-col,z=axes.y-row;
    uint key=TowerLayoutHash(col+53.f,row-17.f);
    float seed=float((key>>8u)&255u)/255.f;
    float4 size=VoyageGroupScale(seed,convection,instability);
    float groupHeight=(height-size.z)/size.w;
    float cx=x-.27f*(float((key>>16u)&255u)/255.f-.5f);
    float cz=z-.27f*(float(key>>24u)/255.f-.5f);
    float4 extra=VoyageGroupCoordinates(cx,cz,seed,wx,wz,size);
    extra.z=seed;extra.w=1.f;
    float growth=TowerCumulusDevelopment(moisture,convection,instability,seed);
    float support=VoyageGroupSupport(extra,groupHeight,growth);
    VOYAGE_LAYOUT_BRANCH if(support*wider<=.018f)return result;
    float landmark=VoyageGroupSupport(result.group,result.height,principalGrowth);
    VOYAGE_LAYOUT_BRANCH if(landmark>.45f||support*wider<=landmark+.018f)return result;
    // Evaluate the four regional hashes only for points that could actually
    // select this group. Neither the seed nor its geometric support uses them.
    float rim=1.f-smoothstep(.425f,.499f,max(abs(x),abs(z)));
    extra.w=VoyageGroupAmount(col,row,coverage,key)*rim*wider;
    if(support*extra.w>landmark+.018f) {
        result.group=extra;result.height=groupHeight;
    }
    return result;
}
#undef VOYAGE_LAYOUT_BRANCH

)VBANK"
R"VBANK(
Texture2D<float> voyageStormOutflow : register(t93);

float VoyageStormFootprint(float2 xz)
{
    float extent=weatherFieldWorldParams.x+3800.f;
    float2 fieldUv=clamp(.5f+.5f*xz/extent,.5f/48.f,1.f-.5f/48.f);
    return voyageStormOutflow.SampleLevel(weatherFieldSampler,fieldUv,0);
}
float4 VoyageStormColumn(float2 uv,float level,float strength)
{
    float2 wind=LowCloudWindDirection();
    float4 map=BankMapCoordinates(uv.x,uv.y,wind.x,wind.y);
    float4 region=cloudHeightNoise.SampleLevel(cloudNoiseSampler,map.xy,level);
    float4 rolls=cloudHeightNoise.SampleLevel(cloudNoiseSampler,map.zw,level);
    return VoyageStormEnvelope(strength,region,rolls);
}

// From well below condensation, rain obscures a tenuous outflow seen
// edge-on. Nearby original heads keep their own opacity and illumination.
float VoyageStormLowViewWeight(float3 eye,float elevation)
{
    float2 bounds=CloudLayerBounds();
    float below=smoothstep(.03f,.28f,(bounds.x-eye.y)/max(bounds.y-bounds.x,1.f));
    float rain=smoothstep(.17f,.52f,atmosphereSkyParams3.y);
    float grazing=1.f-smoothstep(.24f,.43f,elevation);
    return 1.f-below*rain*grazing;
}

void VoyageStormDensity(float bridgeWeight,float3 p,float footprint,float2 lodOverride,float2 bounds,
    float distanceWeight,inout float density,inout float height,inout float4 structure,inout float4 relief)
{
    float depth=bounds.y-bounds.x,h=(p.y-bounds.x)/depth;
    [branch] if(h<.40f || h>2.03f)return;
    float forcing=VoyageStormFootprint(p.xz);
    [branch] if(forcing<.035f)return;
    float scale=cloudUnifiedGeometry.y;
    float2 uv=(p.xz-lowCloudWindParams.xy*56.f)/scale;
    float level=lodOverride.x>=0.f ? lodOverride.x : CloudNoiseLod(log2(max(1.f,footprint*192.f/scale)));
    float4 envelope=VoyageStormColumn(uv,level,forcing);
    float v=(h-envelope.x)/envelope.y;
    [branch] if(envelope.z<=0.f || v<-.14f || v>1.20f)return;
    float detail=lodOverride.y>=0.f ? lodOverride.y : CloudNoiseLod(log2(max(1.f,footprint*550.f/scale)));
    float y=h*depth/scale;
    float2 detailUv=float2(1.83f*uv.x+.31f*uv.y+.87f*y,2.04f*uv.y-.23f*uv.x-1.31f*y);
    float4 folds=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,detailUv,detail);
    float body=VoyageStormBody(uv.x,uv.y,y,v,envelope,folds);
    float candidate=body*.83f*volumetricCloudParams0.z*cloudMaterialShape1.z*distanceWeight;
    if(bridgeWeight<1.f)candidate*=bridgeWeight;
    if(candidate>density){
        density=candidate;height=saturate(v);
        structure=float4(envelope.w,folds.x,height,1.f)*body;
        relief=float4(body*depth*.13f,level,detail,v>.57f ? -1.f : -2.f);
    }
}

// Deposit the low-frequency chord in the same optical integration as remote
// cumuli. Evaluate at the part of the chord near the outflow, not at the
// middle of the complete tile, which may be kilometres away from the storm.
float3 VoyageStormChord(float3 origin,float3 ray,float t,float next,float h0,float h1,float scale)
{
    float low=min(h0,h1),high=max(h0,h1);
    if(low>2.03f || high<.40f)return 0.f;
    float slope=h1-h0;
    float fraction=abs(slope)>.001f ? saturate((.91f-h0)/slope) : .5f;
    float2 xz=origin.xz+ray.xz*lerp(t,next,fraction);
    float forcing=VoyageStormFootprint(xz);
    if(forcing<.035f)return 0.f;
    float2 uv=(xz-lowCloudWindParams.xy*56.f)/scale;
    float4 envelope=VoyageStormColumn(uv,2.f,forcing);
    float lo=envelope.x+.045f*envelope.y,hi=envelope.x+.93f*envelope.y;
    float left=max(low,lo),right=min(high,hi);
    if(left>=right && abs(slope)>.001f)return 0.f;
    float v=(h0-envelope.x)/envelope.y;
    float inside=abs(slope)>.001f ? saturate((right-left)/abs(slope)) :
        smoothstep(-.04f,.16f,v)*(1.f-smoothstep(.78f,1.04f,v));
    float chordCenter=abs(slope)>.001f ? saturate(((left+right)*.5f-h0)/slope) : .5f;
    return float3(.68f*envelope.z*inside,.44f+.39f*envelope.w,chordCenter);
}
)VBANK";
