#pragma once
// Extend only the regular mesh pixel shader. Town, ship, shadow and particle
// programs share the original source and must retain their own cache keys.
namespace PirateGullhook {
inline std::string SurfaceShader(std::string source) {
    const auto before=[&](const char* anchor,const char* block) {
        const auto i=source.find(anchor);
        if(i==std::string::npos || source.find(anchor,i+1)!=std::string::npos)
            throw std::runtime_error("Gullhook mesh shader anchor changed");
        source.insert(i,block);
    };
    before(R"COAST(#ifndef TOWN_OPAQUE_MAIN
    if (weatherResolveParams.z < -0.5f))COAST",R"COAST(#if !defined(AUTHORED_MESH) && !defined(TOWN_OPAQUE_MAIN)
    // At a grazing angle the far side of the deep skirt used to cover
    // hundreds of pixels of the pre-water scene and its depth buffer.
    // Keep refractable shallows close up and retain the full dive geometry.
    [branch] if (abs(input.flags.x+75.f)<.125 && cameraPositionTime.y>.05) {
        float path = smoothstep(16.,150.,input.viewDepth);
        float visibleBed=lerp(5.5,.32,path);
        clip(input.worldPosition.y+visibleBed);
    }
#endif
)COAST");
    before(R"COAST(    float visibility = SampleSceneShadowWithReceiver(input.worldPosition, normal, lightDir, receiver);)COAST",R"COAST(#ifndef AUTHORED_MESH
    const bool coveGround=abs(input.flags.x+75.)<.125;
    const bool coveScenery=abs(input.flags.x+74.)<.125;
    const bool coveCliff=abs(input.flags.x+76.)<.125;
    if(coveCliff) {
        float2 u=input.uv;
        float3 soft=normalize(float3(u.x,sqrt(saturate(1.-dot(u,u)))+.04,u.y));
        normal=normalize(lerp(soft,normal*sign(dot(normal,soft)),.40));
    }
    if(coveGround) normal=normalize(float3(input.uv.x,1,input.uv.y));
#endif
)COAST");
    before(R"COAST(    if (useFlatLighting > 0.5f))COAST",R"COAST(#ifndef AUTHORED_MESH
    [branch] if(coveGround || coveScenery || coveCliff) {
        // Horizon-facing fill on the shaded slopes. Preserve directional
        // visibility and the actual cloud field, including passing showers.
        float3 p=input.worldPosition;
        float3 n=normal;
        float shore=coveGround?1.-smoothstep(5.,14.,input.flags.y):0.;
        float sand=shore*smoothstep(.53,.82,-input.localPosition.z/max(length(input.localPosition.xz),1.));
        float up=saturate(.5+.5*n.y);
        float strata=Noise2D(float2(.24*(p.x+p.z*.65),p.y*1.52+p.x*.068));
        float fleck=Noise2D(p.xz*1.91+p.y*.53);
        float detail=1.-smoothstep(.08,.44,filmFootprint);
        float2 bankUV=p.xz-float2(0.,365.);
        float2 strand=float2(.862*bankUV.x+.507*bankUV.y,.862*bankUV.y-.507*bankUV.x);
        float grain=Noise2D((coveGround?strand:p.xz)*14.1+fleck*1.4);
        float close=1.-smoothstep(.013,.09,filmFootprint);
        float3 pigment=lerp(albedo,sqrt(saturate(albedo))*float3(.97,.92,.87),.35);
        pigment*=1.+(strata-.5)*.28*(1.-sand)+(fleck-.5)*.36*detail+(grain-.5)*.22*close;
        float wet=shore*(1.-smoothstep(1.3,4.6,input.flags.y+.56*(fleck-.5)));
        pigment=lerp(pigment,pigment*float3(.68,.73,.79),wet);
        // Project sediment bands in world space so they cross triangle seams.
        float2 bedUV=float2(dot(p.xz,float2(.63,.79)),p.y+.19*p.x-.081*p.z);
        float rockMask=coveCliff?1.:(coveGround?(1.-shore)*(1.-smoothstep(.48,.88,n.y)):0.);
        float beds=Noise2D(bedUV*float2(.38,2.4)+.47*strata);
        float edge=abs(beds-.46);
        float fissure=(1.-smoothstep(.012,.066,edge))*detail;
        float moss=smoothstep(.42,.78,.59*fleck+.41*strata)*smoothstep(.26,.94,n.y);
        float3 stone=lerp(float3(.19,.158,.122),float3(.61,.50,.344),saturate(.53*strata+.47*beds));
        stone=lerp(stone,float3(.119,.204,.051),moss*.81);
        pigment=lerp(pigment,stone,.71*rockMask);
        pigment*=1.-rockMask*(.28*fissure+(coveCliff?.17*input.flags.y:0.));
        // Keep sand warm under the cool overcast. Wind combs exposed sand
        // into shallow ridges and the last wash smooths them down again.
        float ripple=sin(dot(p.xz,float2(3.7,20.3))+strata*4.1+fleck*2.2);
        pigment*=lerp(float3(1,1,1),float3(1.15,1.015,.77)*(1.+.065*ripple*detail*(1.-wet)),sand);
        // Retain local soil colour in the storm. Use the same west-trail
        // centreline as the heightfield and walking route, in island space.
        [branch] if (coveGround && p.y>-.12) {
            float2 q=input.localPosition.xz;
            float routeX=-16.*saturate(min((q.y+59.)/29.,(43.-q.y)/22.));
            float apron=smoothstep(-.10,.32,p.y);
            float coastSand=smoothstep(.53,.82,-q.y/max(1.,length(q)));
            float dune=coastSand*(1.-smoothstep(7.,21.,input.flags.y+2.*(strata-.5)));
            float dirt=Noise2D(q*.73+float2(.4,-.25)*strata);
            float meadow=Noise2D(q*.225+float2(dirt,grain*.21));
            float pathWidth=min(abs(q.x-routeX),abs(q.x-1.3*sin(.14*q.y)));
            float clearing=min(length(q)*.35,length(q-float2(0,43))*.42);
            float wear=1.-smoothstep(.86,3.4,min(pathWidth,clearing)+1.15*(meadow-.5)+.61*(dirt-.5));
            float3 scrub=lerp(float3(.060,.121,.039),float3(.287,.341,.099),meadow);
            float3 earth=lerp(float3(.192,.099,.042),float3(.57,.318,.126),saturate(.61*dirt+.39*meadow));
            float3 quartz=lerp(float3(.43,.247,.106),float3(.97,.734,.396),saturate(.48*meadow+.38*dirt+.14*fleck));
            float3 floorTint=lerp(scrub,earth,wear);
            floorTint=lerp(floorTint,quartz*(1.-.45*wet),dune);
            float cover=apron*(1.-rockMask)*(1.-smoothstep(9.,21.,p.y)*smoothstep(15.,31.,abs(q.x)));
            float gravel=1.-smoothstep(.0,.057,abs(fleck-.61));
            floorTint*=1.+.33*(fleck-.5)*detail+.3*(grain-.5)*close-.12*gravel*detail;
            pigment=lerp(pigment,floorTint,cover*.92);
        }
        float strength=saturate(sceneLightColorIntensity.a);
        float3 skyFill=lerp(float3(.40,.48,.56),saturate(fogAmbientColor.rgb),.46);
        float daylight=1.-nightAmount;
        float3 fill=skyFill*(.44+.56*up)*(.085+.91*daylight);
        float lambert=saturate(dot(n,lightDir)*.86+.14);
        float3 direct=sceneLightColorIntensity.rgb*strength*visibility*lambert;
        float3 bounce=float3(.139,.089,.037)*daylight*(.72+.28*up);
        float3 lit=pigment*(fill+direct*.82+bounce);
        if(coveGround) {
            // Diffuse ground bounce survives the blue-grey skylight in rain.
            float localBounce=daylight*smoothstep(-.3,.25,p.y)*smoothstep(.35,.84,n.y);
            lit+=localBounce*pigment*float3(.27,.139,.042);
        }
        float glancing=pow(1.-saturate(dot(n,viewDir)),4.);
        lit+=skyFill*(.018+.082*glancing)*wet*daylight;
        // The same sixteen alternating treads as the investigation route,
        // evaluated on the surface itself. A raised decal floated in front
        // of the fingertip on a low angle and also covered contact shadows.
        [branch] if(coveGround && abs(p.x-1.9)<.87 && abs(p.z-366.12)<4.27) {
            float2 q=p.xz-float2(2.28,362.15);
            float i=clamp(floor(q.y/.53+.5),0.,15.);
            float side=frac(i*.5)*4.-1.;
            float a=-.098+side*.104+.053*sin(2.4*i);
            q-=float2(-.049*i+side*(.074+.021*cos(i*1.53)),.53*i+.029*sin(1.97*i));
            // The third, slightly short step is the one Bell traces.
            q+=abs(i-2.)<.1?float2(.035,-.002):float2(0.,0.);
            float2 sole=float2(q.x*cos(a)-q.y*sin(a),q.x*sin(a)+q.y*cos(a));
            float aa=clamp(filmFootprint*.72,.00065,.038);
            [branch] if(abs(sole.x)<.115 && abs(sole.y)<.172) {
                float2 uv=float2(sole.x*side,sole.y);
                float pores=Noise2D(172.*strand+1.75*i);
                float crust=Noise2D(58.*bankUV+.77*grain);
                float grit=(pores-.5)*.0036+(crust-.5)*.008;
                float arch=(1.-smoothstep(.0,.067,abs(uv.y+.018)));
                float toe=length(float2((uv.x-.011*arch)*(1.+.24*arch),.638*(uv.y-.035)))-.044;
                float heel=length(float2(uv.x+.002,1.024*(uv.y+.068)))-.035;
                float channel=max(abs(uv.x-.009)-.022,abs(uv.y+.026)-.031);
                float edge=min(min(toe,heel),channel)+grit;
                float core=1.-smoothstep(-aa,aa,edge);
                float border=(1.-smoothstep(.003,.014+aa,abs(edge-.003)));
                float ridges=uv.y+.27*abs(uv.x)+grit*.61;
                float groove=(1.-smoothstep(.082,.226,abs(frac(ridges*63.+.04)-.5)))*
                           (1.-smoothstep(.001,.004,filmFootprint))*smoothstep(.002,.013,-edge);
                float bank=saturate(.47+9.*sole.x-4.*uv.y);
                float pin=length(float2(abs(uv.x)-.017,(abs(uv.y+.068)-.013)));
                float nails=(1.-smoothstep(.0019,.003+aa,pin))*(1.-smoothstep(.0009,.0035,filmFootprint));
                float3 damp=lit*float3(.48,.46,.418)*(.79+.42*pores+.28*crust+(.12+.29*crust)*groove-.43*nails);
                float3 printColor=lerp(lit,damp,core);
                float3 lip=lerp(float3(.14,.126,.104),float3(1.98,1.85,1.59),bank)*lit;
                printColor=lerp(printColor,lip,border*(.56+.421*crust));
                if(abs(i-2.)<.1 && coveActive.x==1257. && coveActive.w>1.505){
                    float2 scuff=p.xz-float2(2.053,363.198);
                    float2 axis=float2(-.026,.041);
                    float span=smoothstep(1.505,1.873,coveActive.w);
                    float2 d=scuff-axis*clamp(dot(scuff,axis)/dot(axis,axis),0.,span);
                    float cut=length(d)+grit*.165;
                    float swipe=1.-smoothstep(.0025,.0053+aa,cut);
                    float rim=1.-smoothstep(.0001,.0028+aa,abs(cut-.0065));
                    printColor*=1.+(.39*rim*(d.x>0.?1.:-.18)-.49*swipe)*saturate(12.*span);
                }
                lit=lerp(lit,printColor,1.-smoothstep(.018,.094,filmFootprint));
            }
        }
        [branch] if(coveGround && coveActive.x==1257. && n.y>.34) {
            float shade=1.;
            [branch] if(coveActive.y>.5)shade*=1.-CovePenumbra(p,coveActors[0]);
            [branch] if(coveActive.z>.5)shade*=1.-CovePenumbra(p,coveActors[1]);
            lit*=lerp(float3(.034,.074,.112),float3(1.,1.,1.),shade);
            // Granularity just around a live character. Fade by projected
            // footprint, ahead of the Nyquist limit, including at grazing angles.
            float scale=1.-smoothstep(.002,.012,filmFootprint);
            [branch] if(scale>0. && shore>.12) {
                // Recenter existing value noise so the float hash retains
                // its fractional bits. Fine wet grains catch the sky on one side.
                float quartz=Noise2D(strand*77.+1.39*grain);
                float broken=Noise2D(bankUV*173.+1.22*fleck);
                float grit=.33*(quartz-.5)+.42*(broken-.5)*(1.-smoothstep(.001,.004,filmFootprint));
                float mica=Noise2D(strand*503.+.84*quartz);
                float small=1.-smoothstep(.00045,.00189,filmFootprint);
                float gravel=smoothstep(.74,.97,broken)*(1.-smoothstep(.002,.004,filmFootprint));
                float scintilla=small*max(0.,mica-.69);
                float micro=grit+.71*(mica-.5)*small-.24*gravel+2.2*scintilla;
                lit*=1.+micro*sand*scale;
                lit+=float3(.040,.024,.012)*saturate(micro+.25)*scale*sand*daylight;
            }
        }
        return saturate(lit);
    }
#endif
)COAST");
    // On the terrain stream flags.y is signed distance to the waterline,
    // not a reflectance selector. Exclude only Gullhook ground.
    before(R"COAST(    color = ApplyBladeEnvironmentReflection(color, input);)COAST",R"COAST(    if (abs(input.flags.x+75.f)>.125f)
    )COAST");
    return std::string(R"COAST(
// Contact from the final skinned stance. Dimensions here are in
// anatomical metres, independent of the character's gameplay scale.
struct CoveActorLight {
    float4 pelvis;
    float4 heel[2];
    float4 toe[2];
    float4 knee[2];
    float4 hand[2];
    float4 digit[2];
};
cbuffer CoveContact : register(b1) {
    float4 coveActive;
    CoveActorLight coveActors[2];
};
float CoveOccluder(float3 v,float radius,float reach,float lift) {
    float y=max(0.,v.y-lift);
    float width=radius+.47*y;
    return exp2(-dot(v.xz,v.xz)/(width*width)-y*y/(reach*reach));
}
float CovePenumbra(float3 p,CoveActorLight a) {
    float units=rcp(max(.2,a.pelvis.w));
    float3 root=(a.pelvis.xyz-p)*units;
    float result=0.;
    [branch] if(dot(root,root)<5.) {
    float soft=.27*CoveOccluder(root,.315,1.11,.14);
    float touch=0.;
    [unroll] for(int s=0;s<2;++s){
        float3 heel=(a.heel[s].xyz-p)*units;
        float3 axis=(a.toe[s].xyz-a.heel[s].xyz)*units;
        float u=saturate(-dot(heel,axis)/max(1.e-4,dot(axis,axis)));
        float3 boot=heel+u*axis;
        float3 knee=(a.knee[s].xyz-p)*units;
        float3 hand=(a.hand[s].xyz-p)*units;
        float3 tip=(a.digit[s].xyz-p)*units;
        soft+=.22*CoveOccluder(boot,.137,.25,0.);
        soft+=.115*CoveOccluder(knee,.161,.5,.04);
        touch=max(touch,.58*CoveOccluder(boot,.065,.086,.006));
        touch=max(touch,.53*CoveOccluder(knee,.095,.114,.042));
        touch=max(touch,.37*CoveOccluder(hand,.078,.141,.027));
        float3 finger=tip-hand;
        float m=saturate(-dot(hand,finger)/max(1.e-5,dot(finger,finger)));
        touch=max(touch,.58*CoveOccluder(hand+m*finger,lerp(.046,.015,m),.057,.009));
    }
    result=saturate((1.-(1.-touch)*(1.-min(.52,soft)))*(1.-smoothstep(3.,5.,dot(root,root))));
    }
    return result;
}
)COAST")+source;
}
}
