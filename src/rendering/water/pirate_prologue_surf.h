#pragma once

// A local, streamed material for Gullhook. The shore mesh follows the same
// radial contour and intertidal heights as the playable island. It replaces
// its previous decal without allocating history, textures or a second pass.
namespace PiratePrologueSurf
{
inline CpuMesh MakeRibbon(const Island& island)
{
    constexpr int columns = 716, rows = 76;
    constexpr int sites = 83, drops = 24;
    constexpr int maxVertices = (columns + 1) * (rows + 1) + sites * drops * 4;
    static_assert(maxVertices < 65536, "Shore mesh uses R16 indices");
    CpuMesh mesh;
    mesh.vertices.reserve(maxVertices);
    mesh.indices.reserve(6 * (columns * rows + sites * drops));
    const auto quad = [&](int a, int b, int c, int d) {
        for (int i : {a, b, c, a, c, d}) mesh.indices.push_back(static_cast<uint16_t>(i));
    };
    for (int col = 0; col <= columns; ++col)
    {
        const float angle = -XM_PI + XM_2PI * static_cast<float>(col % columns) / columns;
        const float radius = SampleIslandCoastAtAngle(island, angle).waterlineRadius;
        const float dx = std::cos(angle), dz = std::sin(angle);
        const float sand = PirateGullhook::Sand(dx*radius, dz*radius);
        for (int row = 0; row <= rows; ++row)
        {
            // A denser 20 cm strip around the waterline. d > 0 points inland.
            const float d = row < 20 ? -14.f + row * 0.45f : (row - 45) * 0.20f;
            const float x = dx * (radius - d), z = dz * (radius - d);
            // This mesh is exclusive to Gullhook. Reuse the angular sample
            // for all rows instead of re-evaluating the coast 73 times.
            const float bed = PirateGullhook::Height(x, z, radius);
            const float surface = std::max(0.f, bed) + 0.032f;
            mesh.vertices.push_back({{x, surface, z}, {d, sand, std::max(0.f, -bed), -1.f}});
            if (col && row)
            {
                const int c = col * (rows + 1) + row;
                quad(c - rows - 2, c - 1, c, c - rows - 1);
            }
        }
    }
    // Seed spray fans on exposed rock only. Their four corners share one
    // ballistic trajectory, independent of camera motion and ship movement.
    for (int i = 0; i < sites; ++i)
    {
        const float angle = -XM_PI + XM_2PI * (i + .31f * std::sin(i * 7.13f)) / sites;
        const float r = SampleIslandCoastAtAngle(island, angle).waterlineRadius;
        const XMFLOAT3 origin{std::cos(angle) * r, 0.f, std::sin(angle) * r};
        if (PirateGullhook::Sand(origin.x,origin.z) > .04f) continue;
        for (int j = 0; j < drops; ++j)
        {
            const int base = static_cast<int>(mesh.vertices.size());
            const float key = static_cast<float>(i * drops + j);
            mesh.vertices.push_back({origin, {key, -1.f,  1.f, -2.f}});
            mesh.vertices.push_back({origin, {key,  1.f,  1.f, -2.f}});
            mesh.vertices.push_back({origin, {key,  1.f, -1.f, -2.f}});
            mesh.vertices.push_back({origin, {key, -1.f, -1.f, -2.f}});
            quad(base, base + 1, base + 2, base + 3);
        }
    }
    return mesh;
}

// Preserve the regular entry points for all existing positive-alpha strips.
// The new sheet uses vertex alpha -1. Airborne parcels use -2.
inline std::string Extend(const char* original)
{
    return std::string("#define VSMain OriginalShoreVS\n#define PSMain OriginalShorePS\n") + original + R"SURF(
#undef VSMain
#undef PSMain

// A wave set contains a long leading swell and a smaller trailing breaker.
// All times are in seconds. Send unwrapped travel times to the pixel shader
// so two triangles meeting at a wave boundary never interpolate across a wrap.
static const float SurfPeriod = 8.7;
float BreakClock(float2 shore)
{
    float time = cameraPositionTime.w * shorelineParams.y;
    // Large differences in incident phase along a beach are visible as
    // independent bores; a front should not wrap around the entire island.
    float pocket=sin(dot(shore,float2(.061,.104))+.15*time);
    return time+.67*pocket + dot(shore,float2(.082,-.033))
        + .59*sin(dot(shore,float2(.128,.079)) + .22*time)
        + .22*sin(dot(shore,float2(.34,-.24)) - .16*time);
}
float CrestAge(float t)
{
    return (frac(t/SurfPeriod+.42)-.42)*SurfPeriod;
}
float SurfEnergy(float2 shore,float t)
{
    float set = .46+.24*sin(.068*shore.x+.043*shore.y-t*.29)
                    +.17*sin(.221*shore.y-.121*shore.x+t*.38);
    return saturate(set + .17*shorelineGeometry.w + .18*shorelineWetParams.z);
}

// A short, decelerating uprush and a longer gravity-driven return. Preserve
// the wet footprint of the preceding wave while the next one is arriving.
float2 Landfall(float t,float peak,float period)
{
    float age = frac(t/SurfPeriod)*SurfPeriod;
    float up = saturate(age/(.37*period));
    float back = smoothstep(.37*period,period,age);
    float reach = peak*up*(2-up);
    return float2(reach*(1-back),reach*(1-.52*back)*(1-smoothstep(period,SurfPeriod,age)));
}
float Pulse(float age)
{
    float q=age*(age<0?3.95:1.83);
    return exp2(-q*q);
}

VSOut VSMain(VSIn input)
{
    if (input.color.w>=0) return OriginalShoreVS(input);
    VSOut o=(VSOut)0;
    float3 p=input.position;
    float2 radial=normalize(p.xz);
    float2 shore=p.xz+radial*(input.color.w < -1.5 ? 0 : input.color.x);
    float t=BreakClock(shore);
    float gap=3.62+.58*sin(dot(shore,float2(.136,.025))-.087*t);
    float energy=SurfEnergy(shore,t);
    float3 eyeOffset=0;
    if(input.color.w < -1.5)
    {
        float id=input.color.x;
        float2 uv=input.color.yz;
        float a=Hash21(float2(id,41)), b=Hash21(float2(id,13));
        float c=Hash21(float2(id,7)), f=Hash21(float2(id,83));
        float lead=CrestAge(t+.24-.46*b);
        float second=CrestAge(t-gap+.24-.46*b);
        bool follower=abs(second)<abs(lead);
        float age=max(follower?second:lead,0);
        float launch=(2.1+4.5*a)*(.68+.53*energy)*(follower?.77:1);
        float travel=saturate(age*4.905/launch);
        float mist=step(.72,f);
        float opacity=smoothstep(0,.08,travel)*(1-smoothstep(.56,1,travel))
            *smoothstep(.28,.70,energy)*lerp(.92,.22,mist);
        if (opacity<.005) { o.position=float4(-2,-2,0,1);return o; }
        p.xz+=radial*(.38+.66*f+age*(1.78*b-.34))
            +float2(-radial.y,radial.x)*((c-.5)*(2.2+age*3.1));
        p.y=.045+age*(launch-4.905*age);
        float size=lerp(.018+.052*b,.14+.34*travel,mist);
        eyeOffset.xy=uv*float2(size,size*lerp(1.8,1.04,mist));
        o.data=float4(uv,opacity,-2);
        o.localPosition=float3(a,b,mist);
    }
    else
    {
        float d=input.color.x,sand=input.color.y;
        float peak=min(4.65,(1.63+3.27*energy)*lerp(.16,1,sand)*shorelineParams.z);
        float2 a=Landfall(t,peak,gap+.86);
        float2 b=Landfall(t-gap,peak*.76,SurfPeriod-gap+.76);
        // Refracted swash reaches farther in narrow, low channels.
        float channels=sin(1.41*shore.x+.72*shore.y+.64*sin(shore.x*.79))
                       +.47*sin(3.34*shore.x-1.32*shore.y+.30*t);
        float run=max(a.x,b.x)*(1.+.085*channels*sand);
        float wet=max(run,max(a.y,b.y)*(1.+.085*channels*sand));
        // Retreat reveals a broad damp stain that persists to the next set.
        float soaked=peak*(.63+.04*channels)*sand;
        wet=max(wet,soaked);
        // Integrate 1/sqrt(g*h) towards the beach. Only the final part of
        // the run is shared with the sand film. Break-up begins offshore.
        float depth=min(3,input.color.z);
        // Integrated shoaling time is monotone even over the steep reef.
        float shallowTravel=min(5.,max(-d,0));
        float slope=lerp(.195,.086,sand);
        float delay=2*shallowTravel/(sqrt(9.81*(shallowTravel*slope+.16))+1.253)
              +max(-d-5.,0.)/sqrt(9.81*(.16+5.*slope+.32*depth));
        float wave=t+delay;
        float first=CrestAge(wave),second=CrestAge(wave-gap);
        float pulse=Pulse(first)+.72*Pulse(second);
        float breaker=smoothstep(-14,-8,d)*(1-smoothstep(-2,.4,d));
        float curl=smoothstep(-.09,.18,first)*(1.-smoothstep(.21,.81,first));
        float pocket=smoothstep(-.69,.73,sin(shore.x*.286+shore.y*.177-t*.36)
                       +.48*sin(shore.x*.612-shore.y*.232+t*.14));
        float lift=(.13+.38*energy)*breaker*(pulse+.13*curl)*(.54+.52*pocket);
        // Let long trains break as separated shoulders instead of a wall.
        lift*=.77+.23*sin(shore.x*.72+shore.y*.42+.64*t)+.21*energy;
        float film=smoothstep(-1.6,.18,d)*smoothstep(-.08,.55,run-d);
        p.y+=lift+film*(.022+.048*energy);
        p.xz-=radial*lift*(.42+.25*curl);
        o.data=float4(d,sand,energy,-1-gap*.0625);
        o.localPosition=float3(wave,run,wet);
    }
    float3 physical = mul(float4(p,1),world).xyz;
    float3 rendered = shorelineCoastParams.w > .0001 ? WorldCurvatureRenderPoint(physical) : physical;
    float4 vp = mul(float4(rendered,1),view);
    vp.xyz += eyeOffset;
    o.position = mul(vp,projection);
    o.worldPosition = physical;
    o.viewDepth = max(vp.z,0);
    return o;
}

float4 PSMain(VSOut input) : SV_TARGET
{
    if(input.data.w >= 0) return OriginalShorePS(input);
    float3 sun = normalize(sunDirection.xyz);
    float light = saturate(sunColorIntensity.w) * saturate(sun.y*3);
    float rain = saturate(shorelineWetParams.z);
    float day = 1-saturate(shorelineWetParams.w);
    float3 sky = saturate(skyColor.rgb);
    float3 white = saturate(float3(.10,.14,.17) + (.28 + .17*day)*sky
        + (.27*day)*float3(.83,.96,1) + light*.46*sunColorIntensity.rgb);
    float4 outColor;
    if (input.data.w < -1.5)
    {
        float2 uv = input.data.xy;
        float radius2 = dot(uv,uv);
        float alpha = (1-smoothstep(.05,1,radius2))*input.data.z;
        float mist = input.localPosition.z;
        alpha *= lerp(1,Noise2D(uv*4+input.localPosition.xy*9)*1.7,mist);
        outColor = float4(white,alpha*shorelineParams.w);
    }
    else
    {
        float d=input.data.x,sand=input.data.y,energy=input.data.z;
        float gap=(-input.data.w-1)*16;
        float wave=input.localPosition.x,run=input.localPosition.y,wetLimit=input.localPosition.z;
        float2 p=input.worldPosition.xz;
        float time=cameraPositionTime.w*shorelineParams.y;
        float sea=1-smoothstep(-.56,.45,d);
        float coverage=smoothstep(-14,-10,d)*(1-smoothstep(4.72,5.4,d));
        float2 localXZ=p-mul(float4(0,0,0,1),world).xz;
        float2 outward=normalize(localXZ);
        float2 along=float2(-outward.y,outward.x);
        float a=CrestAge(wave),b=CrestAge(wave-gap);
        // A second, smaller wave can catch up with the backwash of the first.
        float front=max(Pulse(a),.77*Pulse(b));
        float offshore=smoothstep(-13.6,-7+2.3*(.5-energy),d);
        float whitewater=front*offshore;
        float3 eye=normalize(cameraPositionTime.xyz-input.worldPosition);
        float grazing=1-saturate(eye.y);
        float sheen=grazing*grazing*grazing*grazing;
        // Wind streaks and backwash advect the lace on different axes.
        // Filter microstructure by projected footprint, including glancing views.
        float footprint=max(length(ddx(p)),length(ddy(p)));
        clip(min(coverage,365-input.viewDepth)-.002);
        float returnFlow=saturate((wetLimit-run)*.74)*smoothstep(.04,.64,run);
        float2 flow=localXZ+outward*(.77*run+.42*front-.47*returnFlow)
                      +along*(.33*sin(.71*time+.63*d)+.18*sin(dot(p,float2(.19,.29))+.72*time));
        float islands=Noise2D(p*.47+float2(.082,-.039)*time);
        float rough=Noise2D(flow*1.61+islands*1.8);
        // Project onto the radial direction. The tangent is orthogonal to
        // localXZ, so a tangent dot alone would collapse at every angle.
        float2 washUV=flow-outward*(dot(flow,outward)*.52);
        float strands=Noise2D(washUV*3.81+rough*1.8);
        float detail=1-smoothstep(.026,.139,footprint);
        float froth=.5;
        [branch] if (detail>0)
            froth=lerp(.5,Noise2D(flow*11.8+float2(rough,strands)*2.36),detail);
        // Each lobe has a hollow core surrounded by a brighter, thin rim.
        float holes=abs(rough+.22*(strands-.5)-.46);
        float lace=1-smoothstep(.013,.084+.027*detail,holes);
        float flecks=smoothstep(.51,.72,.48*strands+.52*froth);
        float clump=smoothstep(.19,.76,.60*islands+.40*rough);
        float teeth=(islands-.5)*.98+(rough-.5)*.5+(strands-.5)*.24;
        float2 q=float2(dot(flow,float2(.67,.74)),dot(flow,float2(-.74,.67)));
        float pools=Noise2D(q*float2(.81,1.46)+2.8*float2(rough,islands));
        float bubbles=Noise2D(q*float2(6.3,9.8)+3.6*float2(strands,pools));
        float cell=pools+.18*(rough-.5)+.27*detail*(bubbles-.5);
        float pocket=smoothstep(.31,.62,cell);
        float fringe=1.-smoothstep(.012,.075+.05*saturate(footprint*4.),abs(cell-.48));
        float dist=run-d+teeth*lerp(.2,1,sand);
        float aa=clamp(footprint*.63,.045,.31);
        float wash=smoothstep(-aa,aa,dist);
        float rim=wash*(1-smoothstep(.04,.28+.36*clump+aa,dist));
        float sheet=wash*(1-smoothstep(.18,1.1+1.44*clump,dist));
        float residue=smoothstep(-.15,.64,wetLimit-d+teeth)*(1-wash);
        float lather=saturate(.72*lace+.73*flecks+.32*clump);
        float head=rim*(.34+.78*lather)+sheet*(.12+.5*lather)*clump;
        float wake=residue*(.62*lace+.69*flecks)*clump;
        float braids=1-smoothstep(.022,.109+aa*.17,abs(strands+.21*(rough-.5)-.52));
        float drainage=returnFlow*braids*(.43+.48*clump)*smoothstep(-1.,.6,d)
                      *(1.-smoothstep(wetLimit-.31,wetLimit+.13,d+teeth));
        float fingers=Noise2D((flow-outward*dot(flow,outward)*.8)*float2(2.45,3.11)+
                                .31*islands+outward*(.48*run));
        float thinLace=1.-smoothstep(.012,.076+.14*aa,abs(fingers-.48+.12*(rough-.5)));
        float runnels=smoothstep(.24,.69,fingers+.28*(strands-.5));
        wake*=.36+.71*returnFlow;
        wake+=drainage*(.28+.94*runnels)+.29*residue*thinLace*returnFlow*clump;
        head*=.74+.43*runnels+.21*thinLace;
        float swash=(head+wake)*smoothstep(0,.52,run+.31*wetLimit)*sand;
        float jitter=teeth*.49+(pools-.5)*.24;
        float ca=a+jitter,cb=b+jitter;
        float lip=max(Pulse(ca),.81*Pulse(cb));
        float trail=max(smoothstep(.08,.39,ca)*(1-smoothstep(.46,2.54,ca)),
                    .72*smoothstep(.06,.32,cb)*(1-smoothstep(.49,2.1,cb)));
        float spilling=smoothstep(.24,.86,clump+.31*energy+.21*front);
        float bore=offshore*(lip*(.34+.68*lather)*(.37+.68*spilling)
                    +trail*(.075+.63*lather)*(.34+.66*clump));
        float rocks=(1-sand)*(1-smoothstep(.52,4.1,abs(d+.48)))*(.17+.79*lather)*(.48+.56*front);
        float rollers=smoothstep(-10.,-3.,d)*(1.-smoothstep(-.8,.7,d));
        float collision=returnFlow*rollers*spilling*(.19+.67*lace+.47*flecks);
        float broken=rollers*smoothstep(.29,.67,energy+.27*clump)
            *(.17+.54*braids+.63*flecks)*(.28+.75*clump);
        // Dissolve the uprush into holes, thin rims and long drainage threads.
        // Recover average coverage once the texture footprint exceeds a cell.
        float aeration=lerp(.71,.24+.63*pocket+.44*fringe+.11*flecks,
                              1.-smoothstep(.09,.41,footprint));
        float afterwash=smoothstep(.24,.72,clump)*(.24*fringe+.38*braids)
                     *returnFlow*rollers*(1.-front);
        float foam=saturate((lerp(swash,bore,sea)+rocks+collision+broken*.47+afterwash)*aeration*
                      shorelineParams.w*(.97+.28*energy));

        // Dark wetted sand outlasts the reflective surface of the water.
        float wet=(1-smoothstep(wetLimit-.3,wetLimit+.42,d+teeth*.58))
            *shorelineWetParams.x*(1-sea)*(.19+.81*sand);
        float film=wet*saturate(wash+.44*runnels*residue*returnFlow);
        float3 filmNormal=normalize(float3((strands-.5)*.114,1,(rough-.5)*.091));
        float spec=pow(saturate(dot(reflect(-sun,filmNormal),eye)),98)*light;
        float3 lagoon=lerp(float3(.018,.101,.141),float3(.116,.294,.246),
                           smoothstep(-12,-.63,d)*sand);
        float3 facet=normalize(cross(ddy(input.worldPosition),ddx(input.worldPosition)));
        facet*=facet.y<0?-1.:1.;
        float face=saturate(dot(facet,eye));
        float gloss=pow(1.-face,4.);
        float3 breaking=lagoon*(.27+.63*day+.47*whitewater)*(.69+.28*rough+.24*facet.y)*(1-.32*rain);
        breaking=lerp(breaking,sky*(.53+.31*day),.44*gloss);
        float3 damp=lerp(float3(.27,.184,.107)*(.17+.77*day),sky*.71,
                       (.09+.71*sheen)*(.28+.65*film));
        float3 water=lerp(damp,breaking,sea)+sunColorIntensity.rgb*spec*(film+.39*sea);
        float waterAlpha=saturate(wet*.42+film*(.19+.21*sheen)+sea*(.09+.14*sand+
                          .39*whitewater+.07*clump)*smoothstep(-14,-5,d));
        float alpha=foam+(1-foam)*waterAlpha;
        float3 tint=lerp(water,white*(.69+.21*froth+.16*lip+.10*facet.y+.13*fringe),foam/max(.001,alpha));
        outColor=float4(tint,alpha*coverage);
    }
    outColor.a = saturate(outColor.a*shorelineParams.x)*(1-smoothstep(137,365,input.viewDepth));
    clip(outColor.a-.007);
    float fog = saturate((input.viewDepth-fogParams.x)/max(fogParams.y-fogParams.x,.001))
        * saturate(fogParams.z)*saturate(fogParams.w);
    outColor.rgb = lerp(saturate(outColor.rgb),saturate(fogColor.rgb),fog);
    return outColor;
}
)SURF";
}
}
