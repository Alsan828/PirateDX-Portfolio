#pragma once
// In Effervescence. vTidalDrains walks the weighted bind surface along
// transitions from shadowed grooves to gilt. Each line stays on one bone.
// Coordinates are metres on the 110 m form, before the breach transform.
inline CrownTrack mandible{};
struct Spillway { bool lower;float length;P sample[11]; };
inline const Spillway channels[]={
    {true,7.6909f,{{-8.6111f,37.6724f,33.3360f},{-8.1270f,37.0623f,33.2888f},{-7.5597f,37.0027f,33.0947f},{-6.8303f,37.0128f,33.3116f},{-6.1949f,37.1287f,33.6129f},{-5.6175f,37.1046f,33.8003f},{-4.9261f,36.7811f,33.8776f},{-4.9806f,36.4414f,33.2663f},{-5.0718f,36.0582f,32.4896f},{-5.1102f,35.6041f,31.9731f},{-4.6102f,35.0286f,32.0963f}}},
    {true,6.3969f,{{-7.0367f,37.1544f,34.7160f},{-6.4827f,36.9496f,35.0120f},{-5.9813f,36.6302f,35.1076f},{-5.5188f,36.1719f,35.1490f},{-5.0727f,35.6952f,35.1584f},{-4.6185f,35.2264f,35.1170f},{-4.3362f,34.6888f,35.0187f},{-4.1468f,34.0971f,34.8133f},{-3.7689f,33.5884f,34.6201f},{-3.4059f,33.7611f,34.1705f},{-2.8337f,33.7050f,34.4652f}}},
    {true,4.6208f,{{-4.4582f,36.1291f,35.8932f},{-4.2277f,35.7415f,35.7563f},{-3.9458f,35.3823f,35.7231f},{-3.5863f,35.0545f,35.7435f},{-3.4692f,34.6684f,35.6606f},{-3.4247f,34.2346f,35.4007f},{-3.2734f,33.8498f,35.3481f},{-2.9034f,33.5198f,35.3440f},{-2.4936f,33.4036f,35.2417f},{-2.0638f,33.4392f,35.1088f},{-1.6192f,33.5894f,34.9693f}}},
    {true,5.0031f,{{-1.7082f,35.2120f,36.9597f},{-1.4820f,34.7703f,37.0749f},{-1.1744f,34.4171f,37.2414f},{-0.8218f,34.1153f,37.4238f},{-0.6820f,33.6369f,37.4042f},{-0.4286f,33.2340f,37.5196f},{-0.1188f,32.8540f,37.5915f},{0.1650f,32.4086f,37.5057f},{0.2241f,32.0067f,37.2840f},{0.2671f,31.6988f,36.9648f},{0.7955f,31.5142f,36.8639f}}},
    {true,4.9784f,{{0.3470f,33.8987f,38.2398f},{0.4468f,33.4466f,38.0613f},{0.4503f,32.9666f,38.0059f},{0.4609f,32.5465f,38.2284f},{0.7066f,32.1214f,38.1115f},{0.9823f,31.7076f,38.0938f},{1.2169f,31.2675f,38.0320f},{1.4647f,30.8372f,37.9741f},{1.6500f,30.4456f,37.7916f},{1.9415f,30.0899f,37.8317f},{2.3542f,29.7659f,38.0474f}}},
    {true,5.8434f,{{1.9163f,32.3156f,38.9303f},{2.3886f,31.9805f,38.8461f},{2.5844f,31.5521f,38.8109f},{2.7819f,31.0139f,38.8738f},{3.0608f,30.5048f,38.9364f},{3.3358f,29.9920f,38.9997f},{3.6453f,29.4949f,39.0833f},{3.9477f,28.9962f,39.1634f},{4.1871f,28.4754f,39.2064f},{4.3378f,27.9078f,39.2185f},{4.5826f,27.3919f,39.1246f}}},
    {true,6.0164f,{{4.5721f,33.6055f,38.3713f},{4.7024f,33.0216f,38.3333f},{4.5958f,32.4297f,38.1983f},{4.4162f,31.9146f,38.3720f},{4.6728f,31.5105f,38.0260f},{4.5756f,31.0420f,38.2722f},{4.8250f,30.4940f,38.2035f},{4.9544f,29.9445f,38.0419f},{4.7818f,29.3662f,37.9375f},{4.5300f,28.9821f,38.0280f},{3.9517f,28.8140f,38.0444f}}},
    {true,4.3390f,{{4.8653f,34.3988f,36.2411f},{4.8324f,33.9493f,36.2457f},{4.8149f,33.5617f,36.3695f},{5.0340f,33.2654f,36.4887f},{5.1741f,32.9566f,36.4497f},{4.9995f,32.5650f,36.2861f},{4.9302f,32.1549f,36.3412f},{4.8806f,31.7290f,36.4572f},{4.8177f,31.3069f,36.5734f},{4.7158f,30.8969f,36.6662f},{4.5843f,30.4919f,36.7580f}}},
    {true,3.0642f,{{4.8640f,34.8257f,33.9489f},{4.8121f,34.4955f,33.8884f},{4.7771f,34.2049f,33.8741f},{4.7672f,33.9665f,33.9633f},{4.7639f,33.7685f,34.2749f},{4.7518f,33.5396f,34.4066f},{4.6303f,33.2312f,34.3442f},{4.3838f,33.1299f,34.3085f},{4.0781f,33.0551f,34.3093f},{3.8045f,32.9501f,34.3876f},{3.5455f,32.8226f,34.5331f}}},
    {true,4.7629f,{{4.9727f,35.8931f,32.2830f},{4.9037f,35.4629f,32.0362f},{4.8232f,34.9890f,32.0868f},{4.7250f,34.5113f,32.3513f},{4.4583f,34.4319f,32.4575f},{3.8849f,34.4268f,32.4969f},{3.6176f,34.4313f,32.7789f},{3.3317f,34.3281f,33.0589f},{2.9124f,34.3347f,32.8751f},{2.5123f,34.2939f,32.8785f},{2.1536f,34.0388f,32.6968f}}},
    {false,6.3249f,{{0.9452f,47.4427f,38.6651f},{1.1469f,46.8434f,38.6442f},{1.4441f,46.2843f,38.6090f},{1.5886f,45.7440f,38.8684f},{1.6112f,45.1683f,39.0223f},{1.6847f,44.6690f,39.0885f},{1.9180f,44.1793f,39.5014f},{2.2997f,43.7864f,39.4162f},{2.2580f,43.1834f,39.6131f},{2.4698f,42.6758f,39.7663f},{2.8320f,42.2507f,39.6201f}}},
    {false,4.4584f,{{0.8693f,45.8820f,39.2518f},{0.7772f,45.4487f,39.3889f},{0.8276f,45.0535f,39.5025f},{1.0294f,44.6660f,39.6119f},{1.1535f,44.2506f,39.7291f},{1.2874f,43.8363f,39.8310f},{1.1709f,43.5168f,39.9540f},{0.7194f,43.4287f,40.0576f},{0.5345f,43.1659f,40.2492f},{0.2265f,43.0121f,40.2392f},{0.3247f,42.5238f,40.1390f}}},
    {false,4.9176f,{{-3.5316f,45.2525f,36.3707f},{-3.4649f,44.8897f,36.8344f},{-3.4558f,44.4941f,36.9872f},{-3.6516f,44.0648f,36.8747f},{-3.9556f,43.7288f,37.1221f},{-4.2772f,43.4231f,37.2658f},{-4.2170f,42.9265f,37.2014f},{-4.3048f,42.5176f,37.2147f},{-4.5871f,42.1469f,37.3788f},{-4.7260f,41.6813f,37.5266f},{-4.6800f,41.2069f,37.6305f}}},
    {false,6.0106f,{{-6.6495f,46.3473f,33.9062f},{-6.5298f,45.9832f,34.3487f},{-6.1949f,45.5539f,34.6303f},{-5.8803f,45.0707f,34.8141f},{-5.6546f,44.5185f,34.9245f},{-5.4561f,43.9451f,34.8425f},{-5.4011f,43.4329f,34.5750f},{-5.4683f,42.9792f,34.1840f},{-5.6818f,42.5311f,33.8760f},{-5.8876f,42.0633f,33.6067f},{-5.9891f,41.4645f,33.4199f}}},
    {false,4.0254f,{{-6.7021f,44.3045f,30.8955f},{-6.8821f,43.9327f,30.9086f},{-6.9129f,43.5341f,31.0199f},{-6.9772f,43.2850f,31.2680f},{-7.1279f,43.1610f,31.5774f},{-6.8732f,42.9064f,31.7096f},{-6.5859f,42.6458f,31.6568f},{-6.4427f,42.2676f,31.7431f},{-6.5609f,41.9293f,31.6973f},{-6.5544f,41.7046f,31.8242f},{-6.3646f,41.5698f,32.3208f}}},
    {false,7.2060f,{{-4.3802f,45.5927f,27.3921f},{-4.9633f,45.9203f,27.6668f},{-5.5683f,46.2863f,27.8347f},{-5.9322f,45.8244f,27.8305f},{-6.1703f,45.2031f,27.5320f},{-6.1169f,44.6759f,27.9450f},{-6.4131f,44.3563f,28.4506f},{-6.9735f,43.9609f,28.7450f},{-7.4878f,43.4450f,28.9308f},{-8.0479f,43.3165f,29.2347f},{-8.7929f,43.2807f,29.2979f}}},
    {false,11.1794f,{{-5.7997f,46.1617f,24.5864f},{-6.0054f,45.3921f,24.6800f},{-4.9898f,45.1477f,25.0404f},{-4.0441f,44.7058f,25.1920f},{-4.1416f,44.4862f,25.2651f},{-4.9493f,43.9052f,25.1410f},{-5.6758f,43.1867f,25.0470f},{-6.4743f,42.7303f,24.6206f},{-6.7985f,42.1345f,24.8287f},{-7.6008f,41.6959f,24.8863f},{-8.5792f,41.1645f,24.9650f}}},
    {false,7.0900f,{{2.7267f,46.4206f,35.6609f},{2.2182f,46.0551f,35.4305f},{1.9335f,45.3500f,35.3325f},{2.1919f,44.9611f,35.0396f},{2.3602f,44.5031f,34.9296f},{2.0928f,43.8797f,35.1112f},{1.8931f,43.3836f,35.4758f},{2.5061f,43.2370f,35.8690f},{3.0773f,42.9636f,36.0092f},{3.4066f,42.4783f,35.8702f},{3.2125f,41.9377f,36.1803f}}},
    {false,3.4206f,{{3.6690f,45.3624f,32.6265f},{3.9744f,45.2110f,32.5469f},{4.1563f,44.9961f,32.3518f},{4.3340f,44.7416f,32.2852f},{4.5552f,44.4725f,32.3180f},{4.8423f,44.2462f,32.3093f},{4.8330f,43.9576f,32.3749f},{4.7816f,43.6354f,32.5396f},{4.7752f,43.4122f,32.7589f},{4.9723f,43.3430f,33.0499f},{5.1336f,43.2104f,33.3208f}}},
    {false,11.0234f,{{1.6273f,45.3427f,29.1674f},{1.8587f,45.2215f,30.2386f},{2.2026f,45.0603f,31.2732f},{2.2177f,44.9948f,32.3148f},{2.3703f,45.2608f,32.3860f},{2.5821f,45.2972f,31.5171f},{2.9714f,44.4023f,31.0323f},{3.9447f,43.7945f,30.8396f},{4.0872f,43.4370f,29.9184f},{4.7078f,42.6792f,29.6287f},{4.9666f,41.6851f,29.6607f}}},
    {false,8.4119f,{{0.6538f,45.4411f,25.3798f},{0.8387f,44.8134f,25.9317f},{0.9952f,44.1930f,26.4780f},{0.8233f,43.7781f,26.9756f},{1.3793f,43.2160f,27.0644f},{1.5615f,42.7297f,26.4897f},{1.9019f,42.4168f,26.0036f},{2.0102f,42.0107f,25.2795f},{2.4942f,41.8504f,24.5977f},{2.4199f,41.6043f,23.8703f},{2.3858f,41.2919f,23.1346f}}}
};
inline void filament(P a,P b,float width,float alpha){
    if(width<.001f || alpha<.014f)return;
    auto& drop=packet.pool[count++];
    drop.centerRadius={a.x,a.y,a.z,-width};
    drop.surface={b.x,b.y,b.z,alpha};
    if(count==1536u)Push();
}
inline void Drain(float t){
    if(t<.018f || t>=5.08f)return;
    for(unsigned i=0;i<std::size(channels);++i){
        const auto& path=channels[i];
        auto& rig=path.lower?mandible:crown;
        if(!rig.end || std::abs(t-rig.current.t)>.01f)continue;
        const unsigned k=908433u+i*10907u;
        const float key=bit(k+4);
        const float begin=.017f+.167f*bit(k+3);
        const float dry=1.39f+1.04f*key+(path.lower?.68f:.137f);
        const float rush=std::clamp(path.length*(.067f+.014f*key),.23f,.68f);
        const float radius=(path.lower?.076f:.055f)+.103f*bit(k+9);
        const float phase=bit(k+5)*XM_2PI;
        const float life=1.21f+.39f*key;
        const float fadeOut=1.f-fade(t,4.16f,5.06f);
        if(t<=begin || t>=dry+rush+life || fadeOut<.001f)continue;
        const auto skin=XMLoadFloat4x4(&rig.current.mat);
        auto world=[](const P& p,FXMMATRIX m){
            return XMVector4Transform(XMVectorSetW(XMLoadFloat3(&p),1.f),m);
        };
        auto volume=[&](float born){
            const float w=fade(born,begin,begin+.19f)*(1.f-fade(born,dry-.87f,dry));
            const float ripple=.789f+.125f*std::sin(phase+born*13.86f)+.086f*std::sin(phase*7.f+born*26.9f);
            return w*ripple*fadeOut;
        };
        // A wet front reaches successive notches before spilling over the lip.
        P last;XMStoreFloat3(&last,world(path.sample[0],skin));
        for(int j=1;j<=10;++j){
            const float u=.10f*j;
            P pos;XMStoreFloat3(&pos,world(path.sample[j],skin));
            const float flowing=volume(t-rush*(u-.05f))*fade(pos.y,-.23f,.55f);
            const float wide=radius*(.33f+.69f*flowing)*(.76f+.24f*u);
            filament(last,pos,wide,flowing*(.31f+.49f*u));
            last=pos;
        }
        // Trace the falling sheet back to where the jaw or carapace WAS at
        // release. Evaluate against time rather than tying simulation to FPS.
        const float earliest=rig.stamps[rig.begin].t;
        const float breakup=(path.lower?.311f:.21f)+.188f*bit(k+10);
        const auto mouth=world(path.sample[10],skin);
        // Extension breaks an accelerating jet well before its lifetime
        // expires. Do not stretch one translucent line across the entire head.
        const float freeLength=(path.lower?2.58f:1.42f)*(.73f+.57f*key+.13f*std::sin(phase+t*8.61f));
        const float sign=path.sample[10].x<0.f?-1.f:1.f;
        auto falling=[&](float age,P& at){
            const float born=t-age,step=std::min(.083f,born-earliest);
            const float flow=volume(born-rush);
            if(flow<=.003f || step<.010f)return 0.f;
            const auto m=rig.at(born);
            const auto tap=world(path.sample[10],m);
            if(XMVectorGetY(tap)<-.231f)return 0.f;
            const auto prev=world(path.sample[10],rig.at(born-step));
            const auto v=XMVectorClamp((tap-prev)*(1.f/step),XMVectorSet(-24,-16,-24,0),XMVectorSet(24,49,24,0));
            const float ripple=std::sin(phase+9.737f*born);
            const auto axis=XMVector3Normalize(m.r[0]),fore=XMVector3Normalize(m.r[2]);
            const float drift=.418f*(1.f-std::exp(-2.39f*age));
            const auto strand=tap+v*drift+axis*(sign*(.85f+.318f*ripple)*age)
                +fore*((path.lower?.539f:.891f)*age)
                +XMVectorSet(.31f*age*age,-age*(3.19f+key+.243f*ripple+4.905f*age),-age*(.361f+.54f*age),0);
            XMStoreFloat3(&at,strand);
            return flow*fade(at.y,-.21f,.45f);
        };
        float prior=falling(0,last);
        for(int j=1;j<=41;++j){
            const float age=float(j)*.013f;
            if(age>breakup || age>t-begin-rush)break;
            P at{};const float current=falling(age,at);
            const auto delta=XMVectorSetW(XMLoadFloat3(&at),1.f)-mouth;
            const float extension=XMVectorGetX(XMVector3Length(delta));
            if(extension>freeLength)break;
            const float frag=(1.f-fade(age,breakup*.41f,breakup))*(1.f-fade(extension,freeLength*.41f,freeLength));
            const float stream=std::min(current,prior)*frag;
            if(stream>.008f){
                const float breadth=radius*(.43f+.72f*stream)*(.391f+.71f*frag);
                filament(last,at,breadth,.95f*stream);
            }
            prior=current;last=at;
        }
        const float rate=49.f+key*16.f;
        const int first=std::max(0,int((t-life)*rate)),end=int(t*rate);
        for(int j=first;j<=end;++j){
            const unsigned id=k+1309u*j;
            const float seed=bit(id+3),age=t-(j+.9f*seed)/rate;
            if(age<.19f*breakup || age>=life)continue;
            P at{};const float flow=falling(age,at);
            if(flow<.04f)continue;
            const float mist=fade(age,breakup*.2f,breakup*.91f);
            const float width=age*(.53f+age*(.36f+1.29f*seed));
            at.x+=(bit(id)-.51f)*width;
            at.z+=(bit(id+6)-.49f)*width;
            at.y-=width*(.63f+bit(id+4));
            const float bright=flow*mist*(1.f-fade(age,life*.38f,life));
            bubble(at,radius*(.11f+.543f*seed),bright*(.76f+.22f*key),seed,-3.f,1.41f+2.15f*key);
            if(seed>.57f && age<.78f){
                const float scale=radius*(.37f+1.11f*bit(id+2));
                bubble(at,scale,bright*(1.f-fade(age,.26f,.78f))*.612f,seed,-4.f,1.74f+.77f*key);
            }
        }
    }
}
