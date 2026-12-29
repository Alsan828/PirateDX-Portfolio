#pragma once
#include "gameplay/scenes/pirate_gullhook_habitat.h"

namespace PirateGullhook
{
// The deck gate faces the first pair of timbers. One continuous walkable
// surface bridges the tiny visual gaps between individual worn planks.
inline constexpr float PierX = 2.1f, PierOuter = -70.2f, PierInner = -59.8f;
inline XMFLOAT3 PierPoint(float t)
{
    return {PierX,1.03f-.63f*t,PierOuter+(PierInner-PierOuter)*t};
}
inline void AddCovePier(CpuMesh& mesh)
{
    const XMFLOAT3 timber{.245f,.136f,.068f}, faded{.43f,.316f,.197f};
    const auto plank=[&](XMFLOAT3 p,XMFLOAT3 half,XMFLOAT3 color,float tilt=0.f) {
        EditorPrimitive b{};
        b.position=p; b.half=half; b.color=color; b.rotation={tilt,0,0};
        b.blocksActors=b.collisionEnabled=b.blocksShots=false;
        AddEditorBox(mesh,b);
    };
    for(int i=0;i<40;++i)
    {
        auto top=PierPoint((float(i)+.5f)/40.f);
        const float wear=.46f+.3f*std::sin(5.2f*i)+.19f*std::cos(i*1.6f);
        plank({top.x,top.y-.038f,top.z},{.56f+.018f*std::sin(float(i)),.038f,.126f},
              LerpColor(timber,faded,wear),.0605f);
    }
    for(float side : {-1.f,1.f})
    {
        const auto mid=PierPoint(.5f);
        plank({mid.x+side*.38f,mid.y-.14f,mid.z},{.078f,.087f,5.21f},timber,.0605f);
        for(int i=0;i<=5;++i)
        {
            const auto p=PierPoint(float(i)/5.f);
            const float x=p.x+side*.585f;
            const float cap=p.y+(i==0?.05f:.46f+.04f*std::sin(x*4.f+i));
            plank({x,cap-1.13f,p.z},{.082f,1.13f,.083f},timber);
            if(i!=0) for(int wrap=0;wrap<3;++wrap)
                plank({x,cap-.09f-.035f*wrap,p.z},{.091f,.015f,.092f},faded);
        }
    }
    const auto a=PierPoint(0.f), b=PierPoint(1.f);
    const XMFLOAT3 l0{a.x-.55f,a.y,a.z}, r0{a.x+.55f,a.y,a.z};
    const XMFLOAT3 l1{b.x-.55f,b.y,b.z}, r1{b.x+.55f,b.y,b.z};
    mesh.terrainTriangles.push_back({l0,l1,r1});
    mesh.terrainTriangles.push_back({l0,r1,r0});
}

inline CpuMesh RelicMesh()
{
    CpuMesh m;
    for(int i=0;i<8;++i)
    {
        const float a=i*XM_PIDIV4,b=(i+1)*XM_PIDIV4;
        XMFLOAT3 left{.224f*std::cos(a),1.85f,.224f*std::sin(a)},right{.224f*std::cos(b),1.85f,.224f*std::sin(b)};
        AddTriangle(m,{0,2.26f,0},left,right,i%2?XMFLOAT3{4.f,2.1f,.24f}:XMFLOAT3{5.f,4.f,1.7f});
        AddTriangle(m,{0,1.44f,0},right,left,i%2?XMFLOAT3{2.1f,.8f,.03f}:XMFLOAT3{3.8f,1.258f,.149f});
    }
    return m;
}

// A broken solar halo and the stone face of its guardian read from the
// approach. The relic is a separate gameplay object at the open centre.
inline CpuMesh Shrine(const Island& island)
{
    CpuMesh m;
    m.vertices.reserve(28000);
    m.indices.reserve(46000);
    AddCovePier(m);
    // The ground material now draws the staggered trail directly on the
    // bank. No raised footprints intersect the inspecting hand.
    const XMFLOAT3 stone{.534f,.446f,.311f}, shadow{.196f,.168f,.111f}, seam{.045f,.060f,.022f};
    const XMFLOAT3 gold{.898f,.51f,.093f}, oxide{.072f,.31f,.228f};
    const auto block = [&](XMFLOAT3 p, XMFLOAT3 half, XMFLOAT3 color, float roll=0.f,float yaw=0.f)
    {
        EditorPrimitive b{};
        b.position=p; b.half=half; b.color=color; b.rotation={0.f,yaw,roll};
        b.blocksActors=b.collisionEnabled=b.blocksShots=false;
        // Chamfer the temple blocks. A broken course varies in depth, with
        // lighter inclined faces on the upper, exposed weathering line.
        if (std::min({half.x,half.y,half.z}) < .30f) { AddEditorBox(m,b); return; }
        constexpr float corner[8][2]={{-.72f,-1.f},{.74f,-1.f},{1.f,-.63f},{1.f,.68f},
            {.73f,1.f},{-.65f,1.f},{-1.f,.74f},{-1.f,-.64f}};
        const auto v=[&](int i,float y,float r){
            return TransformPrimitivePoint({corner[i][0]*r,y,corner[i][1]*r},b);
        };
        for(int i=0;i<8;++i)
        {
            int j=(i+1)%8;
            const float weather=.5f+.5f*Field(p.x+.63f*i,p.y+.27f*p.z);
            const XMFLOAT3 face=LerpColor(color,shadow,.29f*weather);
            AddQuad(m,v(i,-1.f,.93f),v(j,-1.f,.93f),v(j,.81f,1.f),v(i,.81f,1.f),face);
            const auto top=LerpColor(face,{.264f,.402f,.079f},Ramp(.46f,.79f,weather)*.76f);
            AddQuad(m,v(i,.81f,1.f),v(j,.81f,1.f),v(j,1.f,.86f),v(i,1.f,.86f),LerpColor(top,{.94f,.75f,.44f},.16f));
            AddTriangle(m,TransformPrimitivePoint({0.f,1.f,0.f},b),v(i,1.f,.86f),v(j,1.f,.86f),top);
            AddTriangle(m,TransformPrimitivePoint({0.f,-1.f,0.f},b),v(j,-1.f,.93f),v(i,-1.f,.93f),shadow);
        }
    };
    const auto pillar = [&](float x,float z,int count)
    {
        const float y=IslandLocalHeightAt(island,x,z);
        AddBox(m,{x,y+.16f,z},{1.24f,.44f,1.23f},shadow);
        m.collisionBoxes.push_back({{x,y+.45f+.5f*count,z},{.78f,.5f*count,.78f},true,true,false});
        for (int j=0;j<count;++j)
        {
            const float yaw=.076f*std::sin(x+float(j)*2.f);
            const float w=.86f-.023f*j;
            const float cy=y+1.06f+j;
            block({x,cy,z},{w,.5f,w},LerpColor(shadow,stone,.48f+.22f*std::cos(z+j)),0.f,yaw);
            block({x,cy,z-w-.02f},{.069f,.43f,.06f},j%4==2?gold:oxide);
            if (j==0 || j==count-1)
                block({x,cy+.36f,z},{w+.15f,.12f,w+.15f},stone,0.f,yaw);
        }
    };
    for(float side : {-1.f,1.f})
    {
        pillar(side*5.9f,30.5f,7);
        pillar(side*7.4f,42.f,side>0.f?4:6);
        pillar(side*8.5f,49.f,side>0.f?8:3);
        pillar(side*5.7f,24.f,side>0.f?2:4);
    }
    const float lintel = IslandLocalHeightAt(island,0.f,30.5f)+7.99f;
    block({0.f,lintel,30.5f},{7.52f,.56f,1.02f},stone);
    block({0.f,lintel-.38f,29.46f},{7.34f,.07f,.053f},gold);
    block({0.f,lintel,29.23f},{.82f,.82f,.26f},shadow,XM_PIDIV4);
    block({0.f,lintel,28.93f},{.45f,.45f,.09f},gold,XM_PIDIV4);
    block({0.f,lintel,28.82f},{.31f,.31f,.06f},oxide,XM_PIDIV4);
    const float h=IslandLocalHeightAt(island,0.f,55.f);
    m.collisionBoxes.push_back({{0.f,h+3.f,55.f},{4.9f,3.64f,3.14f},true,true,false});
    for(int course=0;course<5;++course)
    {
        const float cy=h+.11f+course*1.32f;
        for(int col=-1;col<=1;++col)
            block({3.2f*col,cy,55.f},{1.62f,.68f,3.07f+.067f*std::cos(float(col+course))},
                  LerpColor(stone,shadow,.37f+.20f*std::sin(col*4.7f+course)));
        block({0.f,cy,51.75f},{.12f,.62f,.13f},gold);
        for(float side:{-1.f,1.f})
            block({side*1.27f,cy,51.73f},{.086f,1.14f,.10f},oxide,.99f*side);
    }
    const float ground=IslandLocalHeightAt(island,0.f,43.f);
    const XMFLOAT3 amber{2.6f,1.326f,.139f};
    const bool useRing=GullhookArt::Has(GullhookArt::Ring);
    for(int i=0;i<24;++i)
    {
        const float a=XM_2PI*i/24.f, c=std::cos(a), s=std::sin(a);
        if(!useRing){
        block({.755f*c,ground+1.85f+.755f*s,43.33f},{.067f,.107f,.07f},amber,a);
        block({.867f*c,ground+1.85f+.867f*s,43.38f},{.055f,.126f,.11f},i%3==0?gold:oxide,a);
        if(i%3==0)block({1.008f*c,ground+1.85f+1.008f*s,43.34f},{.117f,.034f,.045f},amber,a);
        }
        block({1.53f*c,ground+.042f,43.f+1.53f*s},{.076f,.053f,.195f},i%3==0?amber:stone,0.f,-a);
    }
    if(useRing){
        block({0,ground+.16f,43.33f},{1.11f,.22f,.54f},stone);
        block({0,ground+.41f,43.33f},{.92f,.068f,.42f},gold);
    }else for(float side:{-1.f,1.f})
    {
        block({side*.68f,ground+.58f,43.34f},{.138f,.81f,.162f},stone,-.10f*side);
        block({side*.68f,ground+.71f,43.17f},{.035f,.58f,.034f},gold,-.10f*side);
    }
    block({0.f,h+6.18f,55.f},{6.f,.59f,3.69f},stone);
    block({0.f,h+8.5f,55.f},{3.61f,1.86f,2.64f},seam);
    if(!GullhookArt::Has(GullhookArt::Guardian)){
    block({0.f,h+14.f,55.f},{4.4f,4.58f,3.66f},stone);
    block({0.f,h+17.46f,55.f},{4.88f,.85f,4.02f},shadow);
    block({0.f,h+17.83f,55.f},{4.94f,.14f,4.1f},gold);
    block({0.f,h+13.36f,50.71f},{.85f,2.09f,.87f},stone);
    block({0.f,h+10.77f,51.3f},{1.91f,.18f,.2f},shadow);
    for(float s : {-1.f,1.f})
    {
        block({s*2.3f,h+14.2f,51.11f},{1.54f,.62f,.32f},seam,.1f*s);
        block({s*2.3f,h+14.1f,50.77f},{.89f,.145f,.09f},oxide,.1f*s);
        block({s*2.35f,h+15.3f,50.8f},{1.95f,.44f,.75f},shadow,.20f*s);
        block({s*3.02f,h+12.13f,51.18f},{.93f,.54f,.42f},stone,.73f*s);
        block({s*4.63f,h+12.64f,54.6f},{.68f,2.2f,1.15f},gold,.14f*s);
    }
    }
    for(float s : {-1.f,1.f}){
        block({s*6.69f,h+4.1f,55.f},{2.2f,5.02f,2.37f},stone,-s*.35f);
    }
    // The missing voussoirs and the two fallen fragments are asymmetric.
    for(int i=0;i<36;++i)
    {
        if (i==3 || i==4 || i==10 || i==22 || i==32) continue;
        const float a=i*XM_2PI/36.f, c=std::cos(a), s=std::sin(a);
        block({10.f*c,h+15.f+10.f*s,58.42f},{1.05f,.85f,1.47f},i%4==1?shadow:stone,a);
        block({10.f*c,h+15.f+10.f*s,56.87f},{.16f,.81f,.099f},i%3==0?oxide:gold,a);
        if ((i%3)==0)
            block({11.67f*c,h+15.f+11.67f*s,58.42f},{.99f,.34f,.75f},gold,a);
    }
    for(int i=0;i<16;++i)
    {
        const float a=i*XM_2PI/16.f;
        const float x=2.56f*std::cos(a), z=43.f+2.56f*std::sin(a);
        block({x,IslandLocalHeightAt(island,x,z)-.075f,z},{.29f,.135f,.48f},i%4==0?gold:shadow,0.f,-a);
    }
    // Broken flights of stone trace the uphill path. Shallow paving follows
    // the grade so that the visual threshold agrees with the walkable plane.
    uint32_t seed=0x4d6f7373u;
    const auto randf=[&](float a,float b){return RandomRange(seed,a,b);};
    for(int i=0;i<24;++i){
        const float z=12.f+1.18f*i;
        for(int j=-1;j<=1;++j){
            if(randf(0,1)<.20f)continue;
            const float x=1.35f*j+.48f*std::sin(.14f*z),zz=z+randf(-.1f,.1f);
            EditorPrimitive p{};
            const float y=IslandLocalHeightAt(island,x,zz);
            p.position={x,y-.127f,zz};
            p.rotation={-std::atan(IslandLocalHeightAt(island,x,zz+.5f)-
                                  IslandLocalHeightAt(island,x,zz-.5f)),randf(-.1f,.1f),0};
            p.color=LerpColor(stone,shadow,randf(.07f,.52f));
            p.half={randf(.54f,.67f),.154f,randf(.35f,.54f)};
            p.blocksActors=p.collisionEnabled=p.blocksShots=false;
            AddEditorBox(m,p);
        }
    }
    // Trailing vines follow the face of the lintel and the broken piers.
    const auto vine=[&](float x,float y,float z,float length){
        XMFLOAT3 start{x,y,z};
        for(int i=0;i<12;++i){
            const float t=(i+1)/12.f;
            const XMFLOAT3 end{x+.087f*std::sin(6.f*t+x),y-length*t,z-.066f*t};
            const float w=.036f*(1.1f-t);
            AddQuad(m,start,{start.x+w,start.y,start.z},{end.x+w,end.y,end.z},end,seam);
            const float dx=randf(.11f,.24f)*(i%2?1.f:-1.f);
            const XMFLOAT3 tip{end.x+dx,end.y-.22f,end.z-.081f};
            const XMFLOAT3 edge{end.x+dx*.88f,end.y-.026f,end.z-.05f};
            const XMFLOAT3 mid{end.x+dx*.14f,end.y-.168f,end.z-.103f};
            const auto green=LerpColor({.08f,.17f,.033f},{.35f,.54f,.11f},randf(.1f,.8f));
            AddQuad(m,end,edge,tip,mid,green);
            start=end;
        }
    };
    for(float sign:{-1.f,1.f}){
        for(int i=0;i<11;++i)
            vine(sign*randf(3.64f,6.92f),lintel+.42f,29.35f,randf(.8f,4.63f));
        for(int i=0;i<5;++i)
            vine(sign*randf(6.9f,7.94f),IslandLocalHeightAt(island,sign*7.4f,42.f)+(sign>0?4.95f:6.95f),41.14f,randf(.75f,3.5f));
    }
    // A pair of open-sided salvaged sails flank the clearing. The guy lines
    // and poles sit outside the guard positions and the west return trail.
    const XMFLOAT3 rope{.48f,.316f,.12f},wood{.244f,.119f,.038f};
    const XMFLOAT3 canvas{.936f,.694f,.392f}, madder{.714f,.124f,.046f};
    for(float side:{-1.f,1.f}){
        const float x=side*9.36f,z=side>0?3.35f:2.13f;
        const float y=IslandLocalHeightAt(island,x,z);
        const float peak=side>0?3.8f:3.25f;
        for(float dir:{-1.f,1.f}){
            const float zz=z+dir*2.4f;
            block({x,y+peak*.5f,zz},{.073f,peak*.5f+.33f,.073f},wood);
            for(float s:{-1.f,1.f}){
                block({x+s*2.31f,y+.61f,zz},{.064f,1.1f,.064f},wood,-.065f*s);
                for(int j=0;j<3;++j)
                    block({x+s*2.24f,y+1.44f+.04f*j,zz},{.085f,.016f,.085f},rope);
            }
        }
        block({x,y+peak-.07f,z},{.08f,.08f,2.57f},wood);
        for(float s:{-1.f,1.f}){
            const auto sail=[&](int i,int j){
                const float u=i/7.f,v=j/12.f;
                const float sag=std::sin(u*XM_PI)*(.28f+.23f*std::sin(v*XM_PI));
                return XMFLOAT3{x+s*u*2.31f,y+peak+(1.56f-peak)*u-sag-.08f*std::sin(v*XM_PI),
                                 z+4.8f*(v-.5f)};
            };
            for(int j=0;j<12;++j)for(int i=0;i<7;++i){
                const bool trim=i==6 || j==1 || j==10;
                const auto c=LerpColor(trim?madder:canvas,wood,randf(.015f,.12f)+.16f*i/7);
                AddQuad(m,sail(i,j),sail(i+1,j),sail(i+1,j+1),sail(i,j+1),c);
            }
            for(int j=0;j<12;++j){
                auto a=sail(7,j),b=sail(7,j+1);
                AddTriangle(m,a,b,{a.x,a.y-randf(.115f,.29f),a.z+.2f},j%3==0?canvas:madder);
            }
        }
        const float postX=side*6.36f,postZ=-7.04f;
        block({postX,y+2.04f,postZ},{.061f,2.48f,.061f},wood,.033f*side);
        const auto flag=[&](int i,int j){
            const float u=i/11.f;
            return XMFLOAT3{postX-side*.06f+.36f*std::sin(6.f*u)*u,y+4.34f-.085f*u-j*.22f,
                             postZ-(2.f-(j==2?.61f:0.f))*u};
        };
        for(int i=0;i<11;++i)for(int j=0;j<4;++j)
            AddQuad(m,flag(i,j),flag(i+1,j),flag(i+1,j+1),flag(i,j+1),i==2?canvas:madder);
    }
    for(auto& v:m.vertices)v.flags.x=-74.f;
    return m;
}

// A bent, segmented trunk with two tiers of split, bowed fronds. Each
// leaflet has its own pointed silhouette instead of a rectangular card.
inline CpuMesh WindPalm(float bend)
{
    CpuMesh m;
    auto trunk = [bend](float t,float a) {
        const float r=(.148f-.075f*t)*(1.f+.06f*std::sin(t*21.f));
        return XMFLOAT3{bend*t*t + r*std::cos(a),3.82f*t,r*std::sin(a)};
    };
    m.collisionBoxes.push_back({{.04f,1.35f,0},{.146f,1.35f,.14f},true,true,false});
    for(int j=0;j<14;++j)
    {
        float t=j/14.f,u=(j+1)/14.f;
        for(int i=0;i<7;++i)
        {
            const float a=XM_2PI*i/7.f,b=XM_2PI*(i+1)/7.f;
            const XMFLOAT3 bark=LerpColor({.26f,.16f,.085f},{.51f,.36f,.198f},.46f+.34f*std::sin(j*2.3f+i*.6f));
            AddQuad(m,trunk(t,a),trunk(t,b),trunk(u,b),trunk(u,a),bark);
        }
    }
    for(int j=0;j<13;++j)
    {
        const float a=2.4f*j, c=std::cos(a),s=std::sin(a);
        const float lift=1.12f+.51f*std::cos(j*1.4f)+.073f*j;
        const float span=2.27f-.050f*j+.21f*std::sin(a*1.9f);
        const float fall=2.23f-.069f*j;
        const auto leaf=[&](float t,float w,float droop)
        {
            return XMFLOAT3{bend+span*c*t-s*w,3.8f+lift*t-fall*t*t-droop,span*s*t+c*w};
        };
        const XMFLOAT3 tint=LerpColor({.042f,.18f,.021f},{.578f,.726f,.134f},j/14.f);
        for(int k=0;k<11;++k)
        {
            float t=k/11.f,u=(k+1)/11.f;
            const float w=.324f*std::sin(.22f+2.81f*t);
            for(float side:{-1.f,1.f})
            {
                const float reach=w*side*(.93f+.15f*std::cos(a+2.2f*k+side));
                const XMFLOAT3 p=leaf(t,0,0), q=leaf(u,0,0);
                const XMFLOAT3 o=leaf(t+.09f,reach,w*.61f), tip=leaf(u+.081f,reach*.93f,w*.74f);
                const auto green=LerpColor(tint,{.63f,.70f,.206f},t*.18f+.06f*side+.05f*std::sin(3.f*k+a));
                AddQuad(m,p,q,tip,o,green);
            }
        }
    }
    return m;
}
inline void Build(const Island& island,WorldIslandInstance& instance)
{
    const auto leaning=CreateRenderMesh(WindPalm(.49f));
    const auto straight=CreateRenderMesh(WindPalm(.16f));
    // Curved, folded leaves: two shared understory meshes with a broad
    // profile under backlighting, independent of catalog shaders.
    const auto rosette=[](float spread) {
        CpuMesh leaves;
        for(int i=0;i<19;++i){
            const float a=i*2.39996f,cs=std::cos(a),sn=std::sin(a);
            const float outer=(i+.5f)/19.f;
            const float r=(.18f+.86f*outer)*spread*(1.f+.19f*std::cos(2.7f*i));
            const float high=(1.22f-.5f*outer)/spread+.12f*std::sin(i*3.31f);
            const auto color=LerpColor({.037f,.129f,.041f},{.29f,.55f,.085f},.44f+.31f*sn-.12f*outer);
            const auto v=[&](float t,float side){
                const float w=side*(.03f+.134f*std::sin(XM_PI*t))*spread;
                const float y=high*t*(1.95f-(.85f+.64f*outer)*t)-std::abs(w)*.33f;
                return XMFLOAT3{r*cs*t-sn*w,y,r*sn*t+cs*w};
            };
            for(int j=0;j<4;++j)for(float sign:{-1.f,1.f}){
                const float t=j*.25f,u=t+.25f;
                const auto c=LerpColor(color,{.58f,.69f,.14f},t*(sign<0?.18f:.32f));
                AddQuad(leaves,v(t,0),v(u,0),v(u,sign),v(t,sign),c);
            }
        }
        return CreateRenderMesh(leaves);
    };
    const auto fern=rosette(1.12f),lily=rosette(.76f);
    uint32_t rng=island.seed ^ 0x3AD91581u;
    const auto random=[&](float a,float b){return RandomRange(rng,a,b);};
    const auto prop=[&](const char* id,float x,float z,float scale,float yaw,float sink)
    {
        for(size_t n=0;n<kIslandCatalogDefinitions.size();++n)
        {
            if(std::strcmp(kIslandCatalogDefinitions[n].id,id)!=0)continue;
            const auto& mesh=std::strcmp(id,"H3")==0 ? (x*z>0.f?leaning:straight) :
                std::strcmp(id,"H7")==0 ? lily :
                (std::strcmp(id,"C7")==0 || std::strcmp(id,"H6")==0) ? fern : g_islandCatalogMeshes[n];
            if (!mesh.vertexBuffer) return;
            Object o;
            o.mesh=PirateRender::CopyOriginalRenderMeshProductCpu(mesh);
            const float y=IslandLocalHeightAt(island,x,z)-mesh.localBoundsMinY*scale-sink;
            o.position={island.position.x+x,y,island.position.z+z};
            o.scale={scale,scale,scale};
            o.rotation.y=yaw;
            if(id[0]=='H' || id[0]=='C')
            {
                o.foliageSurface=o.windResponsive=true;
                o.foliageWindPhase=random(0.f,XM_2PI);
            }
            if(y<0.f && (id[0]=='A'||id[0]=='G')) o.excludeFromWaterReflection=true;
            instance.objects.push_back(std::move(o));
            return;
        }
    };
    Object guardian;
    guardian.mesh=CreateRenderMesh(Shrine(island));
    guardian.position=island.position;
    instance.objects.push_back(std::move(guardian));
    GullhookArt::Prop(instance,GullhookArt::Guardian,island.position,IslandLocalHeightAt(island,0,55)+9.46f,55.f,10.55f);
    GullhookArt::Prop(instance,GullhookArt::Ring,island.position,IslandLocalHeightAt(island,0,43)+1.85f,43.33f,2.54602f);
    Object fringe;
    fringe.mesh=CreateRenderMesh(Habitat(island));
    fringe.position=island.position;
    fringe.excludeFromWaterReflection=true;
    fringe.directionalShadowDisabled=true;
    instance.objects.push_back(std::move(fringe));

    // West wreck, abandoned landing, and the only intact camp in the saddle.
    prop("F1",-31.f,-64.f,1.52f,1.14f,.94f);
    prop("F2",-23.f,-58.f,.9f,.7f,.42f);
    prop("D3",-14.f,-64.f,2.25f,.14f,1.69f);
    prop("D2",-11.8f,-59.3f,1.36f,.31f,.15f);
    prop("F4",14.f,-59.f,3.4f,-.97f,.14f);
    prop("E6",15.f,4.f,1.27f,-.54f,.49f);
    prop("F3",8.6f,-6.f,1.52f,.5f,.21f);
    prop("F5",7.f,1.f,.90f,.71f,.026f);
    prop("F7",-9.4f,-2.1f,1.15f,.31f,.09f);
    prop("F8",-8.1f,-2.8f,.76f,.24f,.07f);
    prop("F8",-9.2f,-3.6f,.84f,.34f,.08f);
    prop("F8",9.4f,-2.2f,.77f,.71f,.12f);
    prop("D6",10.4f,-5.4f,3.5f,-.21f,.21f);
    prop("D6",-9.6f,-5.6f,3.9f,.25f,.24f);
    prop("A4",-9.f,48.6f,1.23f,.71f,.92f);
    prop("A1",11.1f,38.6f,1.1f,1.91f,1.31f);
    // Stacks on the exposed eastern headland and eroded shore pockets.
    for(int i=0;i<28;++i)
    {
        const float a=-.84f+i*.151f+random(-.042f,.042f);
        const float coast=SampleIslandCoastAtAngle(island,a).waterlineRadius;
        const float r=coast*random(.88f,1.061f);
        const float k=random(.71f,1.35f)*(a<.70f?1.84f:1.f);
        prop(i%3==0?"A2":i%3==1?"A1":"A3",r*std::cos(a),r*std::sin(a),k,random(0.f,XM_2PI),.95f*k);
    }



    prop("A4",35.f,-61.f,1.83f,1.32f,1.67f);
    prop("A3",47.f,-66.f,1.55f,.93f,1.21f);
    prop("A2",-43.f,-66.f,1.43f,.14f,1.3f);

    // Keep a broad sight line from the ship to the altar. Secondary trail
    // rejoins the beach on the port side, clear of all solid trunks.
    const auto clear=[&](float x,float z)
    {
        return std::abs(x)<7.f || std::abs(x-ReturnPathX(z))<4.3f ||
            (z>21.f && std::abs(x)<12.f) || (std::abs(z)<12.f && std::abs(x)<19.f);
    };
    for(int i=0;i<136;++i)
    {
        const float x=random(-65.f,66.f),z=random(-54.f,64.f);
        if(clear(x,z) || IslandCoastSignedDistance(island,x,z)>-10.f ||
            IslandTerrainSlopeDegreesAt(island,x,z)>27.f) continue;
        prop("H3",x,z,random(1.28f,2.56f),random(0.f,XM_2PI),.36f);
        const float bx=x+random(-2.2f,2.2f), bz=z+random(-2.2f,2.2f);
        prop(i%3?"H7":"H6",bx,bz,random(1.1f,2.44f),random(0.f,XM_2PI),.35f);
    }
    for(float s:{-1.f,1.f})
    {
        prop("H3",s*22.f,-47.f,1.94f,1.5f+s*1.17f,.28f);
        prop("H3",s*24.f,-45.f,1.75f,3.9f+s*.83f,.26f);
        for(int i=0;i<30;++i)
        {
            const float z=-49.f+3.06f*i+random(-1.3f,1.3f);
            const float x=s*random(4.f,8.f);
            if (std::abs(z)<10.f || z>31.f || std::abs(x-ReturnPathX(z))<3.1f) continue;
            // Keep broad leaves out of the third-person view on the landing path.
            const float verge=z< -14.f?1.f-SmoothStep01(Clamp01((std::abs(x)-4.f)/2.8f)):0.f;
            prop(i%3?"C7":"H6",x+s*.96f*verge,z,random(.8f,1.89f)*(1.f-.43f*verge),random(0.f,XM_2PI),.126f);
        }
    }
}
}
