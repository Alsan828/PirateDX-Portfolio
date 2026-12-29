#pragma once

// An authored, immutable diorama. These meshes never enter g_game.objects,
// ship colliders, saves or the ocean renderer. Geometry and hotspots share the
// same fixed camera and physical-aspect letterbox transform.
namespace CabinRoom
{
struct Frame { float x,y,w,h; };
inline Frame Layout()
{
    const float aspect=static_cast<float>(std::max(1u,g_renderer.width))/
        std::max(1u,g_renderer.height);
    const float w=std::min(1.0f,(16.0f/9.0f)/aspect),h=w*aspect/(16.0f/9.0f);
    return {(1-w)*.5f,(1-h)*.5f,w,h};
}
inline XMMATRIX Camera()
{
    static const XMMATRIX fixed=XMMatrixLookAtLH(XMVectorSet(11,13,-17,1),XMVectorSet(0,1.1f,.25f,1),XMVectorSet(0,1,0,0))*
        XMMatrixOrthographicLH(20.98f,11.80125f,.1f,80.0f);
    return fixed;
}
inline XMFLOAT3 Project(XMFLOAT3 world)
{XMFLOAT3 p;XMStoreFloat3(&p,XMVector3TransformCoord(XMLoadFloat3(&world),Camera()));return p;}
inline XMFLOAT2 Hud(XMFLOAT3 world)
{const auto p=Project(world);const auto f=Layout();return {f.x+(.5f+p.x*.5f)*f.w,f.y+(.5f-p.y*.5f)*f.h};}
inline Frame Bounds(XMFLOAT3 center,XMFLOAT3 half)
{
    float l=1,t=1,r=0,b=0;
    for(int mask=0;mask<8;++mask){const auto p=Hud({center.x+(mask&1?half.x:-half.x),
        center.y+(mask&2?half.y:-half.y),center.z+(mask&4?half.z:-half.z)});
        l=std::min(l,p.x);r=std::max(r,p.x);t=std::min(t,p.y);b=std::max(b,p.y);}
    return {l,t,r-l,b-t};
}
inline bool Contains(const Frame& f,float x,float y)
{return x>=f.x&&x<=f.x+f.w&&y>=f.y&&y<=f.y+f.h;}
struct Place { XMFLOAT3 center,half,label; int tab; const char* caption; bool alternate=false; };
inline const std::array<Place,5> places{{
    {{.8f,.9f,-.75f},{1.65f,.45f,1.1f},{.8f,1.5f,-.75f},3,"CHART TABLE"},
    {{-3.5f,.65f,1.0f},{.83f,.6f,1.1f},{-3.5f,1.65f,1.0f},2,"REST & MEAL"},
    {{-3.2f,.8f,-2.1f},{1.0f,.55f,.65f},{-3.2f,1.55f,-2.1f},0,"CREW DESK"},
    {{3.6f,.85f,1.2f},{.88f,.6f,1.0f},{3.6f,1.65f,1.2f},1,"WORKBENCH"},
    {{1.35f,2.1f,3.3f},{1.45f,.75f,.08f},{1.35f,3.0f,3.3f},3,"WALL CHARTS",true}
}};
inline Frame LabelBounds(const Place& p)
{const auto f=Layout();const auto h=Hud(p.label);return {h.x-.073f*f.w,h.y,.146f*f.w,.035f*f.h};}
inline Frame ExitBounds(){const auto f=Layout();return {f.x+.78f*f.w,f.y+.025f*f.h,.19f*f.w,.047f*f.h};}
inline Frame BackBounds(){return {.73f,.925f,.235f,.045f};}
inline int Hit(float x,float y)
{
    for(const auto& p:places)if(Contains(LabelBounds(p),x,y))return p.tab;
    int result=-1;float distance=100;
    for(const auto& p:places)if(Contains(Bounds(p.center,p.half),x,y))
    {const auto a=Hud(p.center);const float d=(x-a.x)*(x-a.x)+(y-a.y)*(y-a.y);
        if(d<distance){distance=d;result=p.tab;}}
    return result;
}

inline const XMFLOAT3 oak{.38f,.215f,.105f},dark{.16f,.084f,.045f},brass{.63f,.43f,.18f};
inline const XMFLOAT3 paper{.79f,.68f,.43f},navy{.075f,.16f,.20f},iron{.105f,.12f,.115f};
inline void Box(CpuMesh& m,XMFLOAT3 p,XMFLOAT3 h,XMFLOAT3 c)
{AddBox(m,p,h,c,1,false,false,false);}
inline void Rod(CpuMesh& m,XMFLOAT3 a,XMFLOAT3 b,float radius,XMFLOAT3 color)
{
    const XMVECTOR axis=XMVector3Normalize(XMVectorSubtract(XMLoadFloat3(&b),XMLoadFloat3(&a)));
    const XMVECTOR helper=std::abs(XMVectorGetY(axis))>.9f?XMVectorSet(1,0,0,0):XMVectorSet(0,1,0,0);
    const XMVECTOR u=XMVector3Normalize(XMVector3Cross(axis,helper)),v=XMVector3Cross(axis,u);
    for(int i=0;i<8;++i){const float s=XM_2PI*i/8,t=XM_2PI*(i+1)/8;
        const XMVECTOR ra=XMVectorScale(XMVectorAdd(XMVectorScale(u,std::cos(s)),XMVectorScale(v,std::sin(s))),radius);
        const XMVECTOR rb=XMVectorScale(XMVectorAdd(XMVectorScale(u,std::cos(t)),XMVectorScale(v,std::sin(t))),radius);
        XMFLOAT3 p[4];XMStoreFloat3(&p[0],XMVectorAdd(XMLoadFloat3(&a),ra));XMStoreFloat3(&p[1],XMVectorAdd(XMLoadFloat3(&b),ra));
        XMStoreFloat3(&p[2],XMVectorAdd(XMLoadFloat3(&b),rb));XMStoreFloat3(&p[3],XMVectorAdd(XMLoadFloat3(&a),rb));
        AddQuad(m,p[0],p[1],p[2],p[3],color);AddTriangle(m,a,p[3],p[0],color);AddTriangle(m,b,p[1],p[2],color);}
}
inline void Barrel(CpuMesh& m,float x,float z,float size=1)
{
    const float r=.32f*size;
    Rod(m,{x,.06f,z},{x,.73f*size,z},r,oak);
    for(float y:{.14f,.59f})Rod(m,{x,y*size,z},{x,(y+.06f)*size,z},r+.018f,iron);
    for(int i=0;i<8;++i){const float a=XM_2PI*i/8;Rod(m,{x+r*std::cos(a),.09f,z+r*std::sin(a)},
        {x+r*std::cos(a),.70f*size,z+r*std::sin(a)},.009f,dark);}
}
inline void Desk(CpuMesh& m,float x,float z,float hx,float hz)
{
    for(float dx:{-hx+.12f,hx-.12f})for(float dz:{-hz+.12f,hz-.12f})
        Box(m,{x+dx,.41f,z+dz},{.085f,.4f,.085f},dark);
    Box(m,{x,.76f,z},{hx,.13f,hz},dark);
    for(int i=0;i<8;++i)Box(m,{x-hx+(i+.5f)*hx*.25f,.92f,z},{hx*.125f-.009f,.045f,hz},
        {.36f+i%3*.024f,.20f+i%3*.015f,.095f});
    for(float dz:{-hz+.08f,hz-.08f})Box(m,{x,.981f,z+dz},{hx-.08f,.007f,.012f},brass);
}
inline void Chair(CpuMesh& m,float x,float z)
{
    Box(m,{x,.46f,z},{.31f,.055f,.29f},oak);
    Box(m,{x,.535f,z},{.25f,.018f,.23f},navy);
    for(float dx:{-.24f,.24f})for(float dz:{-.22f,.22f})Box(m,{x+dx,.24f,z+dz},{.045f,.22f,.045f},dark);
    for(float dx:{-.25f,.25f})Box(m,{x+dx,.84f,z+.23f},{.045f,.45f,.045f},oak);
    Box(m,{x,1.1f,z+.24f},{.27f,.18f,.045f},oak);
}
inline void Candle(CpuMesh& m,XMFLOAT3 p)
{
    Rod(m,p,{p.x,p.y+.035f,p.z},.12f,brass);
    Rod(m,{p.x,p.y+.035f,p.z},{p.x,p.y+.25f,p.z},.045f,paper);
    Rod(m,{p.x,p.y+.25f,p.z},{p.x,p.y+.34f,p.z},.024f,{1,.73f,.29f});
}
inline void Book(CpuMesh& m,XMFLOAT3 p,XMFLOAT3 color)
{Box(m,p,{.22f,.047f,.145f},color);Box(m,{p.x,p.y+.052f,p.z},{.195f,.01f,.12f},paper);}
inline void Chart(CpuMesh& m,XMFLOAT3 p,float w,float h,bool wall)
{
    const auto point=[&](float x,float y){return wall?XMFLOAT3{p.x+x,p.y+y,p.z-.016f}:XMFLOAT3{p.x+x,p.y+.016f,p.z+y};};
    Box(m,p,wall?XMFLOAT3{w*.5f,h*.5f,.012f}:XMFLOAT3{w*.5f,.012f,h*.5f},paper);
    for(int island=0;island<4;++island){float cx=(-.32f+.22f*island)*w,cy=(island%2?.16f:-.16f)*h;
        for(int i=0;i<10;++i){float a=XM_2PI*i/10,b=XM_2PI*(i+1)/10;
            auto A=point(cx+std::cos(a)*w*(.075f+.023f*(i%3)),cy+std::sin(a)*h*.14f);
            auto B=point(cx+std::cos(b)*w*(.075f+.023f*((i+1)%3)),cy+std::sin(b)*h*.14f);
            AddTriangle(m,point(cx,cy),A,B,{.31f,.39f,.29f});Rod(m,A,B,.009f,navy);}}
    Rod(m,point(-w*.43f,-h*.41f),point(w*.43f,-h*.41f),.009f,brass);
    Rod(m,point(-w*.43f,h*.41f),point(w*.43f,h*.41f),.009f,brass);
    const float cx=w*.34f,cy=h*.22f;
    Rod(m,point(cx-.12f,cy),point(cx+.12f,cy),.011f,navy);
    Rod(m,point(cx,cy-.16f),point(cx,cy+.16f),.011f,navy);
}
inline CpuMesh Build()
{
    CpuMesh m;
    Box(m,{0,-.19f,0},{5.13f,.2f,3.53f},dark);
    // Individual pegged floorboards, with restrained directional grain.
    for (int row = 0; row < 18; ++row)
    {
        for (int col = 0; col < 5; ++col)
        {
            const float x = static_cast<float>(-4 + col * 2);
            const float z = -3.28f + row * .385f;
            const float tone = ((row * 7 + col * 3) % 5) * .014f;
            Box(m, {x, .025f, z}, {.987f, .025f, .18f}, {.31f + tone, .173f + tone * .7f, .082f + tone * .4f});
            Box(m, {x + .16f, .053f, z + .062f}, {.66f, .001f, .003f}, dark);
            for (float dx : {-.88f, .88f})
            {
                Box(m, {x + dx, .055f, z}, {.022f, .002f, .022f}, iron);
            }
        }
    }
    // Cutaway walls and visible ribs; no roof obscures the working areas.
    for(int i=0;i<13;++i){const float y=.14f+i*.235f;
        Box(m,{0,y,3.48f},{5.12f,.113f,.09f},{.31f+i%3*.023f,.155f+i%3*.012f,.07f});
        Box(m,{-5.05f,y,0},{.09f,.113f,3.48f},{.28f+i%2*.021f,.14f,.063f});}
    for(int i=0;i<6;++i){Box(m,{-5.0f+i*2.0f,1.65f,3.30f},{.095f,1.65f,.14f},dark);}
    for(int i=0;i<4;++i)Box(m,{-4.89f,1.65f,-3.3f+i*2.15f},{.14f,1.65f,.10f},dark);
    Box(m,{0,3.21f,3.25f},{5.1f,.12f,.19f},oak);
    Box(m,{-4.87f,3.21f,0},{.18f,.12f,3.45f},oak);
    // Round portlight: cool glazing, brass hoop, crossbar and frame studs.
    const XMFLOAT3 window{-4.78f,2.10f,.65f};
    for(int i=0;i<24;++i){float a=XM_2PI*i/24,b=XM_2PI*(i+1)/24;
        XMFLOAT3 A{window.x,window.y+std::cos(a)*.64f,window.z+std::sin(a)*.64f};
        XMFLOAT3 B{window.x,window.y+std::cos(b)*.64f,window.z+std::sin(b)*.64f};
        AddTriangle(m,window,A,B,{.23f,.43f,.50f});Rod(m,A,B,.055f,brass);}
    Rod(m,{-4.70f,1.48f,.65f},{-4.70f,2.72f,.65f},.025f,iron);
    Rod(m,{-4.70f,2.10f,.02f},{-4.70f,2.10f,1.28f},.025f,iron);
    // Back stair, wall chart, shelving and books.
    for(int i=0;i<7;++i)Box(m,{-2.4f,.10f+i*.18f,1.55f+i*.245f},{.60f,.09f,.145f},oak);
    Rod(m,{-3.10f,.62f,1.28f},{-3.10f,2.0f,3.14f},.045f,brass);
    Rod(m,{-1.70f,.62f,1.28f},{-1.70f,2.0f,3.14f},.045f,brass);
    Box(m,{1.35f,2.10f,3.30f},{1.54f,.82f,.075f},dark);
    Chart(m,{1.35f,2.10f,3.20f},2.9f,1.46f,true);
    for(float y:{.56f,1.17f})Box(m,{.65f,y,3.07f},{1.1f,.055f,.26f},oak);
    for(int i=0;i<8;++i)Box(m,{-.22f+i*.205f,.83f,3.02f},{.075f,.2f,.15f},i%2?navy:paper);
    // Bed, linen and sea-blue blanket, without pretending to heal casualties.
    Box(m,{-3.5f,.29f,1.0f},{.82f,.23f,1.08f},dark);
    Box(m,{-3.5f,.61f,1.0f},{.79f,.15f,1.03f},paper);
    Box(m,{-3.5f,.78f,1.64f},{.56f,.075f,.28f},{.84f,.77f,.59f});
    Box(m,{-3.5f,.79f,.67f},{.80f,.04f,.67f},navy);
    for(float x:{-4.16f,-2.84f})Box(m,{x,.835f,.65f},{.025f,.006f,.62f},brass);
    Box(m,{-3.5f,.93f,2.06f},{.86f,.35f,.08f},oak);
    // Rug and central chart table; four chairs, candles, brass compass.
    Box(m,{.75f,.063f,-.70f},{2.02f,.008f,1.47f},navy);
    for(float z:{-2.10f,.69f})Box(m,{.75f,.074f,z},{1.94f,.003f,.034f},brass);
    for(float x:{-1.15f,2.65f})Box(m,{x,.074f,-.70f},{.027f,.003f,1.37f},brass);
    Desk(m,.8f,-.75f,1.65f,1.07f);Chart(m,{.8f,.986f,-.75f},2.64f,1.63f,false);
    Chair(m,-.30f,.70f);Chair(m,1.48f,.70f);Chair(m,1.40f,-2.24f);
    Book(m,{- .47f,1.03f,-1.48f},navy);Book(m,{-.40f,1.13f,-1.46f},dark);
    Candle(m,{1.94f,.99f,-1.49f});Candle(m,{1.71f,.99f,-1.48f});
    Rod(m,{1.68f,1.02f,-.22f},{1.68f,1.065f,-.22f},.20f,brass);
    Rod(m,{1.53f,1.09f,-.22f},{1.83f,1.09f,-.22f},.018f,navy);
    // Crew desk and roster books, retaining actual roster UI as the consumer.
    Desk(m,-3.2f,-2.1f,1.0f,.62f);Chair(m,-3.1f,-1.06f);
    Book(m,{-3.68f,1.03f,-2.08f},navy);Book(m,{-3.65f,1.14f,-2.06f},dark);
    Box(m,{-2.85f,.984f,-2.12f},{.36f,.006f,.36f},paper);
    for(int i=0;i<5;++i)Box(m,{-2.85f,.993f,-2.32f+i*.09f},{.25f,.001f,.007f},navy);
    Rod(m,{-2.51f,1.0f,-2.32f},{-2.42f,1.34f,-2.20f},.013f,paper);
    Candle(m,{-4.0f,.98f,-2.38f});
    // Preparation bench with pan, chopping board and stored provisions.
    Desk(m,3.6f,1.2f,.87f,.98f);
    Box(m,{3.8f,.995f,1.02f},{.38f,.025f,.37f},paper);
    Rod(m,{3.25f,.99f,1.65f},{3.25f,1.17f,1.65f},.29f,iron);
    Rod(m,{3.43f,1.15f,1.65f},{3.95f,1.16f,1.65f},.037f,dark);
    Box(m,{3.72f,1.03f,1.1f},{.23f,.009f,.042f},iron);
    Box(m,{4.02f,1.04f,1.1f},{.08f,.025f,.032f},oak);
    Book(m,{3.69f,1.03f,.52f},navy);
    Barrel(m,4.27f,2.83f);Barrel(m,3.42f,2.83f,.84f);Barrel(m,-4.24f,2.83f,.72f);
    Box(m,{4.32f,.32f,-1.61f},{.44f,.28f,.46f},dark);
    Box(m,{4.32f,.63f,-1.61f},{.46f,.035f,.48f},oak);
    for(float x:{4.03f,4.61f})Box(m,{x,.668f,-1.61f},{.035f,.012f,.48f},brass);
    // Warm fixtures are modeled, not captured from the reference screenshot.
    const XMFLOAT3 lamps[]={{-4.67f,1.5f,-2.75f},{4.20f,2.24f,3.08f},{-.64f,2.40f,3.08f}};
    for(auto p:lamps){Box(m,p,{.14f,.21f,.13f},{1,.59f,.18f});
        for(float y:{-.23f,.23f})Box(m,{p.x,p.y+y,p.z},{.18f,.027f,.17f},iron);
        for(float x:{-.15f,.15f})Box(m,{p.x+x,p.y,p.z-.14f},{.019f,.24f,.019f},iron);
        Rod(m,{p.x,p.y+.24f,p.z},{p.x,3.11f,p.z},.022f,iron);}
    // Directional facet colors plus fixed warm pools; no runtime/world lights.
    for(auto& v:m.vertices){float glow=0;for(auto l:lamps){const float dx=v.position.x-l.x,dy=v.position.y-l.y,dz=v.position.z-l.z;
        glow+=.22f/(1+dx*dx+dy*dy+dz*dz);}
        v.color.x=Clamp01(v.color.x*.94f+glow);v.color.y=Clamp01(v.color.y*.97f+glow*.53f);
        v.color.z=Clamp01(v.color.z+glow*.18f);v.position=Project(v.position);}
    m.collisionBoxes.clear();m.terrainTriangles.clear();m.editablePrimitives.clear();
    return m;
}
} // namespace CabinRoom
