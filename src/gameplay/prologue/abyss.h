#pragma once

// Included once after the DX11 presentation pipeline. The sinking interlude
// uses the original opaque depth and HDR target, with the same full-screen
// triangle pair and HUD. No history allocation or extra scene copy.
namespace PiratePrologue {
namespace DeepWater {
inline constexpr char RecoverLight[]=R"ABYSS(
Texture2D<float4> radiance : register(t0);
Texture2D<float> sceneZ : register(t1);
Texture2D<float4> subject : register(t2);
SamplerState linearSampler : register(s0);
SamplerState nearestSampler : register(s1);
cbuffer DepthLight : register(b0) {
    row_major float4x4 inverseVP;
    float4 eyeClock;
    float4 diverFlash;
    float4 jewel;
    float4 ignition;
    row_major float4x4 holdInverse[4];
};
float hashCell(float2 p) {
    float3 v=frac(p.xyx*float3(.1031,.1030,.0973));
    v+=dot(v,v.yzx+33.33);
    return frac((v.x+v.y)*v.z);
}
float noise2(float2 p) {
    float2 q=floor(p),u=frac(p);
    u=u*u*(3.-2.*u);
    return lerp(lerp(hashCell(q),hashCell(q+float2(1,0)),u.x),
                lerp(hashCell(q+float2(0,1)),hashCell(q+1.),u.x),u.y);
}

Texture3D<float> seaSalt : register(t4);
SamplerState swirlSampler : register(s2);
float foamGrain(float3 p){
    return seaSalt.SampleLevel(swirlSampler,p/64.,0);
}
float4 PSAbyss(float4 sv : SV_POSITION,float2 uv : TEXCOORD0) : SV_TARGET {
    float hw=sceneZ.SampleLevel(nearestSampler,uv,0).r;
    float4 wp=mul(float4(uv.x*2.-1.,1.-uv.y*2.,min(hw,.99999),1.),inverseVP);
    float3 segment=wp.xyz/max(wp.w,.000001)-eyeClock.xyz;
    float d=max(.001,length(segment));
    float3 dir=segment/d;
    float t=eyeClock.w, depthBelow=max(.006,-eyeClock.y);
    // Follow the waterline at entry. When the turbulent surface crosses the
    // lens the cast keeps the exact opaque colour paired with sceneZ.
    // The colour boundary and the refraction use the same world-space
    // height, ripples and direction. Only the wet side sees through
    // the upper ocean. Preserve pre-surface radiance for the cast.
    float wetLine=1.;
    [branch] if(eyeClock.y>-1.18){
        float2 at=(uv-.5)*float2(1.778,1.);
        float3 g=float3(at*float2(5.4,3.73)-float2(.154,6.2)*ignition.z,1.1*ignition.z);
        float fold=foamGrain(g+2.136);
        float flick=foamGrain(g*2.77+fold*1.47+30.14);
        float noise=foamGrain(g*8.51+flick);
        float edge=.28*(fold-.5)+.147*(flick-.5)+.038*(noise-.5);
        float distance=at.y-.585*eyeClock.y+edge;
        wetLine=smoothstep(-.135,.127,distance);
        wetLine*=1.-smoothstep(1.039,1.18,eyeClock.y);
    }
    float clear=wetLine*ignition.y;
    float3 stock=max(0.,radiance.SampleLevel(linearSampler,uv,0).rgb);
    float3 clean=max(0.,subject.SampleLevel(linearSampler,uv,0).rgb);
    float3 shade=lerp(stock,clean,clear);
    float3 hero=diverFlash.xyz-eyeClock.xyz;
    float layer=length(hero);
    float3 rim=eyeClock.xyz+segment;
    float solid=(1.-smoothstep(max(layer+2.7,6.),max(layer+7.,11.),d))*
        (1.-smoothstep(-.30,.26,rim.y))*(1.-step(.999999,hw));
    float upward=saturate(dir.y);
    float2 sheet=eyeClock.xz+dir.xz*clamp(depthBelow/max(.14,upward),.13,38.);
    float2 flow=float2(.53,-.26)*t;
    float waves=noise2(sheet*.43+flow*.52);
    float ripples=noise2(sheet*float2(1.25,2.75)+.75*waves-flow);
    float folds=noise2(sheet*float2(2.85,7.82)+.93*ripples+flow*1.71);
    float corrugation=waves*.48+ripples*.37+folds*.15;
    float hole=smoothstep(.39,.83,upward+(corrugation-.5)*.59);
    float pulseLight=smoothstep(.08,.83,dir.y+.13*waves);
    float mist=smoothstep(-.34,.77,dir.y+.09*waves);
    float3 murk=lerp(float3(.002,.016,.042),float3(.034,.39,.54),mist*mist);
    float3 light=float3(.42,.83,.85)*hole*(.32+1.38*corrugation);
    light+=float3(.051,.275,.316)*pulseLight*(.28+waves*.56);
    float3 sun=normalize(float3(-.33,.80,-.48));
    float needle=pow(saturate(dot(dir,sun)),9.);
    light+=float3(.69,1.,.94)*needle*(.195+hole)*(.36+.74*corrugation);
    float range=lerp(18.,min(18.,d),solid);
    range=min(range,depthBelow/max(.04,dir.y));
    float scatter=0.;
    [unroll] for(int i=0;i<6;++i){
        float travel=(.071+.166*i)*range;
        float3 path=eyeClock.xyz+dir*travel;
        float2 a=path.xz+path.y*float2(-.255,.123);
        float phase=noise2(a*.37-flow*.23);
        float band=noise2(a*float2(1.56,.31)+.58*phase+flow*.37);
        scatter+=smoothstep(.44,.95,band)*(.23+.77*phase)*exp2(-travel*.122+min(0.,path.y)*.096);
    }
    float flash=diverFlash.w;
    float3 sea=(murk+light*exp2(-depthBelow*.072))*(1.+flash*.43);
    float3 rays=float3(.094,.305,.36)*scatter*min(1.,range*.135)*(.53+.47*mist)*(1.+flash);
    float3 extinction=exp2(-float3(.19,.107,.083)*d);
    // The swimming caustic uses the surface hit in world space. Projection
    // makes the same ripple fall over the hair, cotton and brocade.
    float2 tap=rim.xz+rim.y*float2(-.255,.123);
    float field=noise2(tap*2.1+flow*.6);
    float weave=abs(noise2(tap*float2(4.,2.)+.45*field-.73*flow)-.47);
    float pulseShade=1.-smoothstep(.01,.09,weave);
    float shaft=.21+.73*smoothstep(.35,.76,field);
    float3 soaked=shade*lerp(float3(.84,.94,1.03),float3(1.37,1.32,1.14),shaft);
    soaked+=pulseShade*(.15+.26*shaft)*shade*float3(.4,1.17,1.43);
    // Reflected skylight on the soaked planks. Evaluate in each sinking
    // object's local frame so grain and strapping move with the actual
    // boxes and kegs, including when tumbling past a shaft of sunlight.
    [branch] if(solid>.01){
        [unroll] for(int part=0;part<4;++part){
            float4 w=mul(float4(rim,1.),holdInverse[part]);
            float3 p=w.xyz;
            float3 b=abs(p);
            bool barrel=(part&1)!=0;
            float roll=length(p.xz);
            float r=.292-.392*p.y*p.y;
            bool barrelHull=b.y<=.373 && roll<=r+.021 && (roll>r-.037 || b.y>.36);
            bool caseHull=all(b<float3(.386,.261,.321)) && any(b>float3(.322,.229,.236));
            [branch] if(w.w>.5 && (barrel?barrelHull:caseHull)){
                // Narrow metal rims catch much more light than wet oak.
                float hoop=min(abs(b.y-.145),abs(b.y-.316));
                float pin=min(abs(b.x-.234),abs(b.x-.233));
                float band=barrel?(1.-smoothstep(.021,.027,hoop))*step(r+.001,roll):
                    (1.-smoothstep(.011,.018,pin))*step(.193,b.y+.26*b.z);
                float bevel=barrel?step(.361,b.y)+1.-smoothstep(.002,.008,abs(hoop-.023)):
                    max(step(.266,b.z),max(step(.365,b.x),step(.251,b.y)));
                float2 wood=barrel?float2(p.x-.71*p.z,p.y):float2(p.x+.233*p.y,p.z+.74*p.y);
                float grain=noise2(wood*float2(62.,8.)+.073*noise2(wood*16.));
                float m=lerp(.57,1.21,grain);
                float glint=saturate(.43+.83*shaft+.769*p.y);
                float3 plank=float3(.125,.084,.044)*m;
                float3 metal=float3(.067,.127,.145);
                float3 bounced=lerp(plank,metal,band);
                bounced+=saturate(bevel)*lerp(float3(.104,.091,.052),float3(.233,.34,.357),band);
                float lightSpot=pulseShade*(.125+.53*shaft)*(.38+.81*band+.4*bevel);
                soaked=soaked*1.83+(bounced*glint+lightSpot*float3(.28,.78,.96))*.817;
            }
        }
    }
    float3 transmittance=lerp(extinction,float3(.88,.949,.994),.37);
    float3 medium=0.;
    // A cool line on the sky side of a silhouette. Gradients follow
    // hardware depth so that they move with each individual hair strand.
    float2 zedge=float2(ddx(hw),ddy(hw));
    float shore=smoothstep(.00018,.0025,length(zedge));
    float back=saturate(.48+.63*dir.y);
    float gain=1.+.48*(1.-smoothstep(3.05,7.8,d));
    float3 sunSide=soaked*transmittance*gain+float3(.016,.102,.154)*(1.-extinction);
    float glaze=saturate(1.-smoothstep(.76,1.,hw)*.34);
    medium=lerp(sea+rays,sunSide+rays*.62,solid);
    medium+=float3(.071,.19,.224)*shore*back*solid*glaze*(.56+.44*shaft);
    float3 over=clean/max(dot(clean,float3(.2126,.7152,.0722)),.01);
    float bubble=smoothstep(.28,.93,over.b-over.r)*smoothstep(.12,.45,clean.b);
    medium+=bubble*solid*float3(.019,.034,.038);
    // A sparse suspended layer, locked to the world; parallax depends on
    // the distance from the eye. The samples stop at the opaque silhouette.
    float motes=0.;
    [unroll] for(int j=0;j<3;++j){
        float plane=1.31+2.54*j;
        float2 xy=(eyeClock.xy+dir.xy*plane+float2(.058*t,-.127*t)+11.7*j)*float2(6.1,5.3);
        float2 cell=floor(xy);
        float cond=hashCell(cell);
        float2 dust=frac(xy)-float2(.23+.54*hashCell(cell+5.),.23+.54*hashCell(cell+13.));
        float2 local=dust/float2(1.,1.37);
        motes+=smoothstep(.745,.98,cond)*exp2(-dot(local,local)*1240.)*
            smoothstep(-.14,.22,d-plane)*(.5+.42*mist);
    }
    medium+=float3(.16,.32,.38)*motes;
    // Attenuate the halo along each view ray. The point follows the hip
    // attachment, including torso rotation, instead of following the lens.
    float3 toLens=jewel.xyz-eyeClock.xyz;
    float travel=dot(dir,toLens);
    float3 lateral=toLens-dir*travel;
    float m2=dot(lateral,lateral);
    float pulse=jewel.w*smoothstep(0.,.1,travel);
    float openRay=1.-smoothstep(.075,.245,travel-d);
    float3 ember=float3(1.,.47,.086);
    float radius2=dot(rim-jewel.xyz,rim-jewel.xyz);
    medium+=pulse*ember*(.42*exp2(-17.*radius2)*solid+
        openRay*(.165*exp2(-24.*m2)+.27*exp2(-315.*m2)+.059*exp2(-7.*m2)));
    medium+=pulse*openRay*float3(.73,.53,.141)*exp2(-5910.*m2);
    medium+=shade*.19*solid*exp2(-1.2*dot(rim-diverFlash.xyz,rim-diverFlash.xyz));
    // The light originates at the compass and reaches the lens only
    // after it has swept over his coat. Do not illuminate a second figure.
    float fire=ignition.x*ignition.x;
    float dist=sqrt(m2);
    float rimLight=(dist-.69*fire)/(.034+.176*fire);
    float3 sunGold=float3(1.,.521,.092);
    medium+=fire*(sunGold*exp2(-rimLight*rimLight)*.719+
        float3(5.03,2.39,.418)*exp2(-m2/(.006+.347*fire))+
        float3(3.19,2.54,1.27)*exp2(-m2/(.001+.048*fire)));
    medium*=1.-.34*dot(uv-.5,uv-.5);
    float3 color=lerp(stock,medium,wetLine);
    color=pow(saturate(color/(1.+color*.68)),.80);
    return float4(color,1.);
}
)ABYSS";
// Three short-lived cavities at the three actual entry points. The air
// entrained by a tumbling torso continues down after the rim turns over.
// The volume is integrated from the viewer to the nearest opaque surface.
inline constexpr char Curtain[]=R"SPRAY(
Texture2D<float4> plateColor : register(t0);
Texture2D<float> hullZ : register(t1);
SamplerState screenRead : register(s0);
SamplerState pointRead : register(s1);
cbuffer DepthLight : register(b0) {
    row_major float4x4 inverseVP;
    float4 eyeClock;
    float4 bellImpact;
    float4 joeImpact;
    float4 lolaImpact;
};
Texture3D<float> eddies : register(t4);
SamplerState cloudy : register(s2);
float puff(float3 p){
    return eddies.SampleLevel(cloudy,p*(1./64.),0.);
}
float3 vent(float3 view,float len,float4 source,float salt,float jitter) {
    float t=eyeClock.w-source.w;
    float3 mass=0.;
    [branch] if(t>=0. && t<=1.92) {
    float3 a=eyeClock.xyz-source.xyz;
    float radius=min(1.52,.46+2.89*t);
    float g=max(dot(view.xz,view.xz),1.e-5);
    float b=dot(a.xz,view.xz);
    float det=b*b-g*(dot(a.xz,a.xz)-radius*radius);
    [branch] if(det>0.){
    float margin=sqrt(det);
    float nearT=max(.095,(-b-margin)/g);
    float endT=min(len+.012,(-b+margin)/g);
    float down=(1.-exp2(-5.1*t))*(2.82+.085*salt);
    float up=max(0.,t*((4.30+.08*salt)-4.905*t))+.19;
    [branch] if(abs(view.y)>.001){
        float lower=(-down-.1-a.y)/view.y;
        float upper=(up-a.y)/view.y;
        nearT=max(nearT,min(lower,upper));endT=min(endT,max(lower,upper));
    }
    [branch] if(endT>nearT){
    const int n=21;
    float stride=(endT-nearT)/float(n);
    float3 p=a+view*(nearT+stride*(.065+.87*jitter));
    [loop] for(int i=0;i<n;++i) {
        float h=p.y;
        float2 foot=p.xz+float2(.114,-.075)*(t+h*.33);
        float dist=length(foot),depth=max(0.,-h);
        float3 cloud=float3(foot.x+.24*h,h,foot.y+.176*h);
        float3 advect=cloud+float3(salt*1.8-.19*t, min(2.1,t*4.5)-.71*t,1.67*salt);
        float swell=puff(advect*float3(3.55,2.75,3.36)+salt);
        float cells=puff(advect*float3(10.33,12.31,9.63)+2.173*swell+t*float3(.33,-.63,.25));
        float fleck=puff(advect*30.7+2.72*cells-swell);
        float pattern=.40*swell+.391*cells+.209*fleck;
        float split=smoothstep(.307,.706,pattern);
        float2 spoke=foot/max(.038,dist);
        float torn=puff(float3(spoke*5.81+salt,salt*12.3));
        float top=(up-.18)*(.23+.72*torn)+.117*split;
            top+=.036*sin(29.*spoke.x+14.*spoke.y+salt)+.048*(fleck-.5);
        float outline=dist-(.162+1.21*t+max(0.,h)*(.27+.113*swell)+.137*(swell-.5));
        float crest=exp2(-263.*outline*outline)*(1.-smoothstep(top-.17,top+.035,h))
            *smoothstep(-.18,.06,h)*(1.-smoothstep(.17,.52,t));
        float froth=exp2(-88.*h*h)*(1.-smoothstep(.18+.78*t,.34+1.1*t,dist))
            *(.14+.86*split)*(1.-smoothstep(.18,.71,t));
        float cap=smoothstep(.09,.34,depth)*(1.-smoothstep(down-.63,down+.02,depth+.44*(.5-swell)));
        float front=saturate(depth/max(down,.17));
        float width=.246+.088*(1.-front)+.208*split+.208*t;
        float inner=dist-(.105+.074*front+.119*split)*(1.-smoothstep(.26,.8,t));
        float column=(.036+.964*split)*cap*exp2(-3.4*inner*inner/max(.08,width*width))
             *(1.-smoothstep(.35,1.61,t))*smoothstep(.04,.18,t);
        float dots=smoothstep(.63,.87,fleck);
        float sheet=crest*(.146+.854*split)*(8.62+7.3*dots);
        float water=column*(.66+1.53*dots)*1.88;
        float lip=dist-(.331+1.86*t+.097*swell+.043*sin(dot(spoke,float2(26.,-12.))));
            float ripple=exp2(-139.*h*h-93.*lip*lip)*(.18+.82*split)*(1.-smoothstep(.23,.61,t));
            float surface=froth*5.71+ripple*3.33;
        float dens=sheet+water+surface;
        mass+=float3(dens,dens*(.36+.37*split+.18*fleck+.39*dots),sheet+surface);
        p+=view*stride;
    }
    mass*=stride*smoothstep(0.,.063,t);
    }
    }
    }
    return mass;
}
// The waterline moves across the glass in camera depth. A narrow meniscus
// bends the transmitted scene. Thin rivulets split near the lower rim.
float4 wetLens(float2 uv,float height,float t,float3 spray,float density){
    float film=1.-smoothstep(.342,1.93,abs(height));
    float2 at=(uv-.5)*float2(1.778,1.);
    float3 g=float3(at*float2(5.4,3.73)-float2(.154,6.2)*t,1.1*t);
    float fold=puff(g+2.136);
    float flick=puff(g*2.77+fold*1.47+30.14);
    float noise=puff(g*8.51+flick);
    float edge=.28*(fold-.5)+.147*(flick-.5)+.038*(noise-.5);
    float distance=at.y-.585*height+edge;
    float skirt=exp2(-9.73*distance*distance);
    float border=exp2(-362.*distance*distance);
    float clear=1.-smoothstep(.021,.476,length(at*float2(.68,1.2)));
    float rim=saturate(.67+skirt*(flick-.32)-.205*clear);
    float3 veil=lerp(float3(.064,.391,.556),float3(.715,.847,.883),smoothstep(-.92,.88,height));
    float3 ref=0.;
    float reflection=0.;
    [branch] if(film>.001){
        float2 delta=float2((flick-.45)*.55,(fold-.49)*.68+.19*border);
        float density2=.28+.67*skirt+.75*border;
        float2 tap=uv+delta*.114*density2;
        float2 smear=float2(.0012,.0056)*(skirt+fold);
        float3 raw=(.32*plateColor.SampleLevel(screenRead,tap-smear,0).rgb+
                    .33*plateColor.SampleLevel(screenRead,tap+smear,0).rgb+
                    .35*plateColor.SampleLevel(screenRead,tap,0).rgb);
        raw=max(0.,raw);
        ref=pow(saturate(raw/(1.+raw*.68)),.8);
        ref=lerp(ref,veil,.29+.23*flick);
        ref+=float3(.63,.85,.95)*(.124*skirt+.36*border)*(.15+.61*noise);
        reflection=(.062+.42*skirt+.39*border)*film*rim;
    }
    float alpha=saturate(1.-exp2(-density));
    float k=reflection*(1.-alpha);
    float3 col=ref*k+spray*alpha;
    return float4(saturate(col/max(k+alpha,.0001)),saturate(k+alpha));
}
// Foaming sheets lift around the crown. The eye is always above the
// surface at the cut, with separate spray emitted from the moving spurs.
float4 throughWake(float2 uv,float3 view,float d,float jitter){
    float t=eyeClock.w;
    float3 eye=eyeClock.xyz;
    float4 top=bellImpact;
    float sunlit=smoothstep(-.63,.51,eye.y);
    float hold=(.83+.17*smoothstep(.001,.157,t))*(1.-smoothstep(.526,1.081,t));
    float3 start=eye-top.xyz;
    float3 axis=float3(1.,.41,1.);
    float a=dot(axis*view,axis*view);
    float b=dot(axis*view,axis*start);
    float c=dot(axis*start,axis*start);
    float wide=12.41+5.92*t;
    float s=b*b-a*(c-wide*wide);
    float optical=0.,radiance=0.;
    [branch] if(s>0.){
        float lo=max(.29,(-b-sqrt(s))/a);
        float hi=min(d+.05,(-b+sqrt(s))/a);
        [branch] if(hi>lo){
            float stride=min(hi-lo,17.1)/14.;
            float3 p=start+view*(lo+jitter*stride);
            float age=t+.13;
            [loop] for(int k=0;k<14;++k){
                float r=length(p.xz);
                float3 wp=p+top.xyz;
                float3 tex=wp*float3(.78,.51,.78)-float3(.81,6.7,-1.03)*age;
                float n=puff(tex*2.12);
                float fleck=puff(tex*6.31+n*2.68);
                float fine=puff(12.3*tex+fleck*2.94);
                float air=.38*n+.39*fleck+.23*fine;
                float h=wp.y-.23*(n-.47);
                float band=r-(5.814+age*8.71)-2.33*(n-.46);
                float sheet=exp2(-.513*band*band-.49*h*h);
                float low=exp2(-.07*r*r-.37*h*h);
                float lip=exp2(-.32*band*band-.163*p.y*p.y)*smoothstep(-.354,.21,h);
                float jet=exp2(-.062*r*r-.25*p.y*p.y);
                float cover=smoothstep(.36,.81,air);
                float density=sheet*.938+low*.414+lip*.378+jet*.104;
                float puffiness=stride*density*(.021+cover);
                optical+=puffiness;
                radiance+=puffiness*(.27+air*.73+.34*cover);
                p+=view*stride;
            }
        }
    }
    // The crown breaks the sheet ahead of the rising neck. Only let
    // detached spray graze the riders until the wave rolls behind them.
    float bright=saturate(radiance/(.0001+optical));
    float3 nearTint=lerp(float3(.392,.794,.888),float3(.87,.967,.986),sunlit);
    float3 solid=eye+view*min(d,97.)-top.xyz;
    float spot=length((solid-float3(0.,.41,0.))*float3(1.,1.36,1.));
    float grip=1.-smoothstep(.71,2.13,spot);
    float shield=(.49+.51*smoothstep(9.,14.,d))*(1.-.728*grip);
    float3 foam=nearTint*(.49+.51*bright);
    return wetLens(uv,eye.y,t,foam,optical*.946*hold*shield);
}
float4 PSWhiteWater(float4 sv:SV_POSITION,float2 uv:TEXCOORD0):SV_TARGET {
    float z=hullZ.SampleLevel(pointRead,uv,0).r;
    float4 world=mul(float4(uv.x*2.-1.,1.-uv.y*2.,min(z,.99999),1.),inverseVP);
    float3 endPoint=world.xyz/max(world.w,.000001)-eyeClock.xyz;
    float d=max(.005,length(endPoint));
    float4 mid=mul(float4(uv.x*2.-1.,1.-uv.y*2.,.81,1.),inverseVP);
    float3 view=normalize(mid.xyz-eyeClock.xyz*mid.w);
    float jitter=frac(52.982*.9999*frac(dot(sv.xy,float2(.06711056,.00583715))));
    [branch] if(lolaImpact.w<0.)return throughWake(uv,view,d,jitter);
    float3 mixAir=vent(view,d,bellImpact,.7,jitter)+vent(view,d,joeImpact,1.64,jitter)
                 +vent(view,d,lolaImpact,2.6,jitter);
    float3 tint=lerp(float3(.36,.73,.79),float3(.884,.968,.981),saturate(mixAir.z/max(.0001,mixAir.x)));
    float age=eyeClock.w;
    float wet=smoothstep(1.278,1.566,age);
    float3 paint=lerp(float3(.886,.924,.952),tint,wet);
    float gain=.27+.851*mixAir.y/max(.0001,mixAir.x);
    float density=mixAir.x*1.304;
    float3 color=paint*gain;
    [branch] if(eyeClock.y>-.62){
        // Submerged clothing loses contrast before the camera dives.
        // Use the opaque hit behind the wave, leave dry sleeves alone.
        float3 p=eyeClock.xyz+endPoint;
        float inSea=smoothstep(.018,.635,-p.y)*smoothstep(-.432,.315,eyeClock.y)*
                     (1.-smoothstep(6.38,9.6,d))*(1.-smoothstep(.9996,.9999999,z));
        [branch] if(inSea>.0001){
            float n=puff(p*3.31+age*float3(-.54,1.4,.375));
            float w=puff(p*float3(8.61,5.,16.)+n);
            float3 shadow=lerp(float3(.087,.212,.269),float3(.271,.386,.4),saturate(.67*n+.33*w));
            float op=inSea*(1.13+.82*saturate(-p.y));
            float white=1.-exp2(-density);
            float blue=(1.-white)*(1.-exp2(-op));
            color=(white*color+blue*shadow)/max(.0001,white+blue);
            density+=op;
        }
    }
    [branch] if(eyeClock.y<=-1.93 || eyeClock.y>=1.93)
        return float4(saturate(color),saturate((1.-exp2(-density))*.927));
    return wetLens(uv,eyeClock.y,age,color,density*.954);
}
)SPRAY";
inline ComPtr<ID3D11PixelShader> plume;
inline ComPtr<ID3D11ShaderResourceView> mistShape;
inline ComPtr<ID3D11SamplerState> mistRead;
inline bool BuildMist(ID3D11Device* device){
    mistShape.Reset();mistRead.Reset();
    constexpr unsigned edge=64u;
    std::vector<unsigned char> field(edge*edge*edge);
    unsigned s=59431583u;
    for(auto& v:field){
        s^=s<<13;s^=s>>17;s^=s<<5;
        v=static_cast<unsigned char>(s>>24);
    }
    D3D11_TEXTURE3D_DESC desc{};
    desc.Width=edge;desc.Height=edge;desc.Depth=edge;
    desc.MipLevels=1;desc.Format=DXGI_FORMAT_R8_UNORM;
    desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    desc.Usage=D3D11_USAGE_IMMUTABLE;
    D3D11_SUBRESOURCE_DATA seed{field.data(),edge,edge*edge};
    ComPtr<ID3D11Texture3D> noise;
    if(FAILED(device->CreateTexture3D(&desc,&seed,&noise)))return false;
    if(FAILED(device->CreateShaderResourceView(noise.Get(),nullptr,&mistShape)))return false;
    D3D11_SAMPLER_DESC filter{};
    filter.AddressU=filter.AddressV=filter.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;
    filter.ComparisonFunc=D3D11_COMPARISON_NEVER;
    filter.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    filter.MaxAnisotropy=1;
    return SUCCEEDED(device->CreateSamplerState(&filter,&mistRead));
}
inline ComPtr<ID3D11PixelShader> shader;
inline ComPtr<ID3D11Buffer> parameters;
inline ID3D11Device* device=nullptr;
inline RenderMesh driftwood[4],air;
inline RenderMesh& spar=driftwood[0];
struct Constants {
    XMFLOAT4X4 inverse{};
    XMFLOAT4 camera{},diver{},jewel{},ignition{};
    XMFLOAT4X4 freight[4]{};
};
inline float Random(unsigned i) {
    i^=i>>16; i*=0x7feb352du; i^=i>>15; i*=0x846ca68bu; i^=i>>16;
    return float(i & 65535u)/65535.f;
}
inline RenderMesh Wreckage(unsigned seed){
    CpuMesh m;
    const auto random=[&](unsigned j){return Random(j+3841u*seed+617u);};
    const int wedges=seed==0?19:seed==1?11:seed==2?6:9;
    const float half=seed==0?.087f:seed==1?.052f:seed==2?.017f:.032f;
    const float depth=half*(seed==3?.89f:.34f);
    const float span=seed==0?.61f:seed==1?.39f:seed==2?.34f:.65f;
    const float bend=(random(873)-.46f)*.9f*half;
    // The wood separates lengthwise. Every strip shares its boundary
    // with its neighbour but breaks off at a different depth at each end.
    const auto pointAt=[&](int n,int end,float top){
        const float x=2.f*float(n)/float(wedges)-1.f;
        const float sliver=random(47u*end+unsigned(n));
        const float z=span*(end?1.f:-1.f)*(.39f+.41f*sliver+.12f*x+(n%5==2?.19f:0.f));
        const float y=depth*top*(.92f+.06f*random(540+n))+bend*z*z/(span*span);
        return XMFLOAT3{x*half+.054f*z*half,y,z};
    };
    for(int j=0;j<wedges;++j){
        const auto a=pointAt(j,0,1),b=pointAt(j,1,1),c=pointAt(j+1,1,1),d=pointAt(j+1,0,1);
        const auto e=pointAt(j,0,-1),f=pointAt(j,1,-1),g=pointAt(j+1,1,-1),h=pointAt(j+1,0,-1);
        const float dye=.55f+.51f*random(222+j);
        const XMFLOAT3 oak{.452f*dye,.214f*dye,.081f*dye};
        const XMFLOAT3 bevel{.633f*dye,.381f*dye,.182f*dye};
        const XMFLOAT3 tar{.091f*dye,.063f*dye,.038f*dye};
        const XMFLOAT3 paint=seed==1?XMFLOAT3{.067f*dye,.168f*dye,.205f*dye}:oak;
        AddQuad(m,a,b,c,d,paint);AddQuad(m,e,h,g,f,oak);
        AddQuad(m,d,h,e,a,bevel);AddQuad(m,f,g,c,b,bevel);
        if(!j)AddQuad(m,e,f,b,a,tar);
        if(j+1==wedges)AddQuad(m,d,c,g,h,tar);
    }
    if(seed==0 || seed==3){
        const int turns=seed==3?4:2;
        for(int k=0;k<turns;++k){
            const float z=(k-.5f*(turns-1))*.0143f;
            AddBox(m,{0,0,z},{half+.0045f,depth+.004f,.0065f},
                seed==0?XMFLOAT3{.12f,.097f,.063f}:XMFLOAT3{.52f,.30f,.149f},1.f,false,false,false);
        }
        if(!seed)for(float x:{-.052f,.052f})
            AddBox(m,{x,depth+.004f,0.f},{.007f,.004f,.008f},{.57f,.39f,.15f},1.f,false,false,false);
    }
    return CreateRenderMesh(std::move(m));
}
inline RenderMesh Bubbles(){
    CpuMesh m;
    for(unsigned n=0;n<20;++n){
        const float r=n<5 ? .015f+.021f*Random(3+n) : .003f+.009f*Random(3+n);
        XMFLOAT3 center{(Random(91+n)-.5f)*.57f,(Random(120+n)-.5f)*1.45f,(Random(217+n)-.5f)*.42f};
        // Broken silhouette, mirrored lower glint, pinprick specular return.
        for(int k=0;k<12;++k){
            if(k==0 || k==6 || k==7 || k==10)continue;
            const auto at=[&](int j,float rad){
                const float a=XM_2PI*float(j)/12.f;
                return XMFLOAT3{center.x+rad*std::cos(a),center.y+.89f*rad*std::sin(a),center.z};
            };
            const float ri=(k==4?.48f:.78f)*r;
            const auto x=at(k,r),y=at(k+1,r),z=at(k+1,ri),w=at(k,ri);
            XMFLOAT3 tint=k==4?XMFLOAT3{2.2f,3.7f,4.2f}:XMFLOAT3{.41f,1.3f,1.6f};
            AddQuad(m,x,y,z,w,tint); AddQuad(m,w,z,y,x,tint);
        }
    }
    return CreateRenderMesh(std::move(m));
}
#include "studio_foam.h"
#include "studio_hold.h"
} // namespace DeepWater

inline void PrepareAbyss(){
    Veil::Prepare();
    using namespace DeepWater;
    if(!g_renderer.device || (device==g_renderer.device.Get() && shader && parameters))return;
    Veil::preparedDive=false;
    const auto blob=CompileShader(RecoverLight,"PSAbyss","ps_5_0");
    shader.Reset();parameters.Reset();plume.Reset();
    const auto white=CompileShader(Curtain,"PSWhiteWater","ps_5_0");
    if(white && BuildMist(g_renderer.device.Get()))g_renderer.device->CreatePixelShader(white->GetBufferPointer(),white->GetBufferSize(),nullptr,&plume);
    if(!blob || FAILED(g_renderer.device->CreatePixelShader(blob->GetBufferPointer(),
        blob->GetBufferSize(),nullptr,shader.GetAddressOf())))return;
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth=sizeof(Constants);
    desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    desc.Usage=D3D11_USAGE_DEFAULT;
    if(FAILED(g_renderer.device->CreateBuffer(&desc,nullptr,parameters.GetAddressOf())))return;
    for(unsigned n=0;n<4;++n)driftwood[n]=Wreckage(n);
    Effervescence::Prepare(g_renderer.device.Get());
    Hold::Prepare();
    air=Bubbles();
    if(Review())WriteRuntimeDiagnostic("studio_sunrise","Bell, one flash and cut to the sea");
    device=g_renderer.device.Get();Veil::preparedDive=true;
}
inline bool Veil::StormReady(){
    using namespace DeepWater;
    return Witness::cut() && library.device==g_renderer.device.Get() && library.watch && image.srv && preparedDive &&
        mistShape && mistRead && device==g_renderer.device.Get() &&
        shader && parameters && g_renderer.stylizedDepthSrv &&
        g_game.debugCloudDiagnosticView==0 &&
        !g_game.debugCloudRawAtmosphere && !g_game.debugWeatherManual;
}
inline void BindAbyss(const XMMATRIX& view,const XMMATRIX& projection,const XMFLOAT3& eye){
    using namespace DeepWater;
    if(!shader || !parameters || device!=g_renderer.device.Get())return;
    const bool deck=Witness::cut();
    if(deck && (!Veil::library.watch || !g_renderer.stylizedDepthSrv || !mistShape))return;
    const auto foot=Immersion()?Castaway():Passage::Base();
    Constants vars{};
    XMStoreFloat4x4(&vars.inverse,XMMatrixInverse(nullptr,view*projection));
    vars.camera={eye.x,eye.y,eye.z,Elapsed()};
    if(Immersion()){
        vars.jewel=story.compassLight;
        for(unsigned i=0;i<4;++i)vars.freight[i]=Hold::inverse[i];
    }
    vars.ignition.x=Becoming::fire();
    vars.ignition.y=Veil::image.srv?1.f:0.f;
    vars.ignition.z=Immersion()?Elapsed():Crest();
    vars.diver={foot.x,foot.y+.95f,foot.z,Clamp01(g_game.lightningFlashIntensity)};
    if(deck){
        const auto& a=story.witnessEye;const auto& b=story.witnessRim;
        const float distance=XMVectorGetX(XMVector3Length(XMLoadFloat3(&a)-XMLoadFloat3(&eye)));
        using Nightwatch::Anatomy::S;
        const float t=Witness::time();
        const float flash=(g_game.debugCloudLightningEnabled && g_game.debugCloudLightningDensity>0.f)?
            S(t,.824f,.914f)*(1.f-S(t,.951f,1.149f))+.41f*S(t,1.139f,1.193f)*(1.f-S(t,1.21f,1.469f)):0.f;
        vars.camera.w=t;
        vars.diver={a.x,a.y,a.z,Nightwatch::Anatomy::Aperture(false,2,Total())};
        vars.jewel={b.x,b.y,b.z,distance};
        vars.ignition={flash,Witness::close()?1.f:0.f,Witness::heave(),Veil::image.srv?1.f:0.f};
    }
    g_renderer.context->UpdateSubresource(parameters.Get(),0,nullptr,&vars,0,0);
    g_renderer.context->PSSetShader(deck?Veil::library.watch.Get():shader.Get(),nullptr,0);
    g_renderer.context->PSSetConstantBuffers(0,1,parameters.GetAddressOf());
    // The surface was already composited. Only opaque geometry should
    // occlude the submerged performer, never a second copy of the waves.
    g_renderer.context->PSSetShaderResources(2,1,Veil::image.srv.GetAddressOf());
    g_renderer.context->PSSetShaderResources(4,1,mistShape.GetAddressOf());
    g_renderer.context->PSSetSamplers(2,1,mistRead.GetAddressOf());
    if(g_renderer.stylizedDepthSrv)
        g_renderer.context->PSSetShaderResources(1,1,g_renderer.stylizedDepthSrv.GetAddressOf());
}
inline void ShowSlipstream(const XMMATRIX& view,const XMMATRIX& projection,const XMFLOAT3& eye){
    using namespace DeepWater;
    const float weather=FlightMist(eye.y);
    if(weather<=0.f || !parameters || !Veil::library.watch || !Veil::image.srv ||
       !g_renderer.stylizedDepthSrv || !g_renderer.alphaBlendState || !mistShape || !mistRead ||
       device!=g_renderer.device.Get() || !PirateSkyRavager::Model::ready)return;
    const auto& root=PirateSkyRavager::Model::root;
    const float yaw=PirateSkyRavager::Control::heading;
    Constants vars{};
    XMStoreFloat4x4(&vars.inverse,XMMatrixInverse(nullptr,view*projection));
    vars.camera={eye.x,eye.y,eye.z,Elapsed()};
    vars.diver={root.x,root.y,root.z,0.f};
    vars.jewel={std::cos(yaw),0.f,-std::sin(yaw),0.f};
    vars.ignition={weather,2.f,0.f,1.f};
    auto* c=g_renderer.context.Get();
    c->UpdateSubresource(parameters.Get(),0,nullptr,&vars,0,0);
    c->PSSetShader(Veil::library.watch.Get(),nullptr,0);
    c->PSSetConstantBuffers(0,1,parameters.GetAddressOf());
    c->PSSetShaderResources(1,1,g_renderer.stylizedDepthSrv.GetAddressOf());
    c->PSSetShaderResources(2,1,Veil::image.srv.GetAddressOf());
    c->PSSetShaderResources(4,1,mistShape.GetAddressOf());
    c->PSSetSamplers(2,1,mistRead.GetAddressOf());
    c->OMSetBlendState(g_renderer.alphaBlendState.Get(),nullptr,0xffffffffu);
    c->DrawIndexed(6,0,0);
    c->OMSetBlendState(nullptr,nullptr,0xffffffffu);
    if(Review()){
        static int mark=-1;
        const int now=int(Elapsed()*2.f);
        if(now!=mark){
            mark=now;
            char text[94]{};std::snprintf(text,sizeof text,"t=%.3f eye=%.1f air=%.3f",Elapsed(),eye.y,weather);
            WriteRuntimeDiagnostic("wing_cloud",text);
        }
    }
}
inline void ShowEntry(const XMMATRIX& view,const XMMATRIX& projection,const XMFLOAT3& eye){
    using namespace DeepWater;
    const float t=Elapsed();
    const bool into=Immersion();
    if(Review() && story.flareAt>=0.f && (into || Crest()<2.291f)){
        static float last=-2.f;
        if(std::abs(t-last)>.0004f){
            char note[200]{};
            std::snprintf(note,sizeof note,"t %.6f age %.6f shot %d gold %.6f eye %.4f crown %.4f",
                t,t-story.flareAt,into?1:2,Becoming::exposure(),eye.y,into?0.f:Passage::Base().y);
            WriteRuntimeDiagnostic("studio_flash",note);
            last=t;
        }
    }
    if((into && (t<1.042f || t>3.17f))||(!into && Crest()>=1.48f)||!plume||!parameters||!g_renderer.stylizedDepthSrv||!g_renderer.alphaBlendState){
        Effervescence::Draw(view,projection,eye,t);return;
    }
    Constants v{};
    XMStoreFloat4x4(&v.inverse,XMMatrixInverse(nullptr,view*projection));
    v.camera={eye.x,eye.y,eye.z,t};
    const auto b=EntryMark(0),j=EntryMark(1),l=EntryMark(2);
    v.diver={b.x,0.f,b.z,1.102f};
    v.jewel={j.x,0.f,j.z,1.129f};
    v.ignition={l.x,0.f,l.z,1.217f};
    if(!into){
        auto point=Passage::Base();
        v.diver={point.x,point.y,point.z,0.f};
        v.ignition.w=-1.f;
        v.camera.w=Crest();
    }
    auto* c=g_renderer.context.Get();
    c->UpdateSubresource(parameters.Get(),0,nullptr,&v,0,0);
    c->PSSetShader(plume.Get(),nullptr,0);
    c->PSSetShaderResources(4,1,mistShape.GetAddressOf());
    c->PSSetSamplers(2,1,mistRead.GetAddressOf());
    c->PSSetConstantBuffers(0,1,parameters.GetAddressOf());
    c->PSSetShaderResources(1,1,g_renderer.stylizedDepthSrv.GetAddressOf());
    c->OMSetBlendState(g_renderer.alphaBlendState.Get(),nullptr,0xffffffffu);
    c->DrawIndexed(6,0,0);
    c->OMSetBlendState(nullptr,nullptr,0xffffffffu);
    Effervescence::Draw(view,projection,eye,t);
}
inline void AddAbyss(){
    if(!Immersion() || !DeepWater::shader)return;
    const float seconds=std::max(0.f,FallSeconds());
    const auto foot=Castaway();
    DeepWater::Hold::Sink(seconds);
    const auto spawn=[](const RenderMesh& mesh,XMFLOAT3 p,XMFLOAT3 rotation,float scale){
        Object o;
        o.mesh=mesh;o.position=p;o.rotation=rotation;o.scale={scale,scale,scale};
        o.excludeFromWaterReflection=true;o.directionalShadowDisabled=true;
        g_dynamicObjects.push_back(std::move(o));
    };
    for(unsigned i=0;i<37;++i){
        const auto r=[&](unsigned n){return DeepWater::Random(131u*i+n);};
        const float a=2.399963f*i+.15f;
        const float radius=2.43f+r(7)*5.44f;
        const float life=std::max(0.f,seconds-1.56f*r(8));
        const float hit=1.f-std::exp(-life*1.16f);
        const float y=-.21f-.75f*hit-life*(.27f+.87f*r(2));
        if(y<foot.y-8.f || y>foot.y+8.f)continue;
        XMFLOAT3 p{foot.x+std::sin(a)*radius+.28f*std::sin(seconds*.73f+a),
                   y,foot.z+std::cos(a)*radius+.29f*std::sin(seconds*.46f-a)};
        // The pressure front carries the broken spars out of his path.
        const float wash=Becoming::ease(seconds,5.21f,7.51f);
        p.x+=wash*(2.714f+r(22))*std::sin(a);
        p.z+=wash*(2.714f+r(23))*std::cos(a);
        p.y+=wash*(2.87f+r(26));
        const float cam=Length2D(p,g_game.camera.position);
        if(cam<1.48f)continue;
        const unsigned style=i%9==4?0u:i%5==1?1u:i%4==0?3u:2u;
        const float velocity=r(1)-.5f;
        const float spin=velocity*(.36f*life+3.83f*hit);
        const float size=(.28f+.75f*r(5))*(style==2?.69f:.93f)*SmoothStep01(Clamp01((cam-1.48f)/.67f));
        const float depthFade=1.f-wash*SmoothStep01(Clamp01((seconds-6.4f)/1.84f));
        if(depthFade>.011f)spawn(DeepWater::driftwood[style],p,{spin+.64f*a,a+life*.17f,.87f*spin+r(0)*XM_PI},size*depthFade);
    }
    // The spray pass handles the pockets of air and waterline effervescence.
}
} // namespace PiratePrologue
