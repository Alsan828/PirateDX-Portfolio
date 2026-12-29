// Compiled as a separate PS for the five Gullhook actors. Keep the crew
// on the weather clock and shadow atlas, but group large light shapes
// before sampling the head chart. This file lives inside shader setup.
constexpr std::string_view kIllustration=R"INK(
// The same light block uses the first 23 slots for the shore. In
// creature shots use the contact capsules defined in the current pose.
struct RiderSide {
    float4 heel,knee,elbow,wrist,knuckle;
    float4 nails[5];
};
struct RiderBody {
    float4 pelvis,chest,head;
    RiderSide arm[2];
};
cbuffer RidgeLight : register(b1) {
    float4 ridgeActors;
    float4 reservedCove[22];
    float4 ridgeAxis[3];
    RiderBody riderPose[2];
};
float RidgeContact(float3 p,float3 a,float3 b,float radius,float blur) {
    float3 edge=b-a;
    float u=saturate(dot(p-a,edge)*rcp(max(1.e-7,dot(edge,edge))));
    float3 v=p-a-edge*u;
    float d=max(0.,sqrt(dot(v,v))-radius);
    return exp2(-1.23*d*d/(blur*blur));
}
float RiderWeight(float3 world,float3 normal,RiderBody r) {
    float units=rcp(max(.52,r.pelvis.w));
    float3 p=(world-r.pelvis.xyz)*units;
    float occlusion=0.;
    [branch] if(dot(p,p)<2.03) {
        float3 rib=(r.chest.xyz-r.pelvis.xyz)*units;
        float3 head=(r.head.xyz-r.pelvis.xyz)*units;
        float core=RidgeContact(p,0.,rib,.139,.193);
        float headShade=RidgeContact(p,rib,head,.086,.214);
        float body=.508*core+.195*headShade;
        float limb=0.,grip=0.;
        [unroll] for(int side=0;side<2;++side){
            RiderSide k=r.arm[side];
            float3 knee=(k.knee.xyz-r.pelvis.xyz)*units;
            float3 ankle=(k.heel.xyz-r.pelvis.xyz)*units;
            float3 elbow=(k.elbow.xyz-r.pelvis.xyz)*units;
            float3 wrist=(k.wrist.xyz-r.pelvis.xyz)*units;
            float3 knuckle=(k.knuckle.xyz-r.pelvis.xyz)*units;
            float3 hip=.227*knee;
            limb=max(limb,.51*RidgeContact(p,hip,knee,.081,.096));
            limb=max(limb,.458*RidgeContact(p,knee,ankle,.071,.099));
            limb=max(limb,.374*RidgeContact(p,elbow,wrist,.043,.088));
            limb=max(limb,.213*RidgeContact(p,rib,elbow,.07,.149));
            [branch] if(dot(p-wrist,p-wrist)<.126) {
                float palm=RidgeContact(p,wrist,knuckle,.028,.039);
                float3 span=(k.nails[1].xyz-k.nails[4].xyz)*units;
                float tips=0.;
                [unroll] for(int j=0;j<5;++j) {
                    float3 from=j==0?lerp(wrist,knuckle,.34)+span*.218:knuckle+span*((2.41-j)*.17);
                    float3 to=(k.nails[j].xyz-r.pelvis.xyz)*units;
                    tips=max(tips,RidgeContact(p,from,to,j==0?.012:.009,.0155));
                }
                grip=max(grip,max(.537*palm,.622*tips));
            }
        }
        occlusion=1.-(1.-max(body,limb))*(1.-.32*min(body,limb))*(1.-grip);
    }
    return min(.798,occlusion);
}
// An overlapping edge on each nacre scale, attached in the head's own
// frame. Band-limit both the seam and its catchlight before pulling back.
float3 Nacre(float3 pigment,float3 p,float3 n,float sea,float brightness,float rain){
    float3 local=p-float3(ridgeAxis[0].w,ridgeAxis[1].w,ridgeAxis[2].w);
    float3 q=float3(dot(local,ridgeAxis[0].xyz),dot(local,ridgeAxis[1].xyz),dot(local,ridgeAxis[2].xyz));
    float2 uv=float2(q.x,q.z-.126*q.y);
    uv.y+=.081*sin(uv.x*3.38)+.047*sin(uv.y*2.46+.46);
    uv.x+=.071*sin(uv.y*3.26+.13)+.171*uv.y;
    uv*=lerp(float2(8.85,14.2),float2(7.34,11.7),sea);
    float2 footprint=fwidth(uv);
    float clear=1.-smoothstep(.12,.64,max(footprint.x,footprint.y));
    clear*=(1.-smoothstep(3.25,8.,dot(q,q)))*smoothstep(.106,.675,abs(dot(n,ridgeAxis[1].xyz)));
    // Use alternate overlapping rows. A shallow scallop on the sea
    // crest gives way to longer, pointed scales on the sky form.
    float seam=0.,sheen=0.,tile=0.;
    [unroll] for(int i=0;i<2;++i) {
        float row=floor(uv.y)+i;
        float u=uv.x+.5*row;
        float x=2.*abs(frac(u)-.5);
        float h=frac(.739*(row+37.4)*frac(.269*(floor(u)+24.12)));
        float edge=lerp(.09+.581*pow(x,1.31),.08+.481*x*x,sea)+.029*h;
        float d=uv.y-row+edge;
        float w=.036+.63*max(footprint.x,footprint.y);
        float fade=1.-smoothstep(.77,1.032,x);
        seam=max(seam,fade*(1.-smoothstep(0.,w,abs(d)))*.036/w);
        sheen=max(sheen,fade*(1.-smoothstep(0.,w+.026,abs(d-.066)))*.062/(w+.026));
        tile+=fade*(1.-smoothstep(.0,.58,abs(d-.28)))*(h-.413);
    }
    pigment*=1.+clear*(-.234*seam+.064*tile);
    pigment+=lerp(float3(.107,.068,.062),float3(.041,.068,.095),sea)*
        (.26+.39*rain+.51*brightness)*clear*sheen;
    float shadow=0.;
    [branch] if(ridgeActors.y>.001)shadow=ridgeActors.y*RiderWeight(p,n,riderPose[0]);
    [branch] if(ridgeActors.z>.001)shadow=max(shadow,ridgeActors.z*RiderWeight(p,n,riderPose[1]));
    return pigment*(1.-float3(1.067,1.,.904)*shadow);
}
// This entry point only receives opaque portrait and creature surfaces.
// Deliberately bypass the town/ship BRDF, soot, wet pavement and lantern
// additive passes. Fog, the real cloud shadow and the directional CSM stay.
// The two corneal reflections are painted over the iris, separately from
// the underlying pigment. The radius is in units of the actual iris. Cover
// a fractional pixel analytically when the actor is framed from the waist up.
float IrisReflection(float2 separation,float2 extent,float2 footprint)
{
    float2 filtered=sqrt(extent*extent+.24f*footprint*footprint);
    float2 p=separation/filtered;
    float area=(extent.x*extent.y)/(filtered.x*filtered.y);
    return area*exp2(-1.18f*dot(p,p));
}
float3 GlazedEye(VSOut input,float3 paint,float3 viewDir,float id,float day,float sky,float key,float2 uvWidth)
{
    float radius=id<.5f?3.858f:id<1.5f?4.041f:id<2.5f?4.665f:id<3.5f?3.591f:3.87f;
    float span=id<.5f?15.59f:id<1.5f?16.54f:id<2.5f?16.41f:id<3.5f?15.64f:16.68f;
    float2 uv=(input.uv*float2(4096,4608)-float2(32.5f,4128.5f))/447.f;
    float2 p=(uv-.5f)*float2(span,-span);
    p.y-=abs(id-2.f)<.50f?.41f:.27f;
    p/=radius;
    float2 footprint=clamp(uvWidth*float2(4096.f,4608.f)*(span/(447.f*radius)),.008f.xx,2.5f.xx);
    float pix=max(footprint.x,footprint.y);
    float fade=1.f-smoothstep(.57f,1.3f,pix);
    float aa=.41f*pix+.025f;
    float t=length(p);
    float body=1.f-smoothstep(.87f-aa,1.02f+aa,t);
    float dark=1.f-smoothstep(-.22f-aa,.43f+aa,-p.y);
    float pupil=1.f-smoothstep(.31f-aa,.446f+aa,length(p*float2(1.168f,.931f)));
    float rim=smoothstep(.712f-aa,.948f+aa,t)*(1.f-smoothstep(.988f-aa,1.12f+aa,t));
    float3 glass=pow(max(paint,.002f.xxx),1.89f.xxx);
    float value=dot(glass,float3(.2126f,.7152f,.0722f));
    float3 lens=lerp(value.xxx,glass,1.066f+.052f*body);
    lens*=lerp(float3(.925f,.936f,.992f),float3(.957f,.996f,1.033f),day);
    lens*=lerp(.802f,1.04f,sky)*lerp(1.f,.898f,body);
    lens*=1.f-(.22f*dark*body+.21f*rim+.29f*pupil)*fade;
    // A tiny caustic on the opposite edge of the cornea. The limbal ring and
    // vertically oval pupil remain readable whichever way the iris is looking.
    float2 caustic=float2(p.x-.14f,(p.y+.617f)*2.42f);
    float arc=exp2(-4.3f*dot(caustic,caustic));
    lens+=float3(.052f,.115f,.123f)*arc*fade*(1.f-pupil);
    float3 tangent=input.authoredWorldTangent.xyz;
    float3 up=cross(tangent,input.authoredWorldNormal)*input.authoredWorldTangent.w;
    float2 roll=float2(dot(tangent,viewDir),dot(up,viewDir));
    float2 glint=float2(-.295f,.202f)+clamp(roll,-.54f,.54f)*float2(.165f,.142f);
    float soft=IrisReflection(p-glint,float2(.236f,.201f),footprint);
    float crystal=IrisReflection(p-glint,float2(.151f,.136f),footprint);
    float flick=IrisReflection(p-float2(.373f,-.322f)-.067f*roll,float2(.085f,.062f),footprint);
    float3 daylight=lerp(float3(.83f,.915f,1.04f),float3(1.05f,1.021f,.974f),day);
    lens+=(daylight*(1.65f*crystal+.143f*soft)+float3(.48f,.74f,.91f)*flick)*(.97f+.18f*key)*fade;
    return max(0.f,lens);
}
)INK" R"INK(
float3 PaintedRadiance(VSOut input,float3 albedo,float3 normal,float3 viewDir){
    float3 lightDir=normalize(sceneLightDirection.xyz+.0001f);
    float visibility=SampleSceneShadow(input.worldPosition,normal,lightDir)*CloudShadowAt(input.worldPosition);
    float nightAmount=saturate(sceneLightingParams.z);
    float rain=saturate(sceneMaterialParams.z);
    float townAmbientAccess=1.f;
    float ambientAmount=max(0.f,sceneLightingParams.x);
    float3 ambient=lerp(.07f.xxx,fogAmbientColor.rgb,saturate(.22f+1.1f*ambientAmount));
    float halfFacing=saturate(dot(normalize(lightDir+viewDir+.0001f),normal));
    float3 orm=authoredOrm.Sample(authoredSampler,input.uv).rgb;
    MaterialInfo material=(MaterialInfo)0;
    material.albedo=albedo;
    material.metallic=orm.b;
    material.roughness=orm.g;
    material.ao=orm.r;
    float3 lit=albedo*sceneLightColorIntensity.rgb*visibility*saturate(dot(normal,lightDir))*sceneLightColorIntensity.a;
    float3 grazing=ambient*pow(halfFacing,26.f)*(.07f+.09f*rain);
    float3 color=albedo*ambient*material.ao+lit;
    {
        const float3 yInk=float3(.2126f,.7152f,.0722f);
        float3 broadN=normalize(input.authoredWorldNormal);
        float frontDot=dot(broadN,viewDir);
        float3 smoothN=broadN*sign(frontDot);
        float day=1.0f-smoothstep(.03f,.93f,nightAmount);
        float access=lerp(.78f,1.0f,visibility)*townAmbientAccess;
        float key=saturate(sceneLightColorIntensity.a*visibility*1.12f);
        float skyLift=saturate(dot(ambient,yInk));
        // A compressed skylight response keeps a mid-tone in overcast weather.
        float wash=lerp(.48f,.715f,day)+.24f*skyLift;
        float3 paper=lerp(float3(.79f,.825f,.972f),float3(1.01f,.98f,.99f),day)*wash;
        paper+=.18f*(ambient-skyLift.xxx);
        float nl=dot(smoothN,lightDir);
        float litN=nl*.86f+.14f*dot(normal,lightDir);
        float aa=min(.135f,max(.039f,fwidth(litN)*.78f));
        float turn=smoothstep(-.105f-aa,-.056f+aa,litN);
        float crown=smoothstep(.59f-aa,.72f+aa,litN);
        float edge=1.f-smoothstep(.07f,.40f,abs(frontDot));
        float ink=1.f-smoothstep(.046f,.17f,abs(frontDot));
        float topEdge=smoothstep(-.19f,.52f,smoothN.y+.31f*nl);
        float specBand=smoothstep(.78f,.87f,halfFacing);
        float3 cool=float3(.53f,.565f,.719f);
        float3 level=lerp(cool,float3(.97f,.948f,1.015f),turn*.75f+.25f*crown);
        float3 tint=lerp(float3(.69f,.815f,1.0f),float3(1.0f,.88f,.72f),key);
        float3 sunlight=tint*key*(.047f+.19f*turn+.16f*crown);
        float occlude=lerp(.76f,1.0f,material.ao)*access;
        float3 paint=max(0.f,lerp(dot(albedo,yInk).xxx,albedo,1.115f));
        float value=dot(paint,yInk);
        const float2 chart=input.color.xy-16.f;
        const float2 pixel=max(fwidth(chart),.0001f.xx);
        // Weathered scale and nacre keep a broad reflected sky and a fine
        // coloured rim as the two giants pass through the cloud layer.
        float3 outputLight=color;
        [branch] if (input.flags.y < -31.5f)
        {
            float sea=step(-32.5f,input.flags.y);
            float3 crest=lerp(float3(1.f,.25f,.11f),float3(.18f,.82f,.96f),sea);
            float trace=lerp(paint.r-max(paint.g,paint.b),min(paint.g,paint.b)-paint.r,sea);
            float vein=smoothstep(.085f,.29f,trace);
            float3 shell=paint*(level*paper*1.22f+.18f+sunlight)*lerp(.69f,1.f,material.ao);
            float3 scaleLight=.19f*lit+.45f*grazing+shell*.78f+.36f*color;
            scaleLight+=crest*(vein*.43f+edge*(.038f+.133f*topEdge))*wash;
            scaleLight+=float3(.47f,.65f,.87f)*specBand*(.018f+.07f*key);
            // Warm nacre on lit edges. Keep a cool strip of skylight
            // on wet storm silhouettes; do not lift the entire shadow.
            scaleLight+=paint*(.047f+.066f*rain)*saturate(.4f+.6f*broadN.y);
            scaleLight+=edge*topEdge*(.08f+.075f*rain)*lerp(float3(1,.78f,.64f),float3(.48f,.79f,1),sea);
            [branch] if(ridgeActors.x==1863.)
                scaleLight=Nacre(scaleLight,input.worldPosition,smoothN,sea,key,rain);
            outputLight=scaleLight;
        }
        // GHS4 actors have a real lip opening, a separate iris, sculpted
        // lids and hair cards. Evaluate the actual pigments on these surfaces.
        )INK" R"INK(
        else if(abs(input.color.x-19.75f)<.004f){
            float region=saturate(-20.f-input.flags.y);
            float plane=saturate(-input.flags.x);
            float id=floor((input.color.z-1.5f)/4096.f);
            float cavity=saturate((input.color.x-19.75f)*(65536.f/255.f));
            float canopy=saturate((input.color.z-2.f-id*4096.f)/255.f);
            float exposed=1.f-saturate(.445f*cavity+.555f*canopy);
            // Close geometry hides more of the blue sky than the warm deck bounce.
            float3 ambientShade=1.f-float3(.47f,.536f,.569f)*cavity-float3(.061f,.10f,.136f)*canopy;
            float fringe=smoothstep(.176f,.685f,canopy)*smoothstep(.37f,1.04f,chart.y);
            float spun=step(8.f/9.f,input.uv.y);
            float strip=floor(8.f*input.uv.x);
            float iris=spun*float(strip==0.f);
            float hand=spun*float(strip==1.f);
            float lip=spun*float(strip==2.f);
            float brows=spun*float(strip==3.f);
            float wisp=spun*float(strip==4.f);
            float jewel=spun*float(strip==5.f);
            float lipskin=lip*smoothstep(.16f,.52f,value);
            float fairHair=1.f-step(.5f,abs(id-3.f));
            float skinHue=smoothstep(.041f,.16f,albedo.r-albedo.b)*smoothstep(.23f,.51f,albedo.g);
            float head=(1.f-spun)*smoothstep(.24f,.83f,plane);
            float young=1.f-step(2.5f,id);
            float arm=region*skinHue*(1.f-smoothstep(-2.56f,-1.75f,chart.y));
            float face=saturate(head*skinHue+lipskin);
            float flesh=saturate(face+hand+(1.f-spun)*arm);
            float metal=max(jewel,smoothstep(.19f,.71f,material.metallic)*(1.f-.89f*flesh));
            float locks=(1.f-spun)*smoothstep(-.86f,.53f,chart.y)*region*(1.f-metal)*(1.f-face)
                     *smoothstep(.04f,.14f,albedo.r-albedo.b)*(1.f-.5f*step(.68f,albedo.b)*young);
            locks=saturate(locks+wisp);
            float3 n=normalize(lerp(smoothN,normal,.14f+.18f*metal));
            // A narrow strip of skylight on the shadow side of a lock, separate
            // from the marked silhouette. The secondary source is eye-relative.
            float3 right=normalize(cross(float3(0,1,0),viewDir)+float3(.001f,0,0));
            float3 portraitDir=normalize(.4f*lightDir+.71f*viewDir+.53f*right+float3(0,.54f,0));
            float nd=dot(smoothN,portraitDir);
            float fil=dot(n,portraitDir);
            float softSun=saturate(.64f*key+.23f*day+.19f);
            float crease=saturate(.18f+dot(n,float3(0,.65f,0))+.18f*fil);
            float aaC=clamp(fwidth(fil)*.63f,.04f,.18f);
            float band=smoothstep(.11f-aaC,.17f+aaC,fil);
            float sunPatch=smoothstep(.12f-aa,.28f+aa,litN)*key;
            float facing=smoothstep(.51f-aa,.82f+aa,fil);
            float facingRim=1.f-smoothstep(.035f,.48f,abs(frontDot));
            float3 upper=float3(.56f,.79f,1.f);
            float3 warm=float3(1.f,.83f,.64f);
            float3 sparkle=lerp(upper,warm,softSun);
            float3 bevel=lerp(upper,warm,smoothstep(-.59f,.6f,nl));
            float3 sky=lerp(float3(.65f,.71f,.95f),float3(1.02f,.99f,.98f),.74f*day+.23f*skyLift);
            float litAccess=.80f+.20f*visibility;
            float gain=lerp(.68f,.99f,day)*litAccess;
            // The exposed plane receives the blue sky while the shadow stays warm.
            // Material masks are authored for the skin, hair and the embroidered rim.
            float damp=saturate(.82f*rain+.29f*(1.f-day)+.17f*(1.f-key));
            float3 dye=max(0.f,lerp(dot(albedo,yInk).xxx,albedo,1.106f+.223f*damp));
            float3 pigment=pow(max(dye,.002f.xxx),1.605f.xxx);
            float3 thread=pigment*(sky*(.44f+.24f*band+.146f*facing+.14f*crease)
                           +warm*(.14f*sunPatch+.074f*crown*key))*gain;
            thread*=lerp(.65f,1.04f,material.ao);
            float3 sheen=normalize(portraitDir+viewDir+.0001f);
            float gloss=pow(saturate(dot(normal,sheen)),22.f);
            float tight=pow(halfFacing,46.f);
            float wet=(.047f+.055f*rain)*(1.f-material.roughness);
            thread+=sparkle*wet*(.47f*gloss+key*tight);
            // The yellow metal weave is darker away from the reflected sky.
            float reflection=saturate(dot(reflect(-viewDir,normal),float3(.05f,.91f,.11f))*.5f+.5f);
            float bounce=smoothstep(.44f,.56f,reflection);
            float contourLobe=smoothstep(.76f,.94f,reflection);
            float3 gold=lerp(float3(1,.93f,.84f),upper,.27f*(1.f-key));
            float3 fitting=pigment*(.61f+.44f*bounce+.33f*band+.41f*sunPatch+.1f*crease)
                           *sky*gain + gold*(.16f*contourLobe+.26f*gloss+.59f*key*tight)*wash;
            float3 cloth=lerp(thread,fitting,metal);
            float angle=n.y+.146f*dot(n,right)+.149f*fil;
            float softBand=smoothstep(-.06f-aaC,.13f,angle)*(1.f-smoothstep(.23f,.44f+aaC,angle));
            float ridge=smoothstep(.17f-aaC,.184f,angle)*(1.f-smoothstep(.192f,.218f+aaC,angle));
            float3 hair=pigment*(.53f+.31f*band+.158f*crease+.13f*facing+.44f*sunPatch)
                *sky*gain*lerp(.935f,1.11f,fairHair);
            hair+=(.031f+.14f*value)*(.64f*softBand+.34f*ridge)*(.35f+.65f*band)
                *lerp(float3(.84f,.57f,.46f),upper,.40f+.39f*fairHair)*wash;
            hair+=pigment*(.16f+.43f*sunPatch)*facingRim*topEdge;
            // Separate the main satin ribbon from a quieter secondary skylight.
            float halo=smoothstep(.006f,.51f,n.y+.27f*dot(n,right));
            float glossBand=1.f-smoothstep(.021f,.145f+aaC,abs(angle-.351f));
            float velvet=halo*glossBand*(.38f+.62f*facing)*exposed;
            hair+=velvet*(.057f+.083f*value)*lerp(float3(.89f,.655f,.595f),upper,.43f*fairHair);
            hair*=1.134f+.127f*exposed+.126f*damp;
            // Open-sky reflection on the rolling strands, prevented under the fringe.
            float3 glimmer=lerp(float3(.394f,.666f,1.f),float3(1.f,.86f,.69f),day*(1.f-.59f*damp));
            float ribbon=glossBand*halo*(.27f+.73f*exposed)*(.8f+.20f*facing);
            hair+=glimmer*(.027f+.151f*damp)*ribbon;
float ribbonBack=smoothstep(-.161f,.42f,smoothN.y-.72f*dot(smoothN,right));
hair+=damp*ribbonBack*exposed*(.182f*glossBand+.082f*softBand)*float3(.425f,.667f,1.f);
hair*=1.f+damp*(.078f+.124f*ribbonBack);
            float3 finish=lerp(cloth*1.105f,hair,locks);
            finish+=bevel*facingRim*topEdge*(.036f+.081f*key+.121f*locks+.055f*metal)*wash;
            finish=lerp(finish,finish*.54f+float3(.006f,.003f,.011f),ink*(1.f-.78f*topEdge));
            finish*=ambientShade;
            // Only the outer, sky-facing silhouette catches the second light.
            float edgeLight=facingRim*exposed*exposed*smoothstep(-.4f,.58f,n.y-.341f*dot(n,right));
            finish+=edgeLight*(.062f+.127f*locks+.125f*metal)*lerp(upper,warm,.68f*day);
            float grazingSky=(1.f-smoothstep(.074f,.403f,abs(frontDot)))
                *smoothstep(-.25f,.619f,dot(smoothN,normalize(float3(0,1,0)-right*.61f)))
                *smoothstep(.29f,.81f,exposed);
            finish+=glimmer*grazingSky*(.052f+.335f*damp)*(.75f+.3f*locks+.49f*metal);
            finish+=damp*metal*contourLobe*exposed*float3(.132f,.171f,.239f);
finish+=damp*pow(saturate(halo*exposed*contourLobe),2.f)*(.008f+.057f*metal)*glimmer;
            // Group the two cheek planes. Keep the light broad across the nose
            // and tighten it under the jaw. Leave the lash and lip edges sharp.
            float cheek=smoothstep(-.062f-aaC,.125f+aaC,nd);
            float brow=smoothstep(1.03f,1.61f,chart.y);
            float chin=(1.f-smoothstep(-.63f,-.023f,chart.y))*head;
            float throat=smoothstep(.14f,.61f,-smoothN.y);
            float3 faceKey=lerp(float3(.84f,.574f,.641f),float3(1.084f,.989f,.954f),cheek);
            float3 fill=lerp(faceKey,float3(.94f,.76f,.86f),.39f*throat+.20f*brow);
            fill*=lerp(float3(.737f,.775f,.95f),float3(1.f,.985f,.948f),day);
            float shape=.92f+.096f*saturate(nd)+.07f*facing+.052f*sunPatch;
            float3 skinBase=lerp(albedo,dye,.3f+.284f*damp);
            float3 skin=pow(max(skinBase,.002f.xxx),1.582f.xxx)
                       *fill*(shape-.18f*throat-.11f*chin-.061f*brow);
            skin*=lerp(.765f,1.f,litAccess)*lerp(.85f,1.f,material.ao);
            skin+=float3(.04f,.018f,.017f)*max(0.f,cheek-.38f)*face;
            skin+=bevel*edge*topEdge*(.047f+.056f*key)*wash;
            skin+=float3(.046f,.038f,.03f)*pow(saturate(dot(smoothN,sheen)),47.f)*face;
            float3 underBrow=1.f-float3(.077f,.124f,.138f)*fringe;
            float3 transmission=lerp(float3(.70f,.586f,.576f),1.05f.xxx,1.f-cavity);
            skin*=transmission*underBrow*(1.02f-.062f*canopy);
            skin+=bevel*(.094f*edgeLight)*(.35f+.65f*face);
            float blushLight=(.41f+.59f*cheek)*(1.f-.57f*throat)*(1.f-.38f*fringe);
            skin*=1.f+(.044f+.211f*damp)*face*blushLight;
skin*=1.f+damp*float3(.166f,.115f,.065f)*(.58f+.42f*face)*(.67f+.33f*exposed);
skin+=damp*float3(.042f,.015f,.008f)*face*blushLight*exposed;
            skin+=glimmer*grazingSky*(.055f+.129f*damp)*(.69f+.31f*face);
            // The bright side follows the actor. Leave the opposing cheek in
// a softer violet half tone under the storm clouds.
float playLight=damp*face*exposed*smoothstep(-.41f,.26f,n.y)*(.42f+.58f*blushLight);
skin*=1.f+playLight*lerp(float3(-.053f,-.14f,-.083f),float3(.145f,.091f,.067f),
 smoothstep(-.14f-aaC,.198f+aaC,dot(smoothN,right)+.16f*nd));
// A small inlay casts almost no shadow in the distant cascade.
        // Approximate the diamond and boss in the same space as the held prop.
        // Keep the soft edge and the cool bounce attached to the moving grip.
        [branch] if(ridgeActors.x==1257. &&
                    dot(ridgeAxis[0].xyz,ridgeAxis[0].xyz)>4.){
            float3 rel=input.worldPosition-float3(ridgeAxis[0].w,ridgeAxis[1].w,ridgeAxis[2].w);
            float3 gem=float3(dot(rel,ridgeAxis[0].xyz),dot(rel,ridgeAxis[1].xyz),dot(rel,ridgeAxis[2].xyz));
            float gap=max(0.f,-gem.z-.09f);
            float2 xy=abs(gem.xy);
            float outline=min(dot(xy,float2(.905,.425))-.205f,length(xy)-.216f);
            float blur=.044f+gap*.58f;
            float edgeMask=1.-smoothstep(-blur,.018f+blur,outline);
            float contact=edgeMask*(1.-smoothstep(.0,.206,gap))*(1.-smoothstep(-.033,.026,gem.z));
            skin*=1.-contact*float3(.522,.584,.514);
            skin+=contact*float3(.0031,.0061,.0088)*(1.-smoothstep(.15f,.324f,length(xy)));
        }
        finish=lerp(finish,skin,flesh);
            float3 mouth=lerp(pow(max(albedo,.003f.xxx),1.81f.xxx)*float3(.78f,.66f,.72f),skin,lipskin);
            finish=lerp(finish,mouth,lip);
            float3 feature=pow(max(albedo,.002f.xxx),1.93f.xxx)*float3(.82f,.724f,.862f);
            finish=lerp(finish,feature*(.85f+.15f*exposed),brows);
            float2 uvWidth=fwidth(input.uv);
            [branch] if(iris>.5f)
                finish=GlazedEye(input,albedo,viewDir,id,day,exposed,key,uvWidth);
            outputLight=max(0.f,finish);
        }
        )INK" R"INK(
        else {
            float portrait=saturate(-input.flags.x);
            float region=saturate(-20.0f-input.flags.y);
            float code=floor(input.color.z-1.5f);
            float actorId=floor(code/4096.f);
            bool navigator=abs(actorId-2.0f)<.5f;
            float warm=smoothstep(.055f,.174f,albedo.r-albedo.b);
            float metal=smoothstep(.25f,.81f,material.metallic);
            float skin=region*warm*smoothstep(.39f,.73f,albedo.r)*smoothstep(.15f,.45f,albedo.g)*(1.f-metal);
            float hair=region*(1.f-portrait)*(1.f-skin)*(1.f-metal)
                *smoothstep(-.52f,.54f,chart.y)*smoothstep(.035f,.157f,albedo.r-albedo.b);
            float3 woven=paint*lerp(.77f,1.08f,smoothstep(.025f,.81f,value));
            float3 cloth=woven*(level*paper+sunlight)*occlude+.113f*lit+.13f*grazing;
            // Narrow highlights on buckles. A wider, broken band follows the
            // hair silhouette even when it falls under the ship's shadow.
            float glintBand=smoothstep(.915f,.964f,halfFacing);
            float3 brass=cloth*.82f+lit*.59f+albedo*wash*(.09f+.28f*specBand)
                      +float3(.98f,.88f,.69f)*(.08f+.39f*key)*glintBand;
            float strandAngle=smoothN.y+.22f*nl+.077f*normal.y;
            float strand=smoothstep(.18f,.32f,strandAngle)*(1.f-smoothstep(.35f,.48f,strandAngle));
            float3 locks=paint*(level*paper+sunlight)*occlude*lerp(float3(.86f,.783f,.827f),float3(1.073f,.903f,.921f),float(navigator))
                        +strand*(.12f+.11f*key)*(paint+float3(.06f,.029f,.023f))*wash;
            float3 originalCast=lerp(lerp(cloth,brass,metal),locks,hair);
            float3 backlight=lerp(float3(.47f,.65f,.91f),tint,.64f*key);
            originalCast+=backlight*edge*topEdge*(.044f+.147f*key+.071f*hair)*wash;
            originalCast=lerp(originalCast,originalCast*.32f+float3(.012f,.007f,.021f),ink*(1.f-.67f*topEdge));
            float joe=1.f-step(.5f,abs(actorId-1.f));
            float3 fill=paper*lerp(float3(.875f,.775f,.853f),float3(1.125f,1.033f,.966f),turn)
                     +.058f*day+sunlight*.68f;
            originalCast=lerp(originalCast,paint*fill*lerp(.80f,1.f,material.ao)*(.985f-.103f*joe),skin*.88f);
            [branch] if(portrait>0.0001f)
            {
                float front=smoothstep(-.04f,.27f,frontDot);
                float jawShade=1.0f-smoothstep(-.64f,-.075f,chart.y);
                float under=smoothstep(.18f,.78f,-broadN.y);
                float pigment=smoothstep(.18f,.59f,value);
                // Use the hue of the occluded side of the face, never a dark
                // projected spot across the eyes. Feather a single cheek break.
                float shadow=smoothstep(-.39f,-.16f,nl+.05f-.28f*smoothstep(1.04f,1.43f,chart.y));
                float3 soft=max(paper,float3(.56f,.571f,.64f))
                    *lerp(float3(.865f,.705f,.836f),float3(1.084f,1.015f,.994f),shadow);
                soft+=float3(.072f,.047f,.039f)*day+.151f*tint*key*shadow;
                fill=soft*lerp(.88f,1.f,material.ao);
                float3 localLight=fill*(1.f-.165f*under-.20f*jawShade);
                float3 broadLit=paint*tint*(.108f*key*shadow);
                float3 warmSkin=paint*lerp(.54f.xxx,1.194f.xxx,albedo)*lerp(1.f,.832f,joe);
                float3 portraitColor=warmSkin*localLight*lerp(.65f,1.f,pigment)+pigment*broadLit;
                float2 cheekP=float2((abs(chart.x)-1.13f)*.94f,(chart.y-.51f)*1.69f);
                float cheek=(1.f-smoothstep(.0f,.78f,length(cheekP)))*pigment;
                portraitColor*=1.f+float3(.061f,-.095f,-.059f)*cheek;
                float2 nose=float2(chart.x,chart.y-.346f);
                float noseShadow=1.f-smoothstep(.50f,1.02f,length((nose+float2(-.063f,.045f))*float2(5.45f,14.5f)));
                portraitColor*=1.f-float3(.16f,.26f,.18f)*noseShadow*front*joe;
                portraitColor+=edge*topEdge*backlight*(.036f*wash);
                float voice=fmod(floor(code/64.f),64.f)/63.f;
                float blink=fmod(code,64.f)/63.f;
                float visible=front*(1.0f-smoothstep(.115f,.31f,pixel.y));
                float2 eye=float2(abs(chart.x)-1.0f,chart.y-1.0f);
                [branch] if(navigator)
                {
                    float3 art=portraitColor;
    )INK" R"INK(
                    float eyelight = 1.0f-smoothstep(.174f,.265f,abs(eye.y));
                    float detail = eyelight*(1.0f-smoothstep(.48f,.63f,abs(eye.x)));
                    // Top lid follows the upward sweep of the lashes. Only mask
                    // the iris while blinking. The highlights live in the artwork.
                    float outer = eye.x;
                    float arch = saturate(1.0f-outer*outer*3.09f);
                    float top = .192f*arch+.14f*outer-.008f;
                    float bottom = -.126f*arch+.12f*outer-.023f;
                    float feather = .012f+.42f*pixel.y;
                    float edge = lerp(top+.036f,bottom+.012f,blink);
                    float closed = smoothstep(edge-feather,edge+feather,eye.y)
                        *(1.0f-smoothstep(top+.014f,top+.065f,eye.y))*saturate(3.2f*blink);
                    float rim = (1.0f-smoothstep(.009f,.023f+feather,abs(eye.y-edge)))*blink;
                    float3 lid = float3(.986f,.589f,.405f)*localLight*(.89f+.09f*arch)+.28f*broadLit;
                    float3 lash = float3(.056f,.019f,.009f)*localLight;
                    float2 lensP = float2((outer+.071f*sign(chart.x))*.56f,eye.y-.052f);
                    float sparkle = (1.0f-smoothstep(.008f,.023f+.21f*pixel.y,length(lensP)));
                    art += sparkle*float3(.42f,.51f,.56f)*day*(1.0f-blink);
                    float3 eyed = lerp(art*lerp(.65f,1.04f,pigment),lid,closed);
                    art = lerp(art,lerp(eyed,lash,rim),detail*visible);
                    // The mouth is attached to the deformed vertices. Open a
                    // narrow tapered gap inside the original upturned lip line.
                    float lipX = abs(chart.x)*1.16f;
                    float lipY = chart.y-.083f*lipX*lipX*lipX;
                    float opening = saturate(1.0f-lipX*lipX);
                    float halfWidth = (.007f+.061f*voice)*opening;
                    float lipAA = max(.005f,.43f*pixel.y);
                    float air = (1.f-smoothstep(halfWidth-lipAA,halfWidth+lipAA,abs(lipY+.018f*voice)))
                        *(1.0f-smoothstep(.75f,1.f,lipX))*saturate(voice*3.4f);
                    float3 cavity = float3(.098f,.023f,.021f)*localLight;
                    float lightBand = smoothstep(.024f,.044f,lipY)*smoothstep(.54f,.91f,voice);
                    cavity += lightBand*float3(.55f,.40f,.30f)*localLight;
                    art = lerp(art,cavity,visible*air*.94f);
                    portraitColor = art;
                }
                else
                {
                    float slope = eye.x*.049f;
                    float eyelid = slope-.038f+.095f*eye.x*eye.x;
                    float radius = length(float2(eye.x*1.98f,(eye.y-slope)*7.7f));
                    float eyeMask = 1.0f-smoothstep(.72f,1.23f,radius);
                    // Move the upper lid toward the curved lower lash. Reproduce
                    // local lighting on the lid, leaving fringe and brows intact.
                    float edge = lerp(.155f,eyelid,blink);
                    float feather = .013f+.43f*pixel.y;
                    float cover = smoothstep(edge-feather,edge+feather,eye.y)*saturate(blink*2.5f);
                    float lash = (1.0f-smoothstep(.009f,.023f+feather,abs(eye.y-edge))) * blink;
                    float3 lid = float3(.89f,.58f,.427f)*fill*material.ao + broadLit*.52f;
                    float3 ink = float3(.118f,.054f,.04f)*fill;
                    // Softly deepen the painted irises. Keep the highlight much
                    // smaller than the pupil, even under a bright overcast sky.
                    float shortFace = 1.0f-step(.5f,abs(actorId-1.0f));
                    float2 orb = float2(eye.x*.51f, (eye.y-.006f)*lerp(1.0f,.74f,shortFace));
                    float distEye = length(orb);
                    float blurEye = min(.04f,pixel.y*.53f);
                    float iris = 1.0f-smoothstep(.063f-blurEye,.088f+blurEye,distEye);
                    float pupil = 1.0f-smoothstep(.029f-blurEye,.047f+blurEye,distEye);
                    float3 irisTint = lerp(float3(.082f,.049f,.029f),float3(.055f,.099f,.116f),shortFace);
                    float3 irisLight = fill*irisTint*(1.0f-saturate(orb.y*8.0f)*.60f);
                    float3 openEye = lerp(portraitColor*.94f,irisLight,iris*.73f);
                    openEye = lerp(openEye,ink*.175f,.88f*pupil);
                    float2 glintPos = orb + float2(.021f*sign(chart.x),-.026f);
                    float glint = 1.0f-smoothstep(.006f,.018f+.32f*blurEye,length(glintPos));
                    openEye += glint*.48f*(1.0f-blink)*day*access;
                    float3 closedEye = lerp(lerp(openEye,lid,cover),ink,lash);
                    portraitColor = lerp(portraitColor,closedEye,visible*eyeMask);
                    // Follow the original lip arc as the jaw turns. Only darken the
                    // opening during speech. Preserve the painted mouth at rest.
                    float curve = actorId < .5f ? -.021f : actorId < 1.5f ? .068f : .018f;
                    float lipX = chart.x * (actorId > 1.5f ? 1.65f : 1.42f);
                    float lipY = chart.y-curve*lipX*lipX+.022f*voice;
                    float halfGap = (.010f+.046f*voice)*saturate(1.0f-lipX*lipX);
                    float lipAA = max(.0075f,.48f*pixel.y);
                    float gap = (1.0f-smoothstep(halfGap-lipAA,halfGap+lipAA,abs(lipY))) *
                        (1.0f-smoothstep(.75f,1.0f,abs(lipX))) * saturate(voice*2.6f);
                    float3 inner = ink*float3(1.47f,1.02f,1.11f)+.12f*portraitColor;
                    float lowerLip = 1.0f-smoothstep(.0f,.055f,abs(lipY+halfGap));
                    inner += lowerLip*float3(.093f,.042f,.034f)*fill;
                    portraitColor = lerp(portraitColor,inner,gap*visible*.83f);
                }
                // Keep the graphic lip seam and outer lash at dialogue scale.
                float brow=1.f-smoothstep(.52f,.72f,abs(eye.x));
                float topArc=.135f-.373f*eye.x*eye.x+.061f*eye.x;
                float upper=1.f-smoothstep(.014f,.027f+pixel.y*.39f,abs(eye.y-topArc));
                float mouthLine=1.f-smoothstep(.013f,.032f+pixel.y*.34f,abs(chart.y-.068f*chart.x*chart.x*2.1f+.01f));
                float seam=mouthLine*(1.f-smoothstep(.31f,.68f,abs(chart.x)))*.45f;
                float contour=joe*visible*max(seam,upper*brow*(1.f-blink)*.70f);
                portraitColor=lerp(portraitColor,float3(.036f,.011f,.018f),contour);
                originalCast=lerp(originalCast,portraitColor,portrait);
            }
            float bounce=saturate(.71f-.62f*key)*(.74f+.26f*rain);
            float facialPlane=saturate(portrait*1.12f+.24f*skin);
            float3 bookLight=float3(1.0f,.814f,.713f)*(.076f+.048f*day);
            // Preserve dark hair and contact shadows beneath collars.
            originalCast+=bounce*facialPlane*bookLight*smoothstep(.12f,.64f,value);
            originalCast+=bounce*paint*.101f*saturate(.62f+.52f*broadN.y);
            float commander=1.f-step(.5f,abs(actorId-3.f));
            float faceShape=lerp(.86f,1.05f,smoothstep(-.37f,.46f,litN));
            originalCast*=lerp(1.f,faceShape,portrait*.84f);
            originalCast*=lerp(1.f,.79f,commander*region);
            outputLight=originalCast;
        }
        return saturate(outputLight);
    }
}

MeshPSOut PSIllustrated(VSOut input)
{
    if(weatherResolveParams.z<-.5f)clip((input.worldPosition.y-weatherResolveParams.w)*weatherResolveParams.z);
    if(authoredPass.x>.5f && weatherResolveParams.z>=-.5f)clip(input.worldPosition.y);
    float4 base=authoredBase.Sample(authoredSampler,input.uv);
    float3 normal=SurfaceNormal(input);
    float3 viewDir=normalize(cameraPositionTime.xyz-input.worldPosition);
    [branch] if(input.flags.y< -29.9f && input.flags.y> -31.1f){
        // Work from the displaced triangle in ship space. The cloth compute
        // pass moves its vertices without rewriting the painted tangent frame.
        // Differentiating before world translation avoids distant position jitter.
        float3 tx=mul(ddx(input.localPosition),(float3x3)world);
        float3 ty=mul(ddy(input.localPosition),(float3x3)world);
        float3 patchN=cross(tx,ty);
        float area2=dot(patchN,patchN);
        patchN=area2>1.e-22f?patchN*rsqrt(max(area2,1.e-22f)):normal;
        patchN=dot(patchN,normal)<0.f?-patchN:patchN;
        normal=normalize(lerp(normal,patchN,.43f));
        TownReceiverPlane sheet=(TownReceiverPlane)0;
        sheet.cascades.dxWorld=tx;
        sheet.cascades.dyWorld=ty;
        sheet.cascades.enabled=area2>1.e-22f?1.f:0.f;
        clip(input.color.a*base.a-authoredSurface.w);
        float3 textile=base.rgb;
        float3 sun=normalize(sceneLightDirection.xyz+.0001f);
        float face=dot(normal,sun);
        // Light through the reverse face is transmitted. Bias by the
        // geometric side facing the light, regardless of camera side.
        float3 side=dot(patchN,sun)<0.f?-patchN:patchN;
        float clear=SampleSceneShadowWithReceiver(input.worldPosition,side,sun,sheet);
        float directVisibility=saturate(clear*CloudShadowAt(input.worldPosition));
        float luma=dot(textile,float3(.2126f,.7152f,.0722f));
        if(input.color.z>1.5f){
            // The standalone player's blue squadron has the same physical
            // profile as its rival. Reverse the values of scarlet and gold.
            float vermilion=smoothstep(.029f,.15f,textile.r-textile.g);
            float3 blue=lerp(float3(.03f,.088f,.185f),float3(.24f,.53f,.83f),saturate(luma*2.38f));
            textile=lerp(textile,blue,vermilion*(1.f-smoothstep(.37f,.66f,textile.g)));
        }
        float day=1.f-saturate(sceneLightingParams.z);
        float sunPower=saturate(sceneLightColorIntensity.a);
        float front=smoothstep(-.09f,.68f,face);
        float lightThrough=smoothstep(.055f,.75f,-face);
        float wrap=.36f+.64f*smoothstep(-.22f,.94f,face);
        float3 sky=lerp(float3(.267f,.305f,.37f),float3(.411f,.446f,.499f),saturate(.54f+normal.y*.53f));
        sky*=lerp(.68f,1.06f,day)*(.73f+.27f*clear);
        float3 warm=float3(1.f,.947f,.845f);
        float3 direct=warm*(.135f*wrap+.57f*front+.34f*lightThrough);
        direct*=directVisibility*(.24f+.95f*sunPower);
        // Keep the unlit weave blue and let the sail emblem survive
        // shadowed folds. A backlit sheet stays lighter than opaque wood.
        float3 sail=pow(max(.001f.xxx,textile),.93f.xxx)*(sky+direct)*input.color.r;
        sail+=float3(.023f,.035f,.057f)*(1.f-smoothstep(.16f,.57f,luma))*input.color.r;
        MeshPSOut cloth;
        cloth.color=float4(saturate(ApplyAtmosphericFog(sail,input.viewDepth,input.worldPosition)),1);
        cloth.normalMask=float4(normalize(mul(float4(normal,0.f),view).xyz)*.5f+.5f,.625f);
        return cloth;
    }
    float3 result=PaintedRadiance(input,base.rgb,normal,viewDir);
    float3 mist=ApplyAtmosphericFog(result,input.viewDepth,input.worldPosition);
    MeshPSOut o;
    o.color=float4(saturate(mist),saturate(input.color.a*base.a));
    // Unorm class 3/4. The weather resolve preserves this authored
    // indirect term instead of estimating a second shadow from the nose.
    o.normalMask=float4(normalize(mul(float4(normal,0.f),view).xyz)*.5f+.5f,.75f);
    return o;
}
)INK" R"INK(
VSOut VSContour(VSIn input)
{
    VSOut o=VSMain(input);
    float3 n=normalize(mul(float4(o.authoredWorldNormal,0.f),view).xyz);
    float2 axis=n.xy;
    // Extrude in projected space. The depth bias moves the shell away
    // from the actual face, leaving ears, lip and fringe unobstructed.
    float fade=1.f-smoothstep(3.7f,13.f,o.viewDepth);
    float weight=lerp(.00151f,.00234f,saturate(.5f-n.y*.65f))*fade;
    float2 dir=axis*rsqrt(.039f+dot(axis,axis));
    o.position.xy+=weight*float2(dir.x*projection[0][0]/projection[1][1],dir.y)*o.position.w;
    float z=o.viewDepth+.0021f+.0027f*o.viewDepth;
    float4 deeper=mul(float4(0,0,z,1),projection);
    o.position.z=deeper.z*o.position.w/max(.001f,deeper.w);
    return o;
}
MeshPSOut PSContour(VSOut input)
{
    float3 viewDir=normalize(cameraPositionTime.xyz-input.worldPosition);
    float side=dot(normalize(input.authoredWorldNormal),viewDir);
    clip(.13f-side);
    clip(12.9f-input.viewDepth);
    float3 source=authoredBase.Sample(authoredSampler,input.uv).rgb;
    float light=dot(source,float3(.2126f,.7152f,.0722f));
    // Let the fibre tint the close line. Blonde and silver edges catch the light.
    float3 ink=float3(.014f,.009f,.026f)+source*lerp(float3(.128f,.067f,.105f),float3(.307f,.211f,.289f),smoothstep(.31f,.87f,light));
    MeshPSOut o;
    o.color=float4(ApplyAtmosphericFog(ink,input.viewDepth,input.worldPosition),1);
    o.normalMask=float4(.5f,.5f,1,0);
    return o;
}
)INK";
