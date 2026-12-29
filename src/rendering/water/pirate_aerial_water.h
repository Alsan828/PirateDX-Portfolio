#pragma once

namespace AerialWater
{
// The original material computes its optical band limit and glint roughness
// from screen derivatives. Express these in native pixels for aerial sampling.
inline constexpr const char* kMaterialPrefix=R"OPTRATE(
#define PIRATE_AERIAL_MATERIAL 1
cbuffer AerialMaterialFootprint : register(b12) {float4 aerialMaterialRate;};
#define ddx(v) (ddx(v)*aerialMaterialRate.y)
#define ddy(v) (ddy(v)*aerialMaterialRate.y)
#define fwidth(v) (fwidth(v)*aerialMaterialRate.y)
)OPTRATE";
inline constexpr const char* kMaterialEntry=R"RATEENTRY(
float4 PSAerialWaterMaterial(VSOut input) : SV_Target0 {float4 solarUnused;return PSMain(input,solarUnused);}
)RATEENTRY";
// Full-resolution geometry still clips the ship interior and writes ordinary scene depth.
// Only the expensive surface material and transmitted predator-vision glow are reconstructed.
inline constexpr const char* kResolveShader = R"AERIAL(
Texture2D aerialSeaColor : register(t24);
Texture2D aerialSeaGlow : register(t25);
Texture2D aerialSeaBeam : register(t26);
Texture2D<float2> aerialFoam : register(t27);
cbuffer AerialSeaResolveParams : register(b12) { float4 aerialSampling; float4 foamAge; float4 foamUv; float4 foamTransport; };
// Irregular edges of the liquid openings in whitewater. Only evaluate
// the resolved film in pixels that already contain entrained air.
float2 WhitewaterOpenings(float2 p, float width)
{
    float2 cell=floor(p);
    float2 local=frac(p);
    float2 nearest=4.f;
    [unroll] for(int j=-1;j<=1;++j) [unroll] for(int i=-1;i<=1;++i) {
        float2 q=float2(i,j);
        float2 seed=RainSurfaceHash(cell+q+float2(7.3f,19.5f)).xy;
        float2 v=q+.5f+.68f*(seed-.5f)-local;
        float d=dot(v,v);
        nearest=float2(min(nearest.x,d),min(nearest.y,max(nearest.x,d)));
    }
    float2 distances=sqrt(nearest);
    float gap=distances.y-distances.x;
    float rim=1.f-smoothstep(.034f-width,.165f+width,gap);
    float thin=smoothstep(.155f-width,.455f+width,distances.x);
    return float2(rim,thin);
}
struct AerialSeaOutput { float4 color : SV_Target0; float4 beam : SV_Target1; float4 glow : SV_Target2; };
AerialSeaOutput PSAerialWaterResolve(VSOut input)
{
    [branch] if(waterObjectParams.y>.5f && shipHullVerticalParams.w>.5f) {
        float3 hull=ShipPoseLocalPosition(input.worldPosition);
        // The native dry-domain bounds prove every other sample wet.
        [branch] if(hull.z>fixedShipHullSections[0].x && hull.z<fixedShipHullSections[108].x &&
            hull.y>shipHullVerticalParams.x) clip(WaterInteriorClipDistance(input.worldPosition));
    }
    uint width, height;
    aerialSeaColor.GetDimensions(width,height);
    float2 halfTexel=0.5f/float2(width,height);
    float2 screenUv=input.clipPosition.xy/input.clipPosition.w*float2(.5f,-.5f)+.5f;
    float2 uv=clamp(screenUv*aerialSampling.zw,halfTexel,aerialSampling.zw-halfTexel);
    float4 material=aerialSeaColor.SampleLevel(sceneSampler,uv,0);
    // Only the native surface and dry hull decide coverage. A horizon sliver
    // between material samples still writes its geometry depth into the scene.
    [branch] if(material.a<.01f) {
        float2 texel=halfTexel*2;
        float bestDistance=1e10f;
        float2 nearest=uv;
        [loop] for(int radius=1;radius<=8 && bestDistance>1e9f;radius*=2) {
            [unroll] for(int y=-1;y<=1;++y) [unroll] for(int x=-1;x<=1;++x) {
                if(x==0 && y==0)continue;
                float2 candidate=clamp(uv+float2(x,y)*float(radius)*texel,halfTexel,aerialSampling.zw-halfTexel);
                float4 sampleColor=aerialSeaColor.SampleLevel(sceneSampler,candidate,0);
                float2 delta=(candidate-uv)/texel;
                float d=dot(delta,delta);
                if(sampleColor.a>=.01f && d<bestDistance) {
                    material=sampleColor;
                    nearest=candidate;
                    bestDistance=d;
                }
            }
        }
        uv=nearest;
        [branch] if(bestDistance>1e9f) {
            // A sub-pixel water line can be the only native sample in the
            // viewport. Use the local water/fog palette when no larger sample exists.
            float distanceFromEye=length(cameraPositionTime.xyz-input.worldPosition);
            float3 deepScatter=lerp(skyColor.rgb*.08f,float3(.03f,.07f,.08f),.6f);
            material=float4(lerp(deepScatter,fogColor.rgb,smoothstep(260.f,620.f,distanceFromEye)),1.f);
        }
    }
    // Filter only the water body. A null t26 is the unsplit fallback.
    float4 beam=aerialSeaBeam.SampleLevel(sceneSampler,uv,0)/material.a;
    bool layered=beam.a>=.999f && aerialSampling.x<=0.f;
    float4 env=layered ? aerialSeaGlow.SampleLevel(sceneSampler,uv,0)/material.a : 0.f;
    float fallback=layered ? saturate(beam.a-1.f) : 1.f;
    if(!layered) beam=0.f;
    float2 foamWrite=0.f;
    float3 baseBody=material.rgb/material.a;
    material.rgb+=(env.rgb+beam.rgb*fallback)*material.a;
    // Reconstruct the resolved part of the normal distribution on
    // the native sea grid. The low-rate buffer still owns coverage, large
    // cloud shadows, shallow colour, wakes and the broad solar path.
    float altitude=cameraPositionTime.y-mul(float4(0,0,0,1),world).y;
    float3 eyeRay=cameraPositionTime.xyz-input.worldPosition;
    float invRange=rsqrt(max(1.f,dot(eyeRay,eyeRay)));
    float3 V=eyeRay*invRange;
    float2 dxWorld=ddx(input.worldPosition.xz);
    float2 dyWorld=ddy(input.worldPosition.xz);
    float footprint=max(length(dxWorld),length(dyWorld));
    float flightWeight=smoothstep(94.f,139.f,altitude)*smoothstep(.036f,.157f,V.y)*
        (1.f-smoothstep(44.f,115.f,footprint));
    [branch] if(flightWeight>.0001f && aerialSampling.x<=0 && material.a>.999f &&
        waterObjectParams.y>.5f && waterLookWeights.y>.99f) {
        float2 W=normalize(oceanFlowParams.zw+float2(.001f,0));
        float2 B=float2(-W.y,W.x);
        float2 xz=input.worldPosition.xz;
        float time=cameraPositionTime.w;
        float breeze=saturate(waterLightingParams.x);
        float2 slope=0;
        float relief=0;
        float2 swellSlope=0.f;
        float fold=0.f;
        float lipSlope=0.f;
        float2 lipRate=0.f;
        float chop=0.f;
        // Wind-aligned surflets. Each band transports a continuous height
        // field. Gradients evolve in the moving frame to break up crests.
        // Different frames prevent a shared lattice across wavelengths.
        float2 drift=0.f;
        [unroll] for(int band=0;band<9;++band) {
            float j=float(band);
            float k=.051f*exp2(.726f*j);
            float theta=.29f*sin(2.17f*j+.41f)+.15f*cos(1.61f*j);
            float2 along=W*cos(theta)+B*sin(theta);
            float2 across=float2(-along.y,along.x);
            float spread=.23f+.32f*smoothstep(2.f,7.f,j);
            float2 stretch=float2(1.f,spread);
            float2 dx=float2(dot(dxWorld,along),dot(dxWorld,across))*stretch;
            float2 dy=float2(dot(dyWorld,along),dot(dyWorld,across))*stretch;
            float span=k*sqrt(max(dot(dx,dx),dot(dy,dy)));
            float bandMask=1.f-smoothstep(.57f,2.02f,span);
            float omega=sqrt(4.53319119f*k);
            float2 at=xz+drift;
            float2 u=(float2(dot(at,along),dot(at,across))*stretch*k+
                float2(time*omega*.86f,0.f))*.206f+float2(14.23f,-31.75f)*j;
            // Rotate the triangular support independently of the anisotropy.
            float2 rot=float2(cos(1.37f*j),sin(1.37f*j));
            u=float2(dot(rot,u),dot(float2(-rot.y,rot.x),u));
            float2 tile=floor(u+(u.x+u.y)*.3660254f);
            float2 local=u-tile+(tile.x+tile.y)*.211324865f;
            float2 step1=local.x>local.y ? float2(1,0) : float2(0,1);
            float height=0.f;
            float2 grad=0.f;
            float convex=0.f;
            [unroll] for(int n=0;n<3;++n) {
                float2 offset=n==0 ? float2(0,0) : (n==1 ? step1 : float2(1,1));
                float2 d=local-offset+(offset.x+offset.y)*.211324865f;
                float3 rnd=RainSurfaceHash(tile+offset+float2(73.7f,27.3f)*j);
                float a=6.2831853f*rnd.z+(rnd.y-.5f)*.50f*omega*time;
                float2 axis;
                sincos(a,axis.y,axis.x);
                // Differentiate the compact support too. Both height and slope
                // reach zero at its edge, even where the simplex changes.
                float t=max(0.f,1.f-2.f*dot(d,d));
                float t3=t*t*t;
                float value=dot(d,axis);
                height+=t3*t*value;
                grad+=t3*(t*axis-16.f*value*d);
                // Negative second derivative of t^4 dot(d,axis) along
                // propagation. rot carries the local wind into tile space.
                if(band>=1 && band<=4) {
                    float alongD=dot(d,rot);
                    convex+=16.f*t*t*(t*(value+2.f*alongD*dot(axis,rot))
                        -12.f*value*alongD*alongD);
                }
            }
            float2 g=float2(rot.x*grad.x-rot.y*grad.y,rot.y*grad.x+rot.x*grad.y);
            float2 facing=along*g.x+across*(spread*g.y);
            float crest=height*10.f;
            float2 localSlope=facing*((2.04f-.046f*j)*bandMask*(1.f+.33f*crest));
            slope+=localSlope;
            if(band<=3) swellSlope+=localSlope;
            // Use only resolvable intermediate crests to initiate a break.
            // Smaller waves fragment an existing lip but cannot create one.
            if(band>=1 && band<=4) {
                float resolved=1.f-smoothstep(.34f,1.26f,span);
                fold+=convex*resolved;
                lipSlope+=g.x*resolved;
                lipRate-=along*(.206f*k*convex*resolved);
            }
            if(band>=5) chop+=crest*(1.f-smoothstep(.42f,1.4f,span));
            relief+=crest*.84f*bandMask/(1.f+4.f*k);
            // Carry small ripples with the longer surface, in world units.
            // Use unfiltered values so the phase cannot depend on the view.
            drift=drift*.48f+facing*(.302f/k);
        }
        float windSea=smoothstep(.22f,.96f,breeze);
        float amplitude=.057f+.029f*breeze;
        // Leave the main swell travelling on its own time scale. Short
        // capillary ripples and aeration decline sooner in sheltered air.
        float windLift=smoothstep(.16f,.76f,breeze);
        float2 longSlope=swellSlope*amplitude*lerp(.83f,1.f,windLift);
        float curvature=fold*.172f;
        float ridge=smoothstep(.62f,2.24f,curvature+.21f*relief);
        // A breaking front lives on just one side of the crest. Broaden
        // the profile for the projected pixel while conserving its area.
        float acrossLip=max(abs(dot(lipRate,dxWorld)),abs(dot(lipRate,dyWorld)));
        float halfWidth=.31f+.08f*windSea;
        float lipWidth=sqrt(halfWidth*halfWidth+.37f*acrossLip*acrossLip);
        float lipPosition=(lipSlope-.38f+.085f*chop)/lipWidth;
        float lip=exp2(-1.45f*lipPosition*lipPosition)*(halfWidth/lipWidth);
        float hollow=smoothstep(.12f,1.86f,-relief-.19f*curvature);
        float2 ripple=(slope-swellSlope)*amplitude*lerp(.55f,1.f,windLift);
        // Preserve broad faces through the chop. Sharpen the side
        // nearing overturn, with a gentler lee and sheltered trough.
        float steepMix=windSea*(1.f-smoothstep(2.f,10.f,footprint));
        slope=longSlope*(1.25f+.25f*ridge+.12f*steepMix)+
            ripple*(.92f+.17f*ridge-.1f*hollow+.15f*steepMix);
        float3 swellN=normalize(float3(-longSlope.x*1.34f,1.f,-longSlope.y*1.34f));
        float3 N=normalize(float3(-slope.x,1,-slope.y));
)AERIAL" R"AERIAL(        float3 L=normalize(sunDirection.xyz);
        float3 R=reflect(-V,N);
        float day=smoothstep(-.09f,.22f,L.y);
        float3 low=material.rgb/material.a;
        float y=dot(low,float3(.2126f,.7152f,.0722f));
        float lit=saturate(sunColorIntensity.a);
        float3 skyIrradiance=lerp(fogColor.rgb,skyColor.rgb,.64f);
        float3 dome=lerp(float3(.42f,.61f,.82f),saturate(skyIrradiance),.57f);
        float3 horizon=lerp(dome,float3(.80f,.89f,.97f),.58f);
        float ndv=saturate(dot(N,V));
        float fresnel=.0204f+.9796f*pow(1.f-ndv,5.f);
        float flat=.0204f+.9796f*pow(1.f-saturate(V.y),5.f);
        float dusk=1.f-smoothstep(.09f,.42f,L.y);
        float3 skyTint=lerp(float3(1,1,1),float3(1.24f,.91f,.66f),dusk);
        float3 reflected=lerp(horizon,dome,sqrt(saturate(R.y)))*skyTint;
        // Broad slope distributions occlude back-facing facets. Blend
        // their return toward adjacent water instead of a white horizon.
        float masking=smoothstep(-.25f,.11f,R.y);
        float skyView=saturate(.34f+1.45f*y);
        // The probe carries the actual sky, with planar and SSR input
        // already included. Limit amplification at very low coverage.
        float split=layered ? smoothstep(96.f,148.f,cameraPositionTime.y) : 0.f;
        float3 probe=env.rgb/max(.033f,env.a);
        float3 incident=lerp(reflected*skyView,probe,.82f*smoothstep(.008f,.08f,env.a)*split);
        float3 skyTerm=incident*(fresnel-flat)*lerp(.24f,1.f,masking);
        skyTerm=max(skyTerm,-env.rgb*.85f-baseBody*.15f);
        // Downwelling sky and the incident beam enter the water at
        // different angles. Integrate the return of a homogeneous column
        // along the refracted view, relative to normal incidence.
        float viewT=sqrt(.4375f+.5625f*saturate(V.y)*saturate(V.y));
        float sunT=sqrt(.4375f+.5625f*saturate(L.y)*saturate(L.y));
        float skyPath=1.74f/(1.f+viewT/.74f);
        float sunPath=2.f*sunT/(viewT+sunT);
        float face=dot(N.xz,L.xz);
        float rim=saturate(.42f+relief*.42f);
        float3 downSky=max(0.f,skyIrradiance)*skyPath;
        float3 downSun=max(0.f,sunColorIntensity.rgb)*lit*sunPath*smoothstep(.035f,.59f,L.y);
        // Partition the added in-scattering before applying the cloud
        // transmittance. A shaded facet still receives the diffuse dome.
        float3 albedo=float3(.021f,.127f,.176f)*(1.f-flat)*(.85f+.15f*rim);
        float3 skyFill=albedo*downSky*lerp(.90f,.68f,split);
        float3 solarFill=albedo*downSun*.37f;
        float3 fill=max(skyFill+solarFill-baseBody*.42f,0.f);
        float3 directFill=fill*solarFill/max(skyFill+solarFill,.0001f)*split;
        float3 body=baseBody+fill-directFill;
        float facet=clamp(face*(1.25f+lit)+.29f*(rim-.44f),-.35f,.46f);
        // Skylight response follows the visible slope even in shadow.
        float viewFace=clamp(dot(N.xz,V.xz)*1.7f,-.26f,.26f);
        float reliefLight=clamp(facet+.32f*(rim-.42f)-viewFace*.55f,-.48f,.57f);
        float3 diffuse=body*(1.f+lerp(facet,reliefLight,split));
        float swellLit=dot(swellN.xz,L.xz);
        float swellView=dot(swellN.xz,V.xz);
        float angle=saturate(1.f-V.y);
        float shelter=hollow*saturate(.52f+1.4f*angle-2.8f*swellView);
        float sunExposure=saturate(.82f+2.7f*swellLit-.44f*hollow);
        float transmission=saturate(.52f-1.8f*swellView-1.15f*swellLit);
        float3 clearCrest=float3(.023f,.218f,.172f)*lerp(.46f,1.f,windLift)*ridge*(.30f+.70f*lip)*(.36f+.64f*transmission)*(1.f-flat);
        float3 crestSky=clearCrest*downSky*.54f;
        float3 crestSun=clearCrest*downSun*(.20f+.55f*transmission);
        diffuse=diffuse*(1.f-.19f*shelter)+crestSky;
        float solarCos=saturate(dot(R,L));
        float glint=(.7f*pow(solarCos,82.f)+1.4f*pow(solarCos,320.f))*lit*
            skyView*smoothstep(.02f,.18f,L.y)*smoothstep(.02f,.18f,R.y);
        float3 sparkle=sunColorIntensity.rgb*skyTint*glint*.26f;
        float3 directional=(beam.rgb+directFill)*(1.f+facet)+sparkle*split;
        float3 reflectedLight=env.rgb*(1.f-viewFace*.56f*split)+skyTerm*lerp(.72f,1.08f,split);
        // Receive the same sky and cloud-attenuated beam as the water.
        // Foam replaces a fraction of both returns; never add white to fog.
        float breakForce=curvature+.24f*relief+.16f*chop+1.2f*dot(longSlope,W);
        float windDrive=smoothstep(.19f,.69f,breeze+.08f*saturate(waterLightingParams.z));
        float foamJoin=layered?smoothstep(96.f,132.f,altitude):0.f;
        float threshold=lerp(2.18f,1.21f,windSea);
        float cap=smoothstep(threshold,threshold+.86f,breakForce)*ridge*lip*
            (.34f+.57f*windSea)*windDrive*(1.f-smoothstep(3.f,12.f,footprint))*foamJoin;
        float submergedAir=0.f;
        // Backtrace on the physical ocean, then apply the previous
        // camera's curved-world mapping. A newly visible patch starts dry.
        [branch] if(foamAge.w>.5f && layered) {
            float2 prior=0.f;
            [branch] if(foamAge.w>1.5f) {
                float3 source=input.worldPosition;
                source.xz-=foamTransport.zw;
                float4 oldClip=WorldCurvaturePreviousClip(source);
                float2 oldUv=(oldClip.xy/max(.001f,oldClip.w)*float2(.5f,-.5f)+.5f)*foamUv.xy;
                float2 pixel=foamUv.zw;
                [branch] if(oldClip.w>.01f && all(oldUv>=pixel*.5f) && all(oldUv<=foamUv.xy-pixel*.5f)) {
                    prior=aerialFoam.SampleLevel(sceneSampler,oldUv,0);

                }
            }
            // The active lip replenishes a fast pool. Its loss feeds the
            // slow pool with the integrated two-exponential transfer.
            float fresh=max(cap,prior.x*foamAge.y);
            float faded=saturate(prior.y*foamAge.z+prior.x*.60f*(foamAge.z-foamAge.y));
            foamWrite=float2(fresh,faded);
            float breakup=saturate(.78f+.19f*chop+.07f*relief);
            float residual=(fresh-cap)*.55f+faded*.44f*breakup;
            float coverage=max(cap,residual);
            submergedAir=(.44f*fresh+.26f*faded)*split*(1.f-smoothstep(2.6f,10.f,footprint));
            float detailWeight=(1.f-smoothstep(.52f,3.55f,footprint))*smoothstep(.001f,.038f,coverage);
            [branch] if(detailWeight>.0001f) {
                // Anchor to the current while allowing local, wave-driven
                // deformation. The orientation never snaps on wind changes.
                float2 p=xz-foamTransport.xy;
                float2 advected=float2(.824f*p.x+.5666f*p.y,.824f*p.y-.5666f*p.x);
                float2 bend=float2(FoamNoise2D(.219f*advected+14.53f),
                                   FoamNoise2D(.267f*advected.yx-37.15f))-.5f;
                float2 displaced=advected+3.19f*bend+longSlope*1.24f;
                float2 pores=WhitewaterOpenings(.233f*displaced,footprint*.087f);
                float coarse=FoamNoise2D(.132f*displaced.yx+17.2f);
                float grain=FoamNoise2D(float2(.68f*p.x-.72f*p.y,.72f*p.x+.68f*p.y)*.71f+1.37f*bend);
                float grainWeight=1.f-smoothstep(.38f,1.84f,footprint);
                float voids=smoothstep(.21f,.79f,lerp(.50f,grain,grainWeight)+.34f*bend.x+.22f*(coarse-.5f));
                // The front is still thick. As the entrained air ages,
                // larger openings survive and thinner films drain first.
                float drained=saturate(faded/max(.009f,faded+.56f*fresh));
                float dissolve=saturate(.74f*drained+.21f*coarse+.15f*bend.x);
                float openFilm=.06f+pores.x*(.72f+1.5f*dissolve)+pores.y*(1.37f-.88f*dissolve);
                float sheet=lerp(.96f,openFilm,.67f+.31f*dissolve);
                float streak=lerp(.41f+.97f*voids,.065f+1.76f*voids*voids,dissolve);
                float remnant=sheet*streak*(1.48f+.70f*coarse)*lerp(.48f,1.0f,smoothstep(.005f,.13f,coverage));
                float lipOpacity=.53f+.97f*voids+.46f*pores.y+.19f*pores.x;
                float belt=smoothstep(.09f,.85f,coarse+.13f*bend.y);
                cap=saturate(cap*lerp(1.f,lipOpacity*(.57f+1.02f*belt),detailWeight));
                residual*=lerp(1.f,remnant,detailWeight);
            }
            cap+=(1.f-cap)*saturate(residual)*foamJoin*(1.f-smoothstep(3.f,12.f,footprint));
        }
        // Diffuse return from entrained air. The low-frequency water
        // already contains haze, so keep that floor in the whitewater.
        float3 foamSky=max(downSky*float3(.84f,.88f,.90f),low*.75f+dome*.24f);
        float3 foamSun=downSun*(.26f+.22f*sunExposure);
        float3 scattered=diffuse+reflectedLight*(1.f-.24f*shelter);
        scattered=lerp(scattered,foamSky,cap);
        float3 sunReturn=directional*(.79f+.24f*sunExposure-.15f*hollow)+crestSun;
        // Bubbles below the white lip scatter a tinted return through
        // the face. Keep the diffuse sky and shadowed direct light separate.
        float mixedAir=saturate(.86f*cap+submergedAir)*(1.f-flat);
        float3 bubbleColour=float3(.055f,.225f,.235f)*mixedAir;
        // The layer already contains diffuse + reflection. Only the
        // diffuse area below clear water transmits the sky return.
        scattered+=bubbleColour*downSky*(.79f*(1.f-cap));
        sunReturn+=bubbleColour*downSun*(.45f+.56f*sunExposure);
        directional=lerp(directional,lerp(sunReturn,foamSun,cap),split);
        float3 radiance=max(.38f*body,scattered)+
            directional*fallback+sparkle*(1.f-split);
        float keep=1.f-smoothstep(.32f,.78f,y);
        float visibility=flightWeight*day*keep*(1.f-.72f*saturate(waterLightingParams.z));
        material.rgb=lerp(material.rgb,radiance*material.a,visibility);
        beam.rgb=lerp(beam.rgb,directional,visibility);
    }
    AerialSeaOutput output;
    output.beam=layered ? float4(clamp(beam.rgb,0.f,65000.f),3.f+fallback) : 0.f;
    output.color=float4(material.rgb/material.a,1);
    // Vision and foam never share a draw. Target 2 is unbound otherwise.
    output.glow=aerialSampling.x>0 ? aerialSeaGlow.SampleLevel(sceneSampler,uv,0)/material.a : float4(foamWrite,0,0);
    return output;
}
)AERIAL";

// The material grid is coarser than the display at high altitude. Integrate
// the neighbourhood around its bilinear reconstruction, within wet coverage.
inline constexpr char kFarWaterFilter[] = R"FILTER(
    [branch] if (aerialSampling.x < 0 && material.a > .999f) {
        float2 offset = halfTexel * 1.5f;
        float2 hi = aerialSampling.zw - halfTexel;
        float4 a = aerialSeaColor.SampleLevel(sceneSampler,clamp(uv+offset,halfTexel,hi),0);
        float4 b = aerialSeaColor.SampleLevel(sceneSampler,clamp(uv-offset,halfTexel,hi),0);
        float4 c = aerialSeaColor.SampleLevel(sceneSampler,clamp(uv+float2(offset.x,-offset.y),halfTexel,hi),0);
        float4 d = aerialSeaColor.SampleLevel(sceneSampler,clamp(uv+float2(-offset.x,offset.y),halfTexel,hi),0);
        if (min(min(a.a,b.a),min(c.a,d.a)) > .999f) {
            float4 sum = a+b+c+d;
            material.rgb = lerp(material.rgb,sum.rgb * (material.a / sum.a),-aerialSampling.x);
        }
    }
)FILTER";

inline ComPtr<ID3D11PixelShader> filteredResolve;
inline bool filterAttempted=false;
inline ID3D11PixelShader* FilteredResolve()
{
    if (!filterAttempted) {
        filterAttempted=true;
        std::string ending=kResolveShader;
        const auto at=ending.find("    float4 beam=aerialSeaBeam");
        if (at!=std::string::npos) {
            ending.insert(at,kFarWaterFilter);
            const auto source=OceanInteractionRender::baseWater+ending;
            const auto blob=CompileShader(source.c_str(),"PSAerialWaterResolve","ps_5_0",ShaderCacheAccess::OptionalOptimized);
            if (blob) g_renderer.device->CreatePixelShader(blob->GetBufferPointer(),blob->GetBufferSize(),nullptr,&filteredResolve);
        }
        if (!filteredResolve) OceanInteractionV2Controls::error="Missing or invalid distant-water resolve shader.";
    }
    return filteredResolve.Get();
}

struct ColorTarget
{
    ComPtr<ID3D11RenderTargetView> rtv;
    ComPtr<ID3D11ShaderResourceView> srv;
};
struct Targets
{
    ColorTarget material, glow, beam;
    ComPtr<ID3D11DepthStencilView> depth;
    UINT width=0, height=0;
};
inline Targets targets;
// Only the two coverage channels persist. Never carry lit RGB, cloud
// shadows, fog or the ship silhouette from one camera pose to the next.
struct FoamPage : ColorTarget
{
    UINT width=0,height=0;
};
struct FoamMemory
{
    FoamPage page[2];
    UINT read=0;
    uint64_t frame=0;
    uint32_t worldSeed=0,weatherSeed=0;
    XMFLOAT2 velocity{};
    double offsetX=0,offsetZ=0;
    XMFLOAT4 eyeTime{};
    XMFLOAT4 forward{};
    float viewWidth=0,viewHeight=0;
    bool valid=false;
};
inline FoamMemory foam;
struct ResolveSettings
{
    XMFLOAT4 rate{};
    XMFLOAT4 age{};      // dt, fresh survival, remnant survival, mode
    XMFLOAT4 historyUv{}; // used fraction and texel size of the previous page
    XMFLOAT4 transport{}; // flow integral in xz, and one-frame backtrace
};
static_assert(sizeof(ResolveSettings)==4*sizeof(XMFLOAT4));
inline bool PrepareFoam(const D3D11_VIEWPORT& vp,const WaterConstantBuffer& water,ResolveSettings& settings)
{
    const auto& eye=water.cameraPositionTime;
    if(!g_renderer.lowResTexture)return false;
    D3D11_TEXTURE2D_DESC desc{};
    g_renderer.lowResTexture->GetDesc(&desc);
    if(desc.SampleDesc.Count!=1 || desc.ArraySize!=1 || !desc.Width || !desc.Height)return false;
    // On an adaptive render-size change keep the old SRV at its own
    // extent. Only the page bound for writing must match the current MRT.
    const auto& previous=foam.page[foam.read];
    auto& dst=foam.page[1u-foam.read];
    if(dst.width!=desc.Width || dst.height!=desc.Height) {
        dst={};
        dst.width=desc.Width;dst.height=desc.Height;
        desc.Format=DXGI_FORMAT_R16G16_FLOAT;
        desc.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
        desc.Usage=D3D11_USAGE_DEFAULT;
        desc.MipLevels=1;desc.CPUAccessFlags=0;desc.MiscFlags=0;
        ComPtr<ID3D11Texture2D> image;
        if(FAILED(g_renderer.device->CreateTexture2D(&desc,nullptr,&image)) ||
           FAILED(g_renderer.device->CreateRenderTargetView(image.Get(),nullptr,&dst.rtv)) ||
           FAILED(g_renderer.device->CreateShaderResourceView(image.Get(),nullptr,&dst.srv))) {
            dst.rtv.Reset();dst.srv.Reset();
            WriteRuntimeDiagnostic("foam_memory","allocation failed, instantaneous caps only");
            return false;
        }
    }
    if(!dst.rtv)return false;
    const auto& forward=WorldCurvature::current.forward;
    const float dx=eye.x-foam.eyeTime.x,dy=eye.y-foam.eyeTime.y,dz=eye.z-foam.eyeTime.z;
    const float alignment=forward.x*foam.forward.x+forward.y*foam.forward.y+forward.z*foam.forward.z;
    const float elapsed=eye.w-foam.eyeTime.w;
    // Cloud history is deliberately reset on resize. The renderer's frame
    // serial remains monotonic and tells us if the sea itself skipped a draw.
    const bool sameVoyage=foam.worldSeed==g_game.worldSeed && foam.weatherSeed==g_game.weatherSeed;
    const bool reuse=foam.valid && previous.srv && WorldCurvature::previousValid && sameVoyage &&
        TownGraphicsSettings::frame==foam.frame+1 && elapsed>=0.f && elapsed<=.25f &&
        dx*dx+dy*dy+dz*dz<64.f*64.f && alignment>.90f;
    if(!sameVoyage || elapsed<0.f)foam.offsetX=foam.offsetZ=0.;
    const float dt=reuse?elapsed:0.f;
    settings.age={dt,std::exp2(-dt/.52f),std::exp2(-dt/1.56f),reuse?2.f:1.f};
    if(reuse) {
        settings.historyUv={foam.viewWidth/previous.width,foam.viewHeight/previous.height,
            1.f/previous.width,1.f/previous.height};
    }
    foam.worldSeed=g_game.worldSeed;foam.weatherSeed=g_game.weatherSeed;
    // Advect the pattern by the integral of the current. Multiplying the
    // instantaneous flow by level uptime would translate all foam on a gust.
    const auto& flow=water.oceanFlowParams;
    const float wx=flow.z+.001f,wz=flow.w;
    const float f=std::clamp((water.waterLightingParams.x-.22f)/.74f,0.f,1.f);
    const float wind=(.12f+.39f*f*f*(3.f-2.f*f))/std::sqrt(std::max(1.e-8f,wx*wx+wz*wz));
    const float vx=flow.x*.62f+wx*wind,vz=flow.y*.62f+wz*wind;
    const float dxFoam=.5f*dt*(vx+foam.velocity.x),dzFoam=.5f*dt*(vz+foam.velocity.y);
    foam.offsetX+=dxFoam;foam.offsetZ+=dzFoam;
    foam.velocity={vx,vz};
    settings.transport={float(foam.offsetX),float(foam.offsetZ),dxFoam,dzFoam};
    foam.eyeTime=eye;foam.forward=forward;
    foam.viewWidth=vp.Width;foam.viewHeight=vp.Height;
    foam.frame=TownGraphicsSettings::frame;
    static bool reported=false;
    if(reuse && !reported) {
        reported=true;
        std::ostringstream s;
        s<<"reproject "<<dst.width<<"x"<<dst.height<<" viewport="<<vp.Width<<"x"<<vp.Height<<" dt="<<dt;
        WriteRuntimeDiagnostic("foam_memory",s.str());
    }
    return true;
}

inline ComPtr<ID3D11Buffer> vertices, indices, sampling, displacement;
inline ComPtr<ID3D11PixelShader> resolve, optical, voyageOptical;
inline ComPtr<ID3D11PixelShader> voyageOptimizedOptical;
inline constexpr char kReflectionBrush[] = R"REFBRUSH(    [branch] if(cloudBrushDomain.w>.5f)
    {
        float paintedMass=0.0f,erase=1.0f;
        [loop] for(int layer=0;layer<8;++layer)
        {
            float4 band=cloudBrushLayers[layer];if(band.w<.5f)continue;
            if(band.z>.5f)
            {
                float projection=(band.x+band.y*.5f)/max(reflectedRay.y+.20f,.14f);
                float brush=CloudBrushLayerAt(worldXZ+reflectedRay.xz*projection,layer);
                paintedMass=max(paintedMass,max(brush,0.0f));
            }
            float h=(cloudBrushBounds.w-band.x)/band.y;
            if(h>0.0f&&h<1.0f)
            {
                float brush=CloudBrushLayerAt(cloudXZ,layer);
                float feather=smoothstep(0.0f,.12f,h)*(1.0f-smoothstep(.88f,1.0f,h));
                erase=min(erase,1.0f+min(brush,0.0f)*feather);
            }
        }
        cloudMass=max(cloudMass*erase,paintedMass);
    }
)REFBRUSH";

inline std::string NaturalOpticalSource(std::string source)
{
    const auto at=source.find(kReflectionBrush);
    if(at==std::string::npos || source.find(kReflectionBrush,at+1)!=std::string::npos) return {};
    source.erase(at,sizeof(kReflectionBrush)-1);
    return source;
}

inline bool CanUseNaturalOptics(const WaterConstantBuffer& water)
{
    const bool probe=water.weatherResolveParams.z>.5f && CloudVolume::SeaCloudProbeReady();
    const bool noBrush=CloudBrushGpu::uploadedLayout && CloudBrushGpu::previous.domain.w<=.5f;
    return probe || noBrush;
}

// Only the distant voyage variant exports three targets. Keep the
// standalone, native, brush and vision shader signatures independent.
inline std::string SplitVoyageOptical(std::string source)
{
    struct Change { const char* before; const char* after; };
    static constexpr Change changes[] = {
        {R"OPTOLD(float4 PSMain(VSOut input,out float4 solarFlux : SV_TARGET1) : SV_TARGET0)OPTOLD", R"OPTNEW(float4 PSVoyageDistantOptical(VSOut input,out float4 solarFlux : SV_TARGET1,
    out float4 environment : SV_TARGET2) : SV_TARGET0)OPTNEW"},
        {R"OPTOLD(    solarFlux=0;)OPTOLD", R"OPTNEW(    solarFlux=0; environment=0;)OPTNEW"},
        {R"OPTOLD(    float3 finiteWaterBase = waterColor;)OPTOLD", R"OPTNEW(    float3 finiteWaterBase = waterColor;
    // Keep the subsurface grade and trough darkening off the sky return.
    float layerWeight=(cinematicLook>.99f && waterObjectParams.y>.5f && horizonSunColorReady.w!=2.f)
        ? smoothstep(96.f,148.f,cameraPositionTime.y) : 0.f;
    waterColor=lerp(refraction,reflection*(1.f-layerWeight),reflectionWeight);)OPTNEW"},
        {R"OPTOLD(    waterColor+=nativeSun*cloudSunT;)OPTOLD", R"OPTNEW(    waterColor+=nativeSun*(cloudSunT*(1.f-layerWeight));)OPTNEW"},
        {R"OPTOLD(        solarFlux=float4(clamp(throughAir*clearSurface,0.f,65000.f),1.f+cloudSunT);)OPTOLD", R"OPTNEW(        // Premultiply by clear-water coverage. Remove fog in-scattering
        // from both auxiliary targets so it is added exactly once on RT0.
        float uncovered=clearSurface*layerWeight;
        float weight=reflectionWeight*(1.f-transparency*(1.f-reflectionWeight)*.22f);
        float3 env=ApplyDepthFog(reflection*gain,waterDepth,input.worldPosition)
                  -ApplyDepthFog(0.f,waterDepth,input.worldPosition);
        environment=float4(clamp(env*uncovered*weight,0.f,65000.f),weight);
        solarFlux=float4(clamp(throughAir*uncovered,0.f,65000.f),layerWeight>0.f ? 1.f+cloudSunT : 0.f);)OPTNEW"},
        {R"OPTOLD(                solarFlux.rgb*=1.f-skyConvergence;)OPTOLD", R"OPTNEW(                solarFlux.rgb*=1.f-skyConvergence;
                environment.rgb*=1.f-skyConvergence;)OPTNEW"},
        {R"OPTOLD(        waterColor = WaterColorNonFinite(finiteWaterBase) ? skyColor.rgb * 0.18f : finiteWaterBase;)OPTOLD", R"OPTNEW(    {
        waterColor = WaterColorNonFinite(finiteWaterBase) ? skyColor.rgb * 0.18f : finiteWaterBase;
        environment=0; solarFlux=0;
    }
    if(WaterColorNonFinite(environment.rgb)) environment=0;)OPTNEW"},
    };
    for(const auto& change:changes) {
        const auto at=source.find(change.before);
        if(at==std::string::npos || source.find(change.before,at+1)!=std::string::npos)
            throw std::runtime_error("Distant water optical source mismatch");
        source.replace(at,std::char_traits<char>::length(change.before),change.after);
    }
    return source;
}

inline constexpr const char* kReplayShader=R"SEAREPLAY(
struct VSOut
{
    float4 position : SV_POSITION;
    float3 worldPosition : TEXCOORD0;
    float3 viewPosition : TEXCOORD1;
    float4 waterData : TEXCOORD2;
    float4 clipPosition : TEXCOORD3;
    float2 localXZ : TEXCOORD4;
    float4 surfaceData : TEXCOORD5;
    float2 baseWorldXZ : TEXCOORD6;
    // Raw natural geometry, not a whitecap/history mask: signed world-metre
    // ambient height, four-octave detail height, macro amplitude, geometry gain.
    float4 crestGeometry : TEXCOORD7;
    float2 opticalAuxSlope : TEXCOORD8;
};
struct PackedWaterPoint {float4 clip : POSITION; float3 world : TEXCOORD0;};
VSOut VSAerialSeaReplay(PackedWaterPoint inPoint)
{
    VSOut vertex=(VSOut)0;
    vertex.position=inPoint.clip;
    vertex.worldPosition=inPoint.world;
    vertex.clipPosition=inPoint.clip;
    return vertex;
}
)SEAREPLAY";

inline ComPtr<ID3D11GeometryShader> capture,indexedCapture;
inline ComPtr<ID3D11VertexShader> replayVs;
inline ComPtr<ID3D11InputLayout> replayLayout;
inline ComPtr<ID3D11Buffer> transformed;
inline float meshRadius=0;
inline UINT indexCount=0;
inline ComPtr<ID3D11Buffer> middleVertices,middleIndices;
inline float middleRadius=0.f;
inline UINT middleIndexCount=0;
inline ComPtr<ID3D11Buffer> angleVertices,angleIndices;
inline unsigned angleBuiltCells=0,angleSelectedCells=0,angleBuiltRelief=0;
inline float angleBuiltRadius=0,angleLastStep=-1,angleLastDraw=-1;
inline float effectiveDensity=0,densityTime=-1;
inline UINT angleIndexCount=0;
inline bool active=false;
inline UINT viewportWidth=0,viewportHeight=0;

inline void Clear()
{
    filteredResolve.Reset(); filterAttempted=false;
    angleVertices.Reset();angleIndices.Reset();angleBuiltCells=angleSelectedCells=0;
    angleBuiltRadius=0;angleIndexCount=0;angleLastStep=angleLastDraw=densityTime=-1;effectiveDensity=0;
    foam={}; targets={}; middleVertices.Reset();middleIndices.Reset();middleRadius=0;middleIndexCount=0;
    capture.Reset(); indexedCapture.Reset(); replayVs.Reset(); replayLayout.Reset(); transformed.Reset();
    vertices.Reset(); indices.Reset(); sampling.Reset(); displacement.Reset(); resolve.Reset(); optical.Reset(); voyageOptical.Reset(); voyageOptimizedOptical.Reset();
    meshRadius=0; indexCount=0; active=false;
}

inline void Initialize(const std::string& waterShader)
{
    const auto shader=CompileShader(waterShader+kResolveShader,"PSAerialWaterResolve","ps_5_0");
    ThrowIfFailed(g_renderer.device->CreatePixelShader(shader->GetBufferPointer(),shader->GetBufferSize(),
        nullptr,&resolve),"Aerial sea resolve shader");
    const auto material=CompileShader(kMaterialPrefix+waterShader+kMaterialEntry,"PSAerialWaterMaterial","ps_5_0");
    ThrowIfFailed(g_renderer.device->CreatePixelShader(material->GetBufferPointer(),material->GetBufferSize(),
        nullptr,&optical),"Aerial sea material shader");
    PirateGraphicsDX11::EnsureShowcaseShaders();
    // D3D11 uses the preceding domain shader signature as a pass-through
    // geometry stage, simultaneously rasterizing the material and streaming its vertices.
    const auto domain=CompileShader(waterShader,"DSMain","ds_5_0");
    const D3D11_SO_DECLARATION_ENTRY stream[]{
        {0,"SV_POSITION",0,0,4,0},{0,"TEXCOORD",0,0,3,0}};
    const UINT streamStride=7*sizeof(float);
    ThrowIfFailed(g_renderer.device->CreateGeometryShaderWithStreamOutput(domain->GetBufferPointer(),
        domain->GetBufferSize(),stream,2,&streamStride,1,0,nullptr,&capture),"Aerial sea geometry stream");
    // The indexed vertex stage has its own compiled output signature. If the
    // driver declines VS stream capture, keep the original domain-stage replay.
    const auto indexed=CompileShader(waterShader+std::string(kShowcaseWaterNoTessEntry),"VSNoTessMain","vs_5_0");
    g_renderer.device->CreateGeometryShaderWithStreamOutput(indexed->GetBufferPointer(),
        indexed->GetBufferSize(),stream,2,&streamStride,1,0,nullptr,indexedCapture.ReleaseAndGetAddressOf());
    const auto replay=CompileShader(kReplayShader,"VSAerialSeaReplay","vs_5_0");
    ThrowIfFailed(g_renderer.device->CreateVertexShader(replay->GetBufferPointer(),replay->GetBufferSize(),
        nullptr,&replayVs),"Aerial sea replay shader");
    const D3D11_INPUT_ELEMENT_DESC data[]{
        {"POSITION",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"TEXCOORD",0,DXGI_FORMAT_R32G32B32_FLOAT,0,16,D3D11_INPUT_PER_VERTEX_DATA,0}};
    ThrowIfFailed(g_renderer.device->CreateInputLayout(data,2,replay->GetBufferPointer(),
        replay->GetBufferSize(),&replayLayout),"Aerial sea replay layout");
    // The hull and material stages use separate b12 settings.
    D3D11_BUFFER_DESC desc{};
    desc.Usage=D3D11_USAGE_DEFAULT; desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER; desc.ByteWidth=sizeof(ResolveSettings);
    ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,nullptr,&sampling),"Aerial sea sample rate");
    desc.ByteWidth=sizeof(XMFLOAT4);desc.Usage=D3D11_USAGE_IMMUTABLE;
    const XMFLOAT4 fullDisplacement{1,1,0,0};
    D3D11_SUBRESOURCE_DATA initial{}; initial.pSysMem=&fullDisplacement;
    ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,&initial,&displacement),"Aerial sea vertex displacement");
}

// R5's radial LOD spends most of its short edges directly under the eye. At
// oblique angles a single radial edge can span several visible long waves.
// Subdivide only that band. Both seams use the original vertex indices and
// the outer horizon, horizon-facing middle grid and stream replay stay intact.
template<class Vertices>
inline void RefineSwellRings(Vertices& points,std::vector<uint32_t>& triangles,unsigned cells,unsigned relief)
{
    if(cells>=128 || !relief)return;
    const unsigned half=cells/2,stride=cells+1;
    const float amount=float((128-cells)*relief)/(80.f*8.f);
    const auto radius=[&](unsigned ring){return points[half*stride+half+ring].position.x;};
    const auto target=[&](float r){return (8.f+.000075f*r*r)/amount;};
    unsigned first=1,last=1;
    while(first<half && radius(first)-radius(first-1)<=target(radius(first)))++first;
    if(first==half || radius(first)>700.f)return;
    while(last<half && radius(last)<700.f)++last;
    std::vector<uint32_t> result;
    result.reserve(triangles.size()+16000);
    // Preserve untouched triangles and their original alternating diagonals.
    for(unsigned z=0;z<cells;++z)for(unsigned x=0;x<cells;++x) {
        const unsigned layer=std::max({x<half?half-x:x+1-half,z<half?half-z:z+1-half});
        if(layer>=first && layer<=last)continue;
        const size_t start=(size_t(z)*cells+x)*6;
        result.insert(result.end(),triangles.begin()+start,triangles.begin()+start+6);
    }
    const auto ringRow=[&](unsigned ring,float r,unsigned steps,bool original,std::vector<uint32_t>& row) {
        row.clear();row.reserve(4*steps);
        for(unsigned side=0;side<4;++side)for(unsigned i=0;i<steps;++i) {
            if(original) {
                const unsigned low=half-ring,high=half+ring;
                const unsigned x=side==0?low+i:side==1?high:side==2?high-i:low;
                const unsigned z=side==0?low:side==1?low+i:side==2?high:high-i;
                row.push_back(z*stride+x);
            } else {
                const float u=2.f*float(i)/float(steps)-1.f;
                const float x=side==0?u:side==1?1.f:side==2?-u:-1.f;
                const float z=side==0?-1.f:side==1?u:side==2?1.f:-u;
                row.push_back(static_cast<uint32_t>(points.size()));
                points.push_back(PirateRender::WorldSeaRadialVertex(x,z,r));
            }
        }
    };
    std::vector<uint32_t> inner,outer;
    ringRow(first-1,radius(first-1),2*(first-1),true,inner);
    for(unsigned ring=first;ring<=last;++ring) {
        const float lo=radius(ring-1),hi=radius(ring);
        const unsigned layers=static_cast<unsigned>(std::ceil((hi-lo)/target(.5f*(lo+hi))));
        for(unsigned k=1;k<=layers;++k) {
            const float r=lo+(hi-lo)*float(k)/float(layers);
            const unsigned panelSteps=static_cast<unsigned>(std::ceil(2.f*r/target(r)));
            const unsigned steps=ring==last && k==layers ? 2*ring : std::max(2*ring,panelSteps);
            ringRow(ring,r,steps,k==layers && steps==2*ring,outer);
            // Both rows use equal angular parameter intervals on each quadrant.
            // Advance the smaller next interval; shared ring vertices remove T-junctions.
            const unsigned ni=static_cast<unsigned>(inner.size()),no=static_cast<unsigned>(outer.size());
            unsigned i=0,j=0;
            while(i<ni || j<no) {
                const auto a=inner[i%ni],b=outer[j%no];
                if((j+1)*ni<=(i+1)*no) {
                    result.insert(result.end(),{a,b,outer[(++j)%no]});
                } else {
                    result.insert(result.end(),{a,b,inner[(++i)%ni]});
                }
            }
            inner.swap(outer);
        }
    }
    triangles.swap(result);
}

template<unsigned fixedCells>
inline void EnsureSeaGrid(float radius,float& builtRadius,ComPtr<ID3D11Buffer>& vertexBuffer,
    ComPtr<ID3D11Buffer>& indexBuffer,UINT& builtCount,ComPtr<ID3D11Buffer>* stream,unsigned runtimeCells=fixedCells,unsigned relief=8)
{
    const unsigned cells=fixedCells ? fixedCells : runtimeCells;
    if(builtRadius==radius && (fixedCells || (angleBuiltCells==cells && angleBuiltRelief==relief)))return;
    // The central rings keep the same spacing when altitude extends the horizon.
    auto mesh=PirateRender::BuildWorldSeaMeshSource<fixedCells>(kWorldSeaMeshHalfSize,static_cast<int>(cells));
    std::vector<uint32_t> triangles(mesh.indices.begin(),mesh.indices.end());
    RefineSwellRings(mesh.vertices,triangles,cells,relief);
    if(radius>kWorldSeaMeshHalfSize) {
        std::vector<unsigned> edge(cells*4);
        unsigned n=0;
        for(unsigned x=0;x<=cells;++x)edge[n++]=x;
        for(unsigned z=1;z<=cells;++z)edge[n++]=z*(cells+1)+cells;
        for(unsigned x=cells;x-->0;)edge[n++]=cells*(cells+1)+x;
        for(unsigned z=cells-1;z>0;--z)edge[n++]=z*(cells+1);
        auto previous=edge;
        constexpr float ringSpacing=384.f;
        const double rings=std::ceil((double(radius)-kWorldSeaMeshHalfSize)/ringSpacing);
        if(triangles.size()+rings*edge.size()*6.>double(UINT_MAX)/sizeof(uint32_t))
            throw std::runtime_error("Aerial sea ring index buffer is too large");
        for(unsigned ring=1;ring<=static_cast<unsigned>(rings);++ring) {
            // Keep existing ring positions as the horizon grows or falls.
            const float scale=std::min(radius,kWorldSeaMeshHalfSize+ring*ringSpacing)/kWorldSeaMeshHalfSize;
            std::vector<unsigned> next(cells*4);
            for(size_t j=0;j<edge.size();++j) {
                auto vertex=mesh.vertices[edge[j]];
                vertex.position.x*=scale; vertex.position.z*=scale;
                next[j]=static_cast<unsigned>(mesh.vertices.size());
                mesh.vertices.push_back(vertex);
            }
            for(size_t j=0;j<edge.size();++j) {
                const auto k=(j+1)%edge.size();
                triangles.insert(triangles.end(),{previous[j],next[j],next[k],previous[j],next[k],previous[k]});
            }
            previous=next;
        }
    }
    D3D11_BUFFER_DESC desc{};
    desc.Usage=D3D11_USAGE_IMMUTABLE; desc.BindFlags=D3D11_BIND_VERTEX_BUFFER;
    desc.ByteWidth=static_cast<UINT>(mesh.vertices.size()*sizeof(Vertex));
    D3D11_SUBRESOURCE_DATA data{}; data.pSysMem=mesh.vertices.data();
    ComPtr<ID3D11Buffer> vb, ib;
    ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,&data,&vb),"Aerial sea vertices");
    desc.BindFlags=D3D11_BIND_INDEX_BUFFER; desc.ByteWidth=static_cast<UINT>(triangles.size()*sizeof(uint32_t));
    data.pSysMem=triangles.data();
    ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,&data,&ib),"Aerial sea indices");
    // A factor-one triangle patch generates exactly three vertices. Stream
    // output captures primitives before viewport clipping and before the depth test.
    if(stream) {
    if(triangles.size()>UINT_MAX/(7*sizeof(float)))
        throw std::runtime_error("Aerial sea triangle stream exceeds D3D11 buffer limits");
    desc.Usage=D3D11_USAGE_DEFAULT;
    desc.BindFlags=D3D11_BIND_STREAM_OUTPUT|D3D11_BIND_VERTEX_BUFFER;
    desc.ByteWidth=static_cast<UINT>(triangles.size()*7*sizeof(float));
    ComPtr<ID3D11Buffer> nextStream;
    ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,nullptr,&nextStream),"Aerial sea triangle stream");
    *stream=std::move(nextStream);
    }
    vertexBuffer=std::move(vb); indexBuffer=std::move(ib);
    builtCount=static_cast<UINT>(triangles.size()); builtRadius=radius;
    if constexpr(fixedCells==0) {angleBuiltCells=cells;angleBuiltRelief=relief;}
}

inline void EnsureTargets(UINT width,UINT height)
{
    if(targets.width==width && targets.height==height)return;
    Targets next;
    next.width=width; next.height=height;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=width; desc.Height=height; desc.MipLevels=1; desc.ArraySize=1; desc.SampleDesc.Count=1;
    desc.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
    desc.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
    for(auto* color:{&next.material,&next.glow,&next.beam}) {
        ComPtr<ID3D11Texture2D> texture;
        ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc,nullptr,&texture),"Aerial sea material texture");
        ThrowIfFailed(g_renderer.device->CreateRenderTargetView(texture.Get(),nullptr,&color->rtv),"Aerial sea material RTV");
        ThrowIfFailed(g_renderer.device->CreateShaderResourceView(texture.Get(),nullptr,&color->srv),"Aerial sea material SRV");
    }
    desc.Format=DXGI_FORMAT_D32_FLOAT; desc.BindFlags=D3D11_BIND_DEPTH_STENCIL;
    ComPtr<ID3D11Texture2D> depth;
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc,nullptr,&depth),"Aerial sea depth texture");
    ThrowIfFailed(g_renderer.device->CreateDepthStencilView(depth.Get(),nullptr,&next.depth),"Aerial sea depth view");
    targets=std::move(next);
}


inline float VisibleWaterDetailWeight(const WaterConstantBuffer& water)
{
    const auto smooth=[](float low,float high,float value) {
        const float t=std::clamp((value-low)/(high-low),0.f,1.f);
        return t*t*(3.f-2.f*t);
    };
    // Occluded direct light alone is insufficient: unlit blue waves remain
    // visible through clear air. Only relax shading density in a wet cloud bank.
    const float rain=smooth(.32f,.60f,water.waterParams.y);
    const float cloud=smooth(.48f,.72f,water.waterLightingParams.y);
    const float transmission=1.f-smooth(.14f,.37f,water.sunColorIntensity.w);
    return 1.f-rain*cloud*transmission;
}

// The least possible distance to the wave envelope is more informative than
// observer height when the lower edge of the viewport points toward the horizon.
inline float HorizonWaterBudget(const WaterConstantBuffer& water,float altitude,float focalScale)
{
    if(!(altitude>36.f && altitude<275.f))return 0.f;
    XMFLOAT4X4 p;
    XMStoreFloat4x4(&p,XMMatrixTranspose(water.projection));
    if(!(p._11>0.f && p._22>0.f && p._34==1.f && p._44==0.f) ||
        p._12!=0.f || p._21!=0.f || p._31!=0.f || p._32!=0.f ||
        p._14!=0.f || p._24!=0.f || p._41!=0.f || p._42!=0.f)return 0.f;
    // view is uploaded transposed. These rows are the right, up and forward
    // world axes. Use both half extents so camera roll cannot hide near water.
    const float rightY=XMVectorGetY(water.view.r[0]),upY=XMVectorGetY(water.view.r[1]);
    const float forwardY=XMVectorGetY(water.view.r[2]);
    if(!std::isfinite(rightY) || !std::isfinite(upY) || !(forwardY>-.36f && forwardY<.985f))return 0.f;
    const float horizontal=std::sqrt(std::max(0.f,1.f-forwardY*forwardY));
    const float extent=(std::abs(rightY)/p._11+std::abs(upY)/p._22)/horizontal;
    const float downward=(forwardY<0.f && -forwardY*extent>=horizontal) ? 1.f :
        (horizontal*extent-forwardY)/std::sqrt(1.f+extent*extent);
    // Include two viewport pixels of margin and the established 12-unit
    // crest envelope. A narrow lens retains visible material detail farther out.
    const float distance=(altitude-12.f)/(std::max(.015f,downward)+.003f)/focalScale;
    const auto smooth=[](float lo,float hi,float value){
        const float t=std::clamp((value-lo)/(hi-lo),0.f,1.f);
        return t*t*(3.f-2.f*t);
    };
    return smooth(36.f,55.f,altitude)*smooth(65.f,92.f,distance)*
        smooth(-.36f,-.10f,forwardY)*(1.f-smooth(230.f,275.f,altitude));
}

inline float SteepWaterBudget(const WaterConstantBuffer& water,float altitude)
{
    if(!(altitude>59.f && altitude<96.f))return 0.f;
    XMFLOAT4X4 p;
    XMStoreFloat4x4(&p,XMMatrixTranspose(water.projection));
    if(!(p._11>0.f && p._22>0.f && p._34==1.f && p._44==0.f) ||
        p._12!=0.f || p._21!=0.f || p._31!=0.f || p._32!=0.f ||
        p._14!=0.f || p._24!=0.f || p._41!=0.f || p._42!=0.f)return 0.f;
    const float forwardY=XMVectorGetY(water.view.r[2]);
    const float rightY=XMVectorGetY(water.view.r[0]),upY=XMVectorGetY(water.view.r[1]);
    if(!(forwardY<-.42f) || !std::isfinite(rightY) || !std::isfinite(upY))return 0.f;
    const float sx=1.f/p._11,sy=1.f/p._22;
    const float spread=std::abs(rightY)*sx+std::abs(upY)*sy;
    const float cornerLength=std::sqrt(1.f+sx*sx+sy*sy);
    const float leastDown=(-forwardY-spread)/cornerLength;
    if(!(leastDown>.10f))return 0.f;
    const float focalPixels=.5f*std::max(SceneRenderWidth()*p._11,SceneRenderHeight()*p._22);
    // Surface-to-raster projection satisfies ||J|| <= focal * ||view ray|| / view z.
    // For the assumed wave envelope, view z >= (altitude-12)/(-forwardY+spread).
    const float footprint=(altitude-12.f)/(focalPixels*cornerLength*(-forwardY+spread));
    const auto smooth=[](float lo,float hi,float x){
        const float t=std::clamp((x-lo)/(hi-lo),0.f,1.f);return t*t*(3.f-2.f*t);
    };
    return smooth(59.f,68.f,altitude)*smooth(.028f,.049f,footprint)*
        smooth(.10f,.28f,leastDown)*smooth(.42f,.62f,-forwardY);
}

inline float AngleSmooth(float lo,float hi,float value)
{
    const float t=std::clamp((value-lo)/(hi-lo),0.f,1.f);
    return t*t*(3.f-2.f*t);
}

inline float MiddleGridAngle(const WaterConstantBuffer& water,float height)
{
    const float downward=-XMVectorGetY(water.view.r[2]);
    const float pitch=AngleSmooth(.14f,.84f,downward);
    const float altitudeJoin=AngleSmooth(82.f,96.f,height);
    return pitch+(1.f-pitch)*altitudeJoin;
}

inline float ConnectedAngleBudget(const WaterConstantBuffer& water,float height,float resolutionScale)
{
    if(!(height>59.f && height<96.f) || resolutionScale>1.15f)return 0.f;
    XMFLOAT4X4 p;XMStoreFloat4x4(&p,XMMatrixTranspose(water.projection));
    if(!(p._11>0.f && p._22>0.f && p._34==1.f && p._44==0.f) ||
        p._12!=0.f || p._21!=0.f || p._31!=0.f || p._32!=0.f ||
        p._14!=0.f || p._24!=0.f || p._41!=0.f || p._42!=0.f)return 0.f;
    const float downward=-XMVectorGetY(water.view.r[2]);
    if(!std::isfinite(downward))return 0.f;
    const float middle=AngleSmooth(.14f,.36f,downward)*(1.f-AngleSmooth(.72f,.84f,downward));
    const float join=AngleSmooth(82.f,95.f,height);
    return .20f*AngleSmooth(59.f,68.f,height)*std::max(middle,join);
}

inline unsigned SelectMiddleGrid(float angle,float time)
{
    const int wanted=std::clamp(2*static_cast<int>(std::lround(64.f-40.f*angle)),48,128);
    if(!angleSelectedCells || time<angleLastDraw || time-angleLastDraw>.75f) {
        angleSelectedCells=static_cast<unsigned>(wanted);
        angleLastStep=time;
    } else if(time-angleLastStep>=.04f && static_cast<int>(angleSelectedCells)!=wanted) {
        // A cut or fast stick sweep can request the opposite endpoint in one frame.
        // Change by at most two cells per axis and never build two meshes in one draw.
        const int current=static_cast<int>(angleSelectedCells);
        angleSelectedCells=static_cast<unsigned>(current+std::clamp(wanted-current,-2,2));
        angleLastStep=time;
    }
    angleLastDraw=time;
    return angleSelectedCells;
}

inline float FollowMiddleDensity(float wanted,float time)
{
    const float elapsed=time-densityTime;
    if(densityTime<0.f || elapsed<0.f || elapsed>.75f)effectiveDensity=wanted;
    else {
        // A fast pitch input can request different tessellation even on an unchanged
        // base grid. Move at most 5% in linear density per rendered frame.
        const float step=effectiveDensity*std::min(.05f,2.f*elapsed);
        effectiveDensity+=std::clamp(wanted-effectiveDensity,-step,step);
    }
    densityTime=time;
    return effectiveDensity;
}

inline float DistantSeaBlend(const PreparedWaterDraw* draw, const Object* sea)
{
    if (!optical || !resolve || !draw || !sea || !draw->worldSea || draw->outer ||
        !g_game.debugGiantHighCameraWaterLod || g_game.scene != SceneKind::WorldMap ||
        PirateSkyRavager::Vision::WaterShader() || TownWaterOcclusion::ObservationSession()) return 0.f;
    const auto& water = draw->constants;
    const float altitude = water.cameraPositionTime.y - sea->position.y;
    if (altitude <= 36.f) return 0.f;
    const auto& look = water.waterLookWeights;
    const auto& showcase = PirateGraphics::showcase;
    if (water.waterProfileParams.x != 1.f || look.y != 1.f || look.x != 0.f || look.z != 0.f || look.w != 0.f ||
        water.horizonSunColorReady.w > 1.5f ||
        water.wakeFoamDebugParams.x > .5f || (static_cast<unsigned>(water.wakeFoamDebugParams.w) & (3u << 7)) ||
        showcase.tessellation || showcase.displacement != 1.f || !showcase.waterShading ||
        showcase.wireframe || showcase.waterWireframe || !showcase.cullBackFaces) return 0.f;
    const auto& phase=water.waveTuneTransition;
    const float progress=phase.z>0.f?(water.cameraPositionTime.w-phase.y)/phase.z:phase.x;
    if ((progress>0.f && water.waveTuneOptics.w>=.5f) ||
        (progress<1.f && water.waveTunePreviousOptics.w>=.5f)) return 0.f;

    // Vertical separation is a lower bound on the distance to every visible wave.
    // A narrow lens or a denser output can still resolve the smaller wave bands.
    const float focalPixels = .5f * SceneRenderHeight() * std::abs(XMVectorGetY(water.projection.r[1]));
    const float scale = std::clamp(focalPixels / 935.f, .75f, 4.f);
    const float distance = std::max(altitude - 12.f, 0.f) / scale;
    const float t = std::clamp((distance - 145.f) / (255.f - 145.f), 0.f, 1.f);
    if(altitude>=96.f)return t*t*(3.f-2.f*t); // existing high-camera route
    const float end=std::clamp((altitude-82.f)/13.f,0.f,1.f);
    return std::max({HorizonWaterBudget(water,altitude,scale)*(1.f-end*end*(3.f-2.f*end)),
        SteepWaterBudget(water,altitude),ConnectedAngleBudget(water,altitude,scale)});
}

inline bool DrawSurface(const PreparedWaterDraw* draw,const Object* sea,const RenderFrustum& frustum,float distantWeight=0.f)
{
    // In both sea test modes keep one geometry path across dives, camera cuts
    // and wake start/stop. Camera-dependent material detail still applies.
    if (PirateColossusTest::RuntimeEnabled()) return false;
    const auto& showcase=PirateGraphics::showcase;
    if(!draw || !sea || !resolve || !draw->worldSea || draw->outer || g_game.scene!=SceneKind::WorldMap ||
        !g_game.debugGiantHighCameraWaterLod || showcase.tessellation!=0 || showcase.displacement!=1.f ||
        !showcase.waterShading || showcase.wireframe || showcase.waterWireframe || !showcase.cullBackFaces ||
        TownWaterOcclusion::ObservationSession())return false;
    const float height=draw->constants.cameraPositionTime.y-sea->position.y;
    if((height<96.0f && distantWeight<=0.f) || !WorldSeaHorizon::Visible(*sea,frustum))return false;
    // The ordinary dispatcher retains ownership when another near-water mesh shares the pass.
    for(const auto& object:g_waterObjects)
        if(&object!=sea && !IsOuterWaterObject(object) && WorldSeaHorizon::Visible(object,frustum))return false;
    auto* context=g_renderer.context.Get();
    D3D11_VIEWPORT original{};
    UINT viewportCount=1; context->RSGetViewports(&viewportCount,&original);
    if(viewportCount!=1 || original.TopLeftX!=0 || original.TopLeftY!=0 || original.Width<1 || original.Height<1)
        return false;
    // Begin at the original material sampling density. Change the viewport gradually,
    // retaining a larger allocation while hovering between resolution bands.
    const float t=std::clamp((height-96.f)/144.f,0.f,1.f);
    const float high=std::clamp((height-240.f)/240.f,0.f,1.f);
    const float sparseRate=3.f*t*t*(3.f-2.f*t)+0.5f*high*high*(3.f-2.f*high);
    const bool vision=PirateSkyRavager::Vision::WaterShader()!=nullptr;
    const float surfaceDetail=vision?0.f:std::min(VisibleWaterDetailWeight(draw->constants),1.f-distantWeight);
    const bool middle=height<96.f;
    const float gridAngle=middle?MiddleGridAngle(draw->constants,height):1.f;
    const unsigned grid=middle?SelectMiddleGrid(gridAngle,draw->constants.cameraPositionTime.w):48;
    const bool horizonGrid=grid==128;
    float tess=1.f;
    if(middle) {
        // Fractional-odd subdivides the same regular mesh continuously as the
        // nearest visible water recedes. There is one forward draw at every weight.
        const float close=1.f-distantWeight;
        // Use the existing 48-cell base at steep incidence. Subdivide it where near
        // motion remains visible. Its geometry converges exactly to R5 at altitude 96.
        float join=std::clamp((height-82.f)/14.f,0.f,1.f);join=join*join*(3.f-2.f*join);
        const float horizonDensity=128.f*(1.f+2.f*close*close);
        const float steepDensity=48.f*(1.f+4.f*close*(1.f-join));
        // Keep effective linear density while the mesh follows the requested angle.
        const float targetDensity=gridAngle==1.f?steepDensity:horizonDensity+(steepDensity-horizonDensity)*gridAngle;
        const float density=FollowMiddleDensity(targetDensity,draw->constants.cameraPositionTime.w);
        tess=std::clamp(density/static_cast<float>(grid),1.f,12.f);
    }
    // R5 already adds fractional hull tessellation at middle altitude. Spend
    // extra radial vertices only as this existing sampling approaches factor one.
    // Reuse the pitch-grid cache; hysteresis suppresses rebuilds at bin edges.
    unsigned relief=8;
    if(middle && !horizonGrid) {
        const float target=8.f*(1.f-AngleSmooth(1.f,2.f,tess));
        const int wanted=static_cast<int>(std::lround(target));
        const int prior=static_cast<int>(angleBuiltRelief);
        relief=!angleBuiltCells ? static_cast<unsigned>(wanted) :
            std::abs(target-float(prior))<.67f ? angleBuiltRelief :
            static_cast<unsigned>(prior+std::clamp(wanted-prior,-1,1));
    }
    const bool intermediateGrid=middle && !horizonGrid;
    const bool voyageLayers=!middle && !vision && voyageOptical &&
        draw->constants.waterProfileParams.x==1.f && draw->constants.waterLookWeights.y>.99f &&
        draw->constants.horizonSunColorReady.w<=1.5f && draw->constants.wakeFoamDebugParams.x<=.5f &&
        VoyageWaterMaterial::Matches(draw->constants);
    const bool nativeDetail=middle || (surfaceDetail>.999f && !voyageLayers);
    // The original high-camera density is authoritative. At intermediate
    // altitude change only enough to resolve the nearest visible water,
    // continuously from the full native viewport to 40% of each dimension.
    const float divisor=1.f+sparseRate*(1.f-surfaceDetail);
    const UINT width=static_cast<UINT>(std::ceil(original.Width/divisor));
    const UINT heightPx=static_cast<UINT>(std::ceil(original.Height/divisor));
    viewportWidth=width; viewportHeight=heightPx;
    if(!nativeDetail && (targets.width<width || targets.height<heightPx ||
        targets.width>width*2.25f || targets.height>heightPx*2.25f)) {
        const float capacity=divisor<2.25f?1.f:divisor<3.75f?2.f:divisor<5.5f?3.f:5.f;
        EnsureTargets(static_cast<UINT>(std::ceil(original.Width/capacity)),
            static_cast<UINT>(std::ceil(original.Height/capacity)));
    }
    const float radius=std::max(kWorldSeaMeshHalfSize,g_renderer.worldSeaHorizonRequestedRadius);
    if(horizonGrid)EnsureSeaGrid<128>(radius,middleRadius,middleVertices,middleIndices,middleIndexCount,nullptr);
    else if(intermediateGrid)EnsureSeaGrid<0>(radius,angleBuiltRadius,angleVertices,angleIndices,angleIndexCount,nullptr,grid,relief);
    else EnsureSeaGrid<48>(radius,meshRadius,vertices,indices,indexCount,std::addressof(transformed));
    const CloudBrushGpu::Binding brush;
    ID3D11PixelShader* originalPs=vision?PirateSkyRavager::Vision::WaterShader():g_renderer.waterPs.Get();
    ID3D11PixelShader* materialPs=vision?originalPs:optical.Get();
    if (voyageLayers || (!vision && !nativeDetail && distantWeight>0.f && VoyageWaterMaterial::Matches(draw->constants))) {
        if (voyageOptimizedOptical && CanUseNaturalOptics(draw->constants))
            materialPs=voyageOptimizedOptical.Get();
        else if (voyageOptical) materialPs=voyageOptical.Get();
    }
    context->IASetInputLayout(g_renderer.inputLayout.Get());
    context->RSSetState(g_renderer.rasterState.Get());
    context->OMSetDepthStencilState(g_renderer.depthState.Get(),0);
    context->OMSetBlendState(nullptr,nullptr,0xffffffffu);
    auto* waterBuffer=g_renderer.waterConstants.Get();
    context->VSSetConstantBuffers(0,1,&waterBuffer);
    context->PSSetConstantBuffers(0,1,&waterBuffer);
    auto* curve=WorldCurvature::buffer.Get();
    context->VSSetConstantBuffers(8,1,&curve);
    context->HSSetConstantBuffers(8,1,&curve);
    context->DSSetConstantBuffers(8,1,&curve);
    context->PSSetConstantBuffers(8,1,&curve);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_3_CONTROL_POINT_PATCHLIST);
    const UINT stride=sizeof(Vertex),offset=0;
    auto* vertexBuffer=horizonGrid?middleVertices.Get():intermediateGrid?angleVertices.Get():vertices.Get();
    context->IASetVertexBuffers(0,1,&vertexBuffer,&stride,&offset);
    context->IASetIndexBuffer(horizonGrid?middleIndices.Get():intermediateGrid?angleIndices.Get():indices.Get(),DXGI_FORMAT_R32_UINT,0);
    context->HSSetShader(PirateGraphicsDX11::fixedHull.Get(),nullptr,0);
    context->DSSetShader(g_renderer.waterDs.Get(),nullptr,0);
    context->GSSetShader(nullptr,nullptr,0);
    context->VSSetShader(g_renderer.waterTessVs.Get(),nullptr,0);
    context->HSSetConstantBuffers(0,1,&waterBuffer);
    context->DSSetConstantBuffers(0,1,&waterBuffer);
    ID3D11ShaderResourceView* wake[9]{
        ShipWakeRender::resources.nearMap.srv[0].Get(), nullptr, nullptr, nullptr,
        ShipWakeRender::resources.farMap.srv[0].Get(), nullptr, nullptr, nullptr,
        ShipWakeRender::resources.pageSrv.Get()};
    context->DSSetShaderResources(5,9,wake);
    auto* swimmer=ShipWakeRender::resources.swimmerMap.srv[0].Get();
    context->DSSetShaderResources(19,1,&swimmer);
    auto* sampler=g_renderer.linearSampler.Get();
    context->DSSetSamplers(0,1,&sampler);
    ComPtr<ID3D11Buffer> previousHullSettings;
    context->HSGetConstantBuffers(12,1,previousHullSettings.GetAddressOf());
    if(middle) {
        const ResolveSettings levels{{tess,1.f,0.f,0.f},{},{}};
        context->UpdateSubresource(sampling.Get(),0,nullptr,&levels,0,0);
        context->HSSetConstantBuffers(12,1,sampling.GetAddressOf());
    } else context->HSSetConstantBuffers(12,1,displacement.GetAddressOf());
    // At exactly one, the domain locations are the three indexed vertices.
    // The full-displacement VS calls the same BuildWaterVertex(local) there.
    // DrawWaterObjects has already bound VS wake maps at t5/t9/t13/t19 and s0;
    // this pass bound the common b0 and world-curvature b8 above.
    const bool indexed=tess==1.f && PirateGraphicsDX11::waterNoTessVs && (nativeDetail || indexedCapture);
    ComPtr<ID3D11Buffer> previousVertexSettings;
    if(indexed) {
        context->VSGetConstantBuffers(12,1,previousVertexSettings.GetAddressOf());
        context->VSSetConstantBuffers(12,1,displacement.GetAddressOf());
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context->HSSetShader(nullptr,nullptr,0);
        context->DSSetShader(nullptr,nullptr,0);
        context->VSSetShader(PirateGraphicsDX11::waterNoTessVs.Get(),nullptr,0);
    }
    if(nativeDetail) {
        // The original PS sees its native pixel neighbors, unchanged projection
        // and the real opaque-depth copy. The ordinary DSV decides occlusion.
        context->UpdateSubresource(waterBuffer,0,nullptr,&draw->constants,0,0);
        // A different tessellation grid still uses the native pixel shader.
        // Keep its separate solar lobe when the index buffer changes. It
        // shares the opaque depth test and any previously drawn far water.
        const bool carrySun=!vision && g_game.scene==SceneKind::WorldMap &&
            CloudVolume::bankComposite && CloudMaterial::TowerCumulus() &&
            (CloudVolume::seaFluxLive || CloudVolume::BeginSeaFlux());
        ID3D11RenderTargetView* nativeSea[]={g_renderer.lowResRtv.Get(),
            carrySun?CloudVolume::seaFlux.rtv.Get():nullptr};
        context->OMSetRenderTargets(carrySun?2u:1u,nativeSea,g_renderer.depthView.Get());
        if(carrySun) CloudVolume::seaFluxLive=true;
        context->PSSetShader(ObliqueWaterMaterial(*draw,VoyageWaterMaterial::Select(draw->constants)),nullptr,0);
        context->DrawIndexed(horizonGrid?middleIndexCount:intermediateGrid?angleIndexCount:indexCount,0,0);
        if(indexed) {
            context->VSSetConstantBuffers(12,1,previousVertexSettings.GetAddressOf());
            context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_3_CONTROL_POINT_PATCHLIST);
            context->HSSetShader(PirateGraphicsDX11::fixedHull.Get(),nullptr,0);
            context->DSSetShader(g_renderer.waterDs.Get(),nullptr,0);
            context->VSSetShader(g_renderer.waterTessVs.Get(),nullptr,0);
        }
        context->HSSetConstantBuffers(12,1,previousHullSettings.GetAddressOf());
        return true;
    }
    const float clear[4]{};
    context->ClearRenderTargetView(targets.material.rtv.Get(),clear);
    // RT2 carries the environment only when the glow path is inactive.
    const bool splitOptics=!vision && materialPs && (materialPs==voyageOptical.Get() ||
        materialPs==voyageOptimizedOptical.Get());
    const bool projectBeam=splitOptics && g_game.scene==SceneKind::WorldMap &&
        CloudVolume::bankComposite && CloudMaterial::TowerCumulus() && (CloudVolume::seaFluxLive || CloudVolume::BeginSeaFlux());
    if(projectBeam) CloudVolume::seaFluxLive=true;
    static bool splitLogged=false;
    if(splitOptics && !splitLogged) {
        WriteRuntimeDiagnostic("aerial_optics",projectBeam?"body environment beam projected":"body environment beam local");
        splitLogged=true;
    }
    if(vision || splitOptics)context->ClearRenderTargetView(targets.glow.rtv.Get(),clear);
    if(splitOptics)context->ClearRenderTargetView(targets.beam.rtv.Get(),clear);
    context->ClearDepthStencilView(targets.depth.Get(),D3D11_CLEAR_DEPTH,1,0);
    ID3D11RenderTargetView* low[]={targets.material.rtv.Get(),splitOptics?targets.beam.rtv.Get():nullptr,
        (vision||splitOptics)?targets.glow.rtv.Get():nullptr};
    context->OMSetRenderTargets((vision||splitOptics)?3:1,low,targets.depth.Get());
    auto downsample=original;
    downsample.Width=static_cast<float>(width); downsample.Height=static_cast<float>(heightPx);
    context->RSSetViewports(1,&downsample);
    ComPtr<ID3D11Buffer> previousPixelSettings;
    context->PSGetConstantBuffers(12,1,previousPixelSettings.GetAddressOf());
    ID3D11PixelShader* filter=nullptr;
    if (OceanInteractionV2Controls::distantSampling && !vision && g_game.flow==GameFlow::Playing && width<original.Width)
        filter=FilteredResolve();
    const float rate=float(width)/original.Width;
    ResolveSettings settings{};
    settings.rate={filter ? -(1.f-rate) : vision?1.f:0.f,rate,float(width)/targets.width,float(heightPx)/targets.height};
    const bool storeFoam=splitOptics && !middle && g_game.flow==GameFlow::Playing &&
        PrepareFoam(original,draw->constants,settings);
    if(!storeFoam) foam.valid=false;
    context->UpdateSubresource(sampling.Get(),0,nullptr,&settings,0,0);
    context->PSSetConstantBuffers(12,1,sampling.GetAddressOf());
    auto constants=draw->constants;
    // Its integer scene-depth load addresses full-size pixels. The resolve performs
    // the authoritative depth test at full resolution against the original scene DSV.
    constants.waterObjectParams.z=0;
    context->UpdateSubresource(waterBuffer,0,nullptr,&constants,0,0);
    context->PSSetShader(materialPs,nullptr,0);
    context->GSSetShader(indexed?indexedCapture.Get():capture.Get(),nullptr,0);
    const UINT streamOffset=0;
    context->SOSetTargets(1,transformed.GetAddressOf(),&streamOffset);
    context->DrawIndexed(indexCount,0,0);

    context->SOSetTargets(0,nullptr,nullptr);
    if(indexed)context->VSSetConstantBuffers(12,1,previousVertexSettings.GetAddressOf());
    context->GSSetShader(nullptr,nullptr,0);
    context->HSSetShader(nullptr,nullptr,0);
    context->DSSetShader(nullptr,nullptr,0);
    const UINT streamStride=7*sizeof(float);
    context->IASetVertexBuffers(0,1,transformed.GetAddressOf(),&streamStride,&streamOffset);
    context->IASetInputLayout(replayLayout.Get());
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(replayVs.Get(),nullptr,0);
    ID3D11RenderTargetView* full[]={g_renderer.lowResRtv.Get(),projectBeam?CloudVolume::seaFlux.rtv.Get():nullptr,PirateSkyRavager::Vision::WaterGlowTarget()};
    ComPtr<ID3D11ShaderResourceView> previousFoamSlot;
    if(storeFoam) {
        full[2]=foam.page[1u-foam.read].rtv.Get();
        context->ClearRenderTargetView(full[2],clear);
        context->PSGetShaderResources(27,1,previousFoamSlot.GetAddressOf());
    }
    context->OMSetRenderTargets((vision||storeFoam)?3:(projectBeam?2:1),full,g_renderer.depthView.Get());
    if(storeFoam) {
        ID3D11ShaderResourceView* source=settings.age.w>1.5f?foam.page[foam.read].srv.Get():nullptr;
        context->PSSetShaderResources(27,1,&source);
    }
    context->RSSetViewports(1,&original);
    ID3D11ShaderResourceView* material[]={targets.material.srv.Get(),(vision||splitOptics)?targets.glow.srv.Get():nullptr,
        splitOptics?targets.beam.srv.Get():nullptr};
    context->PSSetShaderResources(24,3,material);
    context->PSSetShader(filter ? filter : resolve.Get(),nullptr,0);
    context->DrawAuto();
    if(storeFoam) {
        context->PSSetShaderResources(27,1,previousFoamSlot.GetAddressOf());
        context->OMSetRenderTargets(projectBeam?2:1,full,g_renderer.depthView.Get());
        foam.read=1u-foam.read;
        foam.valid=true;
    }
    context->IASetInputLayout(g_renderer.inputLayout.Get());
    ID3D11ShaderResourceView* empty[3]{};
    context->PSSetShaderResources(24,3,empty);
    context->PSSetShader(originalPs,nullptr,0);
    context->PSSetConstantBuffers(12,1,previousPixelSettings.GetAddressOf());
    context->HSSetConstantBuffers(12,1,previousHullSettings.GetAddressOf());
    return true;
}

inline bool Draw(const PreparedWaterDraw* draw,const Object* sea,const RenderFrustum& frustum,float distantWeight=0.f)
{
    const bool selected=DrawSurface(draw,sea,frustum,distantWeight);
    if(!selected || draw->constants.cameraPositionTime.y-sea->position.y<96.f)foam.valid=false;
    if(selected!=active) {
        active=selected;
        std::ostringstream line;
        const bool middle=draw&&sea&&draw->constants.cameraPositionTime.y-sea->position.y<96.f;
        const bool horizonGrid=middle && angleSelectedCells==128;
        const bool steep=middle && angleSelectedCells==48;
        const bool angleMesh=middle && !horizonGrid;
        line<<"active="<<active<<" height="<<(draw&&sea ? draw->constants.cameraPositionTime.y-sea->position.y : 0.f)
            <<" scene="<<SceneRenderWidth()<<"x"<<SceneRenderHeight()<<" material="<<viewportWidth<<"x"<<viewportHeight
            <<" allocation="<<targets.width<<"x"<<targets.height<<" radius="<<(horizonGrid?middleRadius:angleMesh?angleBuiltRadius:meshRadius)
            <<" indices="<<(horizonGrid?middleIndexCount:angleMesh?angleIndexCount:indexCount)<<" reliefTier="<<(angleMesh?angleBuiltRelief:8)<<" nativePixelGrid="<<(middle&&selected)<<" steepGrid="<<(steep&&selected)<<" cells="<<(middle?angleSelectedCells:48);
        WriteRuntimeDiagnostic("aerial_water_lod",line.str());
    }
    return selected;
}
}
