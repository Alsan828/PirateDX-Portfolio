#pragma once
// Generated from pirate_unified_cloud_shape.inl.
inline constexpr const char* kCloudVolumeShapeShader = R"CVSHAPE(
float UnifiedCloudShape(float h, float coverage, float moisture,
    float4 plane, float4 elevation, float4 detail, float4 geometry, float4 humidity,
    float4 shape, float4 materialShape0, float4 materialShape1, float4 refinement)
{
    if (h <= 0.0f || h >= 1.0f || coverage <= 0.0f) return 0.0f;
    float wet = smoothstep(humidity.x, humidity.y, moisture);
    float threshold = lerp(.72f - .38f * coverage,
        .12f + .35f * (1.0f - humidity.w), wet) + materialShape0.x;
    float a = saturate((plane.x - threshold) / max(1.0f - threshold, .1f));
    float b = saturate((plane.y - threshold) / max(1.0f - threshold, .1f));
    a = lerp(a * 1.8f, lerp(a * 1.8f, .52f + .48f * plane.x, humidity.w), wet);
    b = lerp(b * 1.8f, lerp(b * 1.8f, .52f + .48f * plane.y, humidity.w), wet);
    float centerA = .5f - shape.y * .5f + (elevation.x - .5f) * .32f * geometry.z;
    float centerB = .5f + shape.y * .5f + (elevation.y - .5f) * .32f * geometry.z;
    centerA = lerp(centerA, .5f + (elevation.x - .5f) * .16f * geometry.z, wet);
    centerB = lerp(centerB, .5f + (elevation.y - .5f) * .16f * geometry.z, wet);
    float radiusA = lerp(geometry.w * (.35f + .35f * elevation.z),
        humidity.z * (.36f + .14f * elevation.z), wet);
    float radiusB = lerp(geometry.w * (.35f + .35f * elevation.w),
        humidity.z * (.36f + .14f * elevation.w), wet);
    radiusA = min(radiusA, min(centerA, 1.0f - centerA) * .95f);
    radiusB = min(radiusB, min(centerB, 1.0f - centerB) * .95f);
    float zA = (h - centerA) / max(radiusA, .01f);
    float zB = (h - centerB) / max(radiusB, .01f);
    float relief = shape.w * materialShape0.w;
    float edgeA = ((plane.z - .5f) * 2.0f + (detail.x - .5f) * 3.0f) * relief;
    float edgeB = ((plane.w - .5f) * 2.0f + (detail.y - .5f) * 3.0f) * relief;
    float interiorA = a - zA * zA + edgeA * saturate(a * 4.0f);
    float interiorB = b - zB * zB + edgeB * saturate(b * 4.0f);
    float erosion = max(0.0f, .58f - detail.z + materialShape1.x) * .90f * materialShape1.y;
    erosion += max(0.0f, .50f - detail.w + materialShape1.x) * .35f * materialShape1.y;
    float erosionA = lerp(1.0f, .60f + .80f * smoothstep(-.60f, .80f, zA), refinement.y);
    float erosionB = lerp(1.0f, .60f + .80f * smoothstep(-.60f, .80f, zB), refinement.y);
    interiorA -= erosion * erosionA * (1.0f - smoothstep(.08f, .60f, interiorA));
    interiorB -= erosion * erosionB * (1.0f - smoothstep(.08f, .60f, interiorB));
    float softness = max(shape.z, .02f);
    float densityA = lerp(smoothstep(0.0f, softness, interiorA), 1.0f, refinement.z) *
        saturate(interiorA * materialShape0.y);
    float densityB = lerp(smoothstep(0.0f, softness, interiorB), 1.0f, refinement.z) *
        saturate(interiorB * materialShape0.y);
    float envelope = smoothstep(0.0f, .025f, h) * smoothstep(0.0f, .025f, 1.0f - h);
    return max(densityA, densityB * shape.x) * envelope * lerp(1.0f, .62f, wet);
}

inline float CloudInkValue(float4 ink,float original,float cumulus,float broken,float wisps,float storm)
{
    return original*(1.0f-ink.x-ink.y-ink.z-ink.w)+
        ink.x*cumulus+ink.y*broken+ink.z*wisps+ink.w*storm;
}
inline float CloudInkShape(float h,float coverage,float moisture,float4 plane,float4 elevation,float4 detail,
    float4 geometry,float4 humidity,float4 shape,float4 shape0,float4 shape1,float4 refinement,float4 ink)
{
    if(ink.x+ink.y+ink.z+ink.w<=0.0f)
        return UnifiedCloudShape(h,coverage,moisture,plane,elevation,detail,geometry,humidity,shape,shape0,shape1,refinement);
    geometry.z=CloudInkValue(ink,geometry.z,.55f,.85f,.35f,.50f);
    geometry.w=CloudInkValue(ink,geometry.w,.68f,.33f,.22f,.85f);
    humidity.z=CloudInkValue(ink,humidity.z,.62f,.33f,.22f,.88f);
    humidity.w=CloudInkValue(ink,humidity.w,.10f,.20f,.0f,.82f);
    shape.x=CloudInkValue(ink,shape.x,.90f,.55f,.65f,.95f);
    shape.y=CloudInkValue(ink,shape.y,.14f,.45f,.12f,.08f);
    shape.z=CloudInkValue(ink,shape.z,.12f,.065f,.045f,.10f);
    shape.w=)CVSHAPE"
R"CVSHAPE(CloudInkValue(ink,shape.w,.25f,.28f,.11f,.23f);
    shape0.y=CloudInkValue(ink,shape0.y,.95f,.70f,.50f,1.10f);
    shape0.w=CloudInkValue(ink,shape0.w,.90f,1.35f,.70f,1.10f);
    shape1.x=CloudInkValue(ink,shape1.x,-.025f,.10f,.04f,-.06f);
    shape1.y=CloudInkValue(ink,shape1.y,.85f,1.65f,1.35f,.90f);
    return UnifiedCloudShape(h,coverage,moisture,plane,elevation,detail,geometry,humidity,shape,shape0,shape1,refinement);
}

inline uint TowerLayoutHash(float col, float row)
{
    uint key=uint(int(col))*0x9e3779b9u+uint(int(row))*0x85ebca6bu+0x632be5abu;
    key=(key^(key>>16u))*0x7feb352du;
    key=(key^(key>>15u))*0x846ca68bu;
    return key^(key>>16u);
}
inline float TowerLayoutRegion(float col,float row)
{
    float u=col*.226f+.37f, v=row*.22f-.21f;
    float x=floor(u),z=floor(v),tx=smoothstep(0.0f,1.0f,u-x),tz=smoothstep(0.0f,1.0f,v-z);
    float a=float(TowerLayoutHash(x,z)&255u)/255.0f;
    float b=float(TowerLayoutHash(x+1.0f,z)&255u)/255.0f;
    float c=float(TowerLayoutHash(x,z+1.0f)&255u)/255.0f;
    float d=float(TowerLayoutHash(x+1.0f,z+1.0f)&255u)/255.0f;
    return lerp(lerp(a,b,tx),lerp(c,d,tx),tz);
}
inline float TowerLayoutXOffset(float v)
{
    return .76f*sin(.77f*v+.4f)+.29f*sin(.41f*v+1.9f);
}
inline float TowerLayoutZOffset(float u)
{
    return .72f*sin(.89f*u-.7f)+.28f*sin(.35f*u-.1f);
}
inline float4 TowerCumulusDomain(float u,float v,float coverage,float windX,float windZ)
{
    float worldU=u,worldV=v;
    u+=TowerLayoutXOffset(v);
    v+=TowerLayoutZOffset(u);
    float row=floor(v+.5f);
    float stagger=.5f*(row-2.0f*floor(row*.5f));
    float column=floor(u+stagger+.5f);
    uint key=TowerLayoutHash(column,row);
    float rank=float(key&255u)/256.0f;
    float variation=float((key>>8u)&255u)/255.0f;
    float shiftX=float((key>>16u)&15u)/15.0f-.5f;
    float shiftZ=float((key>>20u)&15u)/15.0f-.5f;
    float angle=(float(key>>24u)/255.0f-.5f)*1.35f;
    float rawX=u+stagger-column,rawZ=v-row;
    float margin=1.0f-smoothstep(.42f,.499f,max(abs(rawX),abs(rawZ)));
    // Bilinear interpolation of four UNORM region corners is bounded by
    // [0,1]. Only cells crossing either end of this smoothstep need their
    // actual regional hash. Preserve the original evaluation near both ends.
    float regionScale=3.0f*coverage*(1.0f-coverage);
    float reach=.5f*abs(regionScale)+.00001f;
    float start=rank*.92f;
    if(margin<=0.0f || coverage+reach<start)return float4(0,0,variation,0);
    float active=margin;
    if(coverage-reach<=start+.08f)
    {
        float regionalCoverage=coverage+regionScale*(TowerLayoutRegion(column,row)-.5f);
        active=smoothstep(start,start+.08f,saturate(regionalCoverage))*margin;
        if(active<=0.0f)return float4(0,0,variation,0);
    }
    float cx=column-stagger+.24f*shiftX;
    float cz=row+.24f*shiftZ-TowerLayoutZOffset(cx);
    cx-=TowerLayoutXOffset(cz);
    float edgeFollow=.55f*smoothstep(.25f,.48f,max(abs(rawX),abs(rawZ)));
    float x=lerp(worldU-cx,rawX-.24f*shiftX,edgeFollow);
    float z=lerp(worldV-cz,rawZ-.24f*shiftZ,edgeFollow);
    float along=x*windX+z*windZ,across=z*windX-x*windZ;
    float scale=lerp(.94f,1.42f,variation),c=cos(angle),s=sin(angle);
    return float4((c*along+s*across)/scale,(c*across-s*along)/scale,variation,active);
}

// Local convective growth follows the drifting cell, in simulation seconds.
inline float TowerThermalPulse(float cycle)
{
    float t=1.0f-abs(2.0f*(cycle-floor(cycle))-1.0f);
    return t*t*(3.0f-2.0f*t);
}
inline float TowerThermalChange(float seed,float phase)
{
    float offset=seed*3.71f;
    return .16f*(TowerThermalPulse(offset+phase*(.0020f+.0017f*seed))-TowerThermalPulse(offset));
}
inline float TowerCumulusDevelopment(float moisture,float convection,float instability,float variation)
{
    return saturate(.06f+.17f*variation+.24f*moisture+.59f*convection+.24f*instability);
}

inline float4 TowerMoistShelf(float h,float coverage,float wet,float convection,float instability,
    float4 plane,float)CVSHAPE"
R"CVSHAPE(4 elevation)
{
    float energy=smoothstep(.22f,.90f,.76f*convection+.24f*instability);
    float local=.62f*plane.x+.38f*elevation.z;
    float thickness=lerp(1.0f,.88f-.39f*energy+.13f*(local-.5f),wet);
    float bottom=wet*(.074f+.080f*(elevation.y-.5f)+.016f*(1.0f-energy));
    float cutoff=lerp(.67f,-.055f,smoothstep(.56f,.96f,coverage));
    float sheet=smoothstep(cutoff-.07f,cutoff+.17f,local);
    float weight=sheet*lerp(1.0f,1.35f,1.0f-thickness);
    return float4((h-bottom)/thickness,weight,0.0f,0.0f);
}

inline float TowerCumulusLobe(float x,float z,float h,float radiusX,float radiusZ,float radiusH)
{
    x/=radiusX;z/=radiusZ;h/=radiusH;
    return 1.0f-x*x-z*z-h*h;
}

inline float TowerCumulusShell(float interior,float h,float relief,float erosion)
{
    float shell=1.0f-smoothstep(.04f,.72f,interior);
    float edge=interior+(min(relief,0.0f)+max(relief,0.0f)*smoothstep(-.47f,-.04f,interior)-erosion)*shell;
    return smoothstep(0.0f,.072f,h)*smoothstep(-.055f,.59f,edge);
}

inline float TowerThermalCells(float x,float y,float z)
{
    x-=floor(x);y-=floor(y);z-=floor(z);
    float ax=min(x,1.0f-x),ay=min(y,1.0f-y),az=min(z,1.0f-z);
    float bx=x-.5f,by=y-.5f,bz=z-.5f;
    return .151f-min(ax*ax+ay*ay+az*az,bx*bx+by*by+bz*bz);
}

inline float TowerThermalRelief(float x,float z,float height,float h,float variation)
{
    float y=height*.58f;
    float u=x+.36f*z-.25f*y,v=y+.28f*x+.21f*z,w=z-.33f*x+.19f*y;
    float coarse=TowerThermalCells(8.7f*u+variation*7.7f,
        8.7f*v+variation*3.9f,8.7f*w+variation*5.1f);
    float fine=TowerThermalCells((u-.41f*v+.16f*w)*18.7f+coarse*1.5f+1.72f,
        (v+.26f*u-.32f*w)*18.7f+variation*2.45f,
        (w+.39f*v+.12f*u)*18.7f+coarse*1.1f-2.17f);
    return (coarse*3.45f+fine*1.90f)*lerp(.17f,1.0f,smoothstep(.02f,.47f,h));
}

inline float TowerRolledShell(float interior,float x,float z,float height,float h,float variation,float relief,float erosion)
{
    if(interior<=-.47f)return 0.0f;
    if(interior>=.72f)return smoothstep(0.0f,.072f,h);
    return TowerCumulusShell(interior,h,relief+TowerThermalRelief(x,z,height,h,variation),erosion);
}

// Small companion clouds share a condensation level locally. Vary the
// level between cells, and let one end of each small cloud lift in the wind.
inline float CompanionCloudLift(float baseSeed) { return .165f*baseSeed; }
inline float CompanionCloudDepth(float updraft) { return .68f+.58f*updraft; }
inline float CompanionCloudTilt(float seed) { return .073f*(.46f+.54f*seed); }

inline bool TowerMayContain(float z,float height,float growth,float variation,float breakup,float strength)
{
    uint seed=uint(variation*255.0f+.5f);
    uint family=seed&7u;
    float baseSeed=float((seed*83u+47u)&255u)/255.0f;
    float base=.08f*float((seed*83u+47u)&255u)/255.0f;
    float draft=float((seed*29u+13u)&255u)/255.0f;
    float span=lerp(.39f,.82f,growth)*lerp(.92f,1.09f,draft);
    float ceiling=family<6u?.755f:1.12f;
    float across=family<3u?.245f:(family<6u?.31f:.36f);
    // Translate the lower and upper bounds by the same condensation lift.
    // The windward-to-leeward bend can only raise the unwarped floor.
    float bend=0.0f;
    if(family<6u && strength>0.0f)
    {
        base+=strength*CompanionCloudLift(baseSeed);
        bend=strength*CompanionCloudTilt(variation);
        span*=lerp(1.0f,CompanionCloudDepth(draft),strength);
    }
    return abs(z)<=across+.054f*breakup && height>=.054f+base-.080f*breakup &&
        height<=.156f+base+span*ceiling+.080f*breakup+bend;
}

// Near-contact and bare-shape queries evaluate the original local shape.
inline bool TowerMayContain(float z,float height,float growth,float variation,float breakup)
{
    return TowerMayContain(z,height,growth,variation,breakup,0.0f);
}

inline float4 CloudGroupDomain(float u,float v,float cover,float wx,float wz)
{
    float a=u/2.4f,b=v/2.4f;
    a+=.54f*sin(.87f*b);b+=.61f*sin(.72f*a);
    float row=floor(b+.5f);
    a+=.5f*(row-2.0f*floor(row*.5f));
  )CVSHAPE"
R"CVSHAPE(  float col=floor(a+.5f);
    a-=col;b-=row;
    uint k=TowerLayoutHash(col+17.0f,row-9.0f);
    float rim=1.0f-smoothstep(.411f,.499f,max(abs(a),abs(b)));
    float rank=float(k&255u)/255.0f;
    float amount=saturate(cover*(1.52f-.44f*cover));
    float strength=smoothstep(.045f+.80f*rank,.19f+.80f*rank,amount)*rim;
    a-=(float((k>>16u)&15u)/15.0f-.5f)*.115f;
    b-=(float((k>>20u)&15u)/15.0f-.5f)*.115f;
    return float4(a*wx+b*wz,b*wx-a*wz,float((k>>8u)&255u)/255.0f,strength);
}

inline float CloudGroupVisibility(float h,float growth,float seed)
{
    if(h>.265f+.053f*seed+1.04f*(1.13f+.59f*growth+.21f*seed))return 0.0f;
    return 1.0f-smoothstep(1.77f,2.035f,h);
}

// Three overlapping ellipsoids grow from the same dense volume. Their
// centres are inside its inner radius. Recess the surround of each turret
// inside the parent support envelope used by empty-space culling.
inline float CloudPlumeCrown(float x,float z,float h,float rx,float rz,float rh,float strength,float turn)
{
    x/=rx;z/=rz;h/=rh;
    float parent=1.f-x*x-z*z-h*h;
    if(strength<=0.0f || parent<=-.47f || parent>=.72f)return parent;
    float radius2=1.f-parent;
    x*=turn;
    // Twice the projection onto each centre minus its squared distance.
    // All three turrets have r^2=.51, so the largest projection wins.
    float left=-.76f*x+.36f*z+.48f*h-.2344f;
    float right=.82f*x+.22f*z-.04f*h-.1806f;
    float rear=.08f*x-.82f*z+.24f*h-.1841f;
    float crown=1.f-(radius2-max(left,max(right,rear)))/.51f;
    float inner=1.f-radius2*1.96f;
    // Individual shoulders can round outward inside the conservative parent
    // envelope. Fade the outward shift to zero at the original support limit.
    float outward=.21f*smoothstep(-.47f,-.15f,parent);
    float displacement=min(outward,max(inner,crown)-parent);
    return parent+strength*displacement*(1.f-smoothstep(.24f,.72f,parent));
}

// The main summit has two neighbouring updraft heads and a lower rear
// shoulder. They share the same interior and remain inside the macro support.
inline float CloudPlumeSummit(float x,float z,float h,float rx,float rz,float rh,float strength,float turn)
{
    x/=rx;z/=rz;h/=rh;
    float parent=1.f-x*x-z*z-h*h;
    if(strength<=0.0f || parent<=-.47f || parent>=.72f)return parent;
    float radius2=1.f-parent;
    // Orient the separated updrafts across and along the wind so that their
    // silhouettes remain distinct over a range of viewing azimuths.
    float oldX=x;
    x=.9903f*x+.1392f*turn*z;
    z=.9903f*z-.1392f*turn*oldX;
    float left=1.f-(radius2+.39f*2.f*x-.35f*2.f*z-.28f*2.f*h+.3530f)/.3844f;
    float right=1.f-(radius2-.43f*2.f*x+.32f*2.f*z-.23f*2.f*h+.3402f)/.3481f;
    float rear=1.f-(radius2-.19f*2.f*x-.38f*2.f*z-.07f*2.f*h+.1854f)/.4096f;
    float inner=1.f-radius2*2.20f;
    float buds=max(inner,max(left,max(right,rear)));
    float outward=.18f*smoothstep(-.47f,-.15f,parent);
    float tip=smoothstep(-.32f,.31f,h);
    return parent+strength*tip*min(outward,buds-parent)*(1.f-smoothstep(.24f,.72f,parent));
}

inline float CloudGroupPlumes(float x,float z,float height,float development,float seed,float relief,float erosion,float strength)
{
    float h=(height-.105f-.053f*seed)/(1.13f+.59f*development+.21f*seed);
    if(h<=0.0f||h>1.04f)return 0.0f;
    x-=(.036f+.04f*development)*h*h;
    float turn=seed<.5f?-1.f:1.f;
    float shelf=CloudPlumeCrown(x+.024f,z,h-.115f,.449f,.285f,.182f,strength*.58f,turn);
    float trunk=CloudPlumeCrown(x+.122f,z-.02f,h-.30f,.223f,.183f,.317f,strength,-turn);
    // TowerRolledShell is constant at and above interior=.72. Later
    // positive lobes combine by max, so they cannot change this density.
    if(max(shelf,trunk)>=.72f)return smoothstep(0.0f,.072f,h);
    float cap=CloudPlumeSummit(x+.153f,z+.032f-.063f*h,h-.56f-.10f*seed,.157f,.129f,.29f,strength,turn);
    float back=CloudPlumeCrown(x+.028f,z-.158f,h-.40f,.148f,.12f,.28f,strength,-turn);
    float roll=TowerCumulusLobe(x+.233f,z+.078f,h-.43f,)CVSHAPE"
R"CVSHAPE(.12f,.127f,.237f);
    float tail=CloudPlumeCrown(x-.184f,z-.02f,h-.225f,.2f,.155f,.23f,strength*.77f,turn);
    float outer=TowerCumulusLobe(x-.205f,z-.064f,h-.38f-.10f*development,.107f,.126f,.224f);
    float body=max(max(shelf,max(trunk,cap)),max(max(back,roll),max(tail,outer)));
    return TowerRolledShell(body,x*1.72f,z*1.72f,height,h,seed,relief,erosion);
}

inline float CloudGroupBody(float x,float z,float height,float development,float seed,float relief,float erosion)
{
    return CloudGroupPlumes(x,z,height,development,seed,relief,erosion,0.0f);
}

inline float LocalCloudPlumes(float x,float z,float height,float development,float variation,
    float relief,float erosion,float strength)
{
    if(height<=0.0f || height>=1.0f || abs(x)>.48f || abs(z)>.48f)return 0.0f;
    uint seed=uint(variation*255.0f+.5f);
    float baseVariation=float((seed*83u+47u)&255u)/255.0f;
    float draft=float((seed*29u+13u)&255u)/255.0f;
    float base=.105f+.080f*baseVariation+.020f*x-.039f*z
        +.013f*(x+z)*(x-z)*7.0f;
    float depth=min(.96f-base,lerp(.39f,.82f,development)*lerp(.92f,1.09f,draft));
    uint family=seed&7u;
    if(family<6u && strength>0.0f)
    {
        // Stable, independent cell seeds set the condensation level and
        // updraft thickness. Lift the dissolving end while keeping the
        // windward underside broad enough to read as one volume.
        float turn=variation<.5f?-1.0f:1.0f;
        float end=saturate(.50f+turn*(2.5f*x+(1.6f*draft-.8f)*z));
        base+=strength*(CompanionCloudLift(baseVariation)+CompanionCloudTilt(variation)*end*end);
        depth=min(.96f-base,depth*lerp(1.0f,CompanionCloudDepth(draft),strength));
        x/=lerp(1.0f,1.07f-.25f*draft,strength);
    }
    float h=(height-base)/depth;
    if(h<=0.0f || h>=1.12f)return 0.0f;
    float growth=smoothstep(.20f,.72f,development);
    float lean=development*h*h;
    x-=.034f*lean;
    z-=(variation-.5f)*.055f*lean;
    float turn=variation<.5f?-1.f:1.f;
    if(family<3u)
    {
        float spread=lerp(.83f,1.11f,variation);
        float shelf=CloudPlumeCrown(x+.026f,z,h-.106f,.29f*spread,.137f,.142f,strength*.65f,turn);
        float bank=CloudPlumeCrown(x+.123f,z-.074f,h-.20f,.139f,.110f,.21f+.07f*growth,strength,-turn);
        if(max(shelf,bank)>=.72f)return smoothstep(0.0f,.072f,h);
        float head=CloudPlumeCrown(x+.137f+.021f*h,z-.026f,h-.34f-.096f*draft,
            .098f,.093f,.188f+.065f*growth,strength,turn);
        float fold=TowerCumulusLobe(x+.027f,z+.104f,h-.22f,.103f,.084f,.167f);
        float tail=TowerCumulusLobe(x-.161f,z+.038f,h-.159f,.128f,.106f,.175f);
        float outer=TowerCumulusLobe(x-.205f,z-.010f,h-.25f-.07f*variation,
            .076f,.084f,.134f+.047f*growth);
        return TowerRolledShell(max(max(shelf,bank),max(max(head,fold),max(tail,outer))),x,z,height,h,variation,relief,erosion);
    }
    if(family<6u)
    {
        float offset=.089f+.135f*variation;
        float a=CloudPlumeCrown(x+.139f,z+.018f,h-.17f,.140f,.104f,.218f,strength,turn);
        float cap=TowerCumulusLobe(x+.18f+.019f*h,z+.053f,h-.31f-.105f*draft,
            .088f,.077f,.218f+.060f*growth);
        if(max(a,cap)>=.72f)return smoothstep(0.0f,.072f,h);
        float shoulder=CloudPlumeCrown(x+.103f,z-.050f,h-.268f,.091f,.083f,.166f,strength,turn);
        float b=CloudPlumeCrown(x-offset,z+.02f-.17f*variation,h-.142f,.113f,.096f,.162f,strength,-turn);
        float c=TowerCumulusLobe(x-offset-.054f,z+.08f-.17f*variation,h-.243f,.075f,.069f,.169f);
        return TowerRolledShell(max(max(a,cap),max(shoulder,max(b,c))),x,z,height,h,variation,relief,erosion);
    }
    float floorLobe=CloudPlumeCrown(x+.02f,z,h-.15f,.27f,.17f,.25f,strength*.65f,turn);
    float main=CloudPlumeCrown(x+.09f,z+.021f,h-.37f,.147f,.127f,.37f,strength,-turn);
    // TowerRolledShell is constant at and above interior=.72. Later
    // positive lobes combine by max, so they cannot change this density.
    if(max(floorLobe,main)>=.72f)return s)CVSHAPE"
R"CVSHAPE(moothstep(0.0f,.072f,h);
    float crown=CloudPlumeCrown(x+.105f+.026f*h,z-.025f-.035f*h,h-.72f,
        .108f+.01f*variation,.092f,.28f,strength,turn);
    float nearCrown=TowerCumulusLobe(x+.069f,z+.093f,h-.63f,.102f,.084f,.235f);
    float sideCrown=TowerCumulusLobe(x+.192f,z+.037f,h-.55f,.083f,.100f,.213f);
    float crownBud=TowerCumulusLobe(x+.182f,z-.018f,h-.78f,.063f,.074f,.142f);
    float rear=TowerCumulusLobe(x+.180f,z-.105f,h-.34f-.11f*variation,.119f,.12f,.31f);
    float interior=max(max(floorLobe,main),max(crown,max(nearCrown,max(sideCrown,max(crownBud,rear)))));
    float shoulder=CloudPlumeCrown(x-.069f-.075f*h,z+.011f,h-.31f,
        .158f,.117f,.29f,strength,turn);
    float towerX=.12f+growth*(.042f+.070f*h);
    float turret=TowerCumulusLobe(x-towerX,z-.045f-.033f*growth,h-.35f-.22f*growth,
        .112f,.095f,.235f+.091f*growth);
    float roll=TowerCumulusLobe(x-towerX+.046f,z+.059f,h-.39f-.11f*growth,
        .091f,.083f,.178f);
    float peel=TowerCumulusLobe(x-towerX-.056f,z-.039f,h-.32f-.15f*growth,
        .083f,.102f,.139f);
    float forward=TowerCumulusLobe(x-.022f,z+.137f,h-.21f,.124f,.095f,.225f);
    interior=max(interior,max(shoulder,max(turret,max(roll,max(peel,forward)))));
    float anvil=smoothstep(.70f,.97f,development);
    if(anvil>0.0f)
    {
        float downwind=saturate((x+.10f)/.50f);
        float centerH=lerp(.47f,.86f,downwind),radiusH=lerp(.47f,.105f,downwind);
        float centerZ=lerp(.012f,.07f,downwind);
        float plume=TowerCumulusLobe(x-.095f,z-centerZ,h-centerH,
            .22f+.12f*anvil,.14f+.065f*downwind,radiusH);
        interior=max(interior,plume-(1.0f-anvil));
    }
    return TowerRolledShell(interior,x,z,height,h,variation,relief,erosion);
}

inline float TowerCumulusShape(float x,float z,float height,float development,float variation,
    float relief,float erosion)
{
    return LocalCloudPlumes(x,z,height,development,variation,relief,erosion,0.f);
}

)CVSHAPE";
