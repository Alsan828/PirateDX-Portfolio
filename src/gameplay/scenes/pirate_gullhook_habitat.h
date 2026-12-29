#pragma once

namespace PirateGullhook
{
// One immutable batch. Only small, non-interactive ground cover and distant
// silhouettes live here. The pier, trunks and temple keep their own colliders.
inline CpuMesh Habitat(const Island& island)
{
    CpuMesh m;
    m.vertices.reserve(50000);
    m.indices.reserve(104000);
    uint32_t seed=island.seed^0x7af23481u;
    const auto rnd=[&](float a,float b){return RandomRange(seed,a,b);};
    const auto h=[&](float x,float z){return IslandLocalHeightAt(island,x,z);};
    const auto vertex=[&](XMFLOAT3 p,XMFLOAT3 c){
        const auto idx=static_cast<uint16_t>(m.vertices.size());
        m.vertices.push_back({p,{c.x,c.y,c.z,1.f}});
        return idx;
    };
    // Tilted scree, sandstone strata and clumps of littoral broadleaf canopy.
    // An irregular shoulder and tilted crown keep the same form readable
    // from the ship and from the return trail.
    const auto mass=[&](XMFLOAT3 p,XMFLOAT3 size,XMFLOAT3 base,XMFLOAT3 cap,float slope){
        if(m.vertices.size()>65000)return;
        const float a=rnd(0.f,XM_2PI), lean=rnd(-.29f,.39f);
        const auto top=vertex({p.x+size.x*lean,p.y+size.y,p.z},cap);
        uint16_t row[3][7]{};
        for(int k=0;k<7;++k){
            const float t=a+XM_2PI*k/7.f;
            const float c=std::cos(t),s=std::sin(t),radius=rnd(.78f,1.12f);
            for(int j=0;j<3;++j){
                const float r=radius*(j==0?.79f:j==1?1.f:rnd(.48f,.81f));
                const float y=j==0?-1.f:(j==1?.21f:.72f)+rnd(-.13f,.13f)+slope*c;
                const float u=std::clamp((j==0?.017f:j==1?.27f:.75f)+rnd(-.16f,.16f),0.f,1.f);
                row[j][k]=vertex({p.x+size.x*(c*r+y*lean),p.y+size.y*y,p.z+size.z*s*r},
                                LerpColor(base,cap,u));
            }
        }
        for(int i=0;i<7;++i){
            const int k=(i+1)%7;
            for(int j=0;j<2;++j)
                m.indices.insert(m.indices.end(),{row[j][i],row[j][k],row[j+1][k],
                                                 row[j+1][k],row[j+1][i],row[j][i]});
            m.indices.insert(m.indices.end(),{row[2][i],row[2][k],top});
        }
    };
    const XMFLOAT3 loam{.067f,.041f,.021f},basalt{.079f,.075f,.061f};
    const XMFLOAT3 limestone{.66f,.507f,.318f},fern{.12f,.36f,.049f};
    // Exposed headlands have stacked buttresses, with smaller scree gathering
    // on the lee of each outcrop. No new hard silhouette in the approach lane.
    // Erode each outcrop independently of the vegetation placement stream.
    // Seven unequal courses keep a distinct overhang and a rounded summit.
    const auto cliff=[&](XMFLOAT3 p,float w,float rise,float side,XMFLOAT3 crest){
        constexpr int count=13, tiers=7;
        if(m.vertices.size()+count*tiers+1>65535)return;
        const auto first=static_cast<uint16_t>(m.vertices.size());
        const float rim[]={.92f,1.014f,.91f,.96f,.79f,.62f,.34f};
        const float level[]={-1.f,.04f,.33f,.44f,.71f,.85f,.96f};
        const float yaw=Field(p.x,p.z)*3.14f,tilt=side*.14f;
        const auto at=[&](int j,int k){return static_cast<uint16_t>(first+j*count+k%count);};
        for(int j=0;j<tiers;++j){
            for(int k=0;k<count;++k){
                float angle=yaw+XM_2PI*k/count+.067f*std::sin(k*5.7f+j*.74f);
                const float dx=std::cos(angle),dz=std::sin(angle);
                const float groove=Field(p.x+dx*2.8f,p.z+dz*2.8f);
                const float chips=Field(p.z+dx*5.1f+.33f*j,p.x+dz*3.7f-.16f*j);
                const float radius=rim[j]*(1.f+groove*.16f+.105f*chips);
                const float y=level[j]+radius*(tilt*dx+.066f*dz+.078f*chips);
                const auto color=LerpColor(basalt,crest,std::clamp(.39f+.42f*level[j]+.15f*chips+.09f*groove,0.f,1.f));
                const auto idx=vertex({p.x+w*(dx*radius+tilt*y),p.y+rise*y,p.z+w*.84f*dz*radius},color);
                auto& v=m.vertices[idx];v.flags={-76.f,j==2?.7f:0.f};
                const float radial=1.f-Ramp(3.3f,6.8f,float(j))*.81f;
                v.uv={dx*radial,dz*radial};
            }
        }
        const auto tip=vertex({p.x+tilt*w,p.y+rise,p.z},crest);
        m.vertices[tip].flags.x=-76.f;
        for(int k=0;k<count;++k){
            for(int j=0;j<tiers-1;++j)
                m.indices.insert(m.indices.end(),{at(j,k),at(j,k+1),at(j+1,k+1),at(j+1,k+1),at(j+1,k),at(j,k)});
            m.indices.insert(m.indices.end(),{at(tiers-1,k),at(tiers-1,k+1),tip});
        }
    };
    for(int i=0;i<24;++i){
        const float side=i%2?1.f:-1.f;
        const float z=rnd(-47.f,48.f),x=side*rnd(37.f,59.f);
        const float y=h(x,z);
        if(y<1.f)continue;
        const float radius=rnd(2.4f,6.3f), height=radius*rnd(.87f,1.78f);
        for(int j=0;j<5;++j){
            const float dx=x+rnd(-radius,radius),dz=z+rnd(-radius,radius);
            const float w=radius*rnd(.33f,.86f),rise=height*rnd(.32f,1.24f);
            const float moss=rnd(.02f,.83f);
            cliff({dx,h(dx,dz)-rise*.39f,dz},w,rise,side,
                  LerpColor(limestone,{.218f,.293f,.109f},moss));
            // Consume the old coarse mass sequence, keeping every later site stable.
            for(int n=0;n<59;++n)(void)rnd(0.f,1.f);
        }
    }
    // Continue the same strata onto the skyline. Broad embedded shoulders
    // take the place of the three oversized dark catalog props.
    struct Spur { float x,z,w,h; };
    constexpr Spur spurs[]={{50,13,6.5f,7.2f},{54,16,5.3f,5.7f},{48,8,4.4f,5.4f},
        {57,9,4.1f,5.1f},{46,15,4.7f,4.3f},{51,21,4.6f,4.9f},{52,4,4.7f,4.1f},
        {55,1,3.3f,4.1f},{59,3,3.7f,3.8f},{43,9,4.1f,3.9f}};
    for(const auto& band:spurs){
        const float x=band.x,z=band.z;
        const auto tint=LerpColor(limestone,{.25f,.33f,.134f},.32f+.24f*Field(x,z));
        cliff({x,h(x,z)-band.h*.43f,z},band.w,band.h,1.f,tint);
    }
    // Dense, uneven thickets below the treeline. The lower tier intersects
    // the slope. On the ridgelines expose rock instead of crowns.
    for(int i=0;i<158;++i){
        const float x=rnd(-63.f,63.f),z=rnd(-50.f,63.f);
        if(std::abs(x)<(z>14?15.f:12.f) || std::abs(x-ReturnPathX(z))<9.f ||
           (std::abs(z)<12 && std::abs(x)<21.f))continue;
        const float y=h(x,z);
        if(y<1.1f || y>19.f || Field(.07f*x,.09f*z)<-.35f)continue;
        const float r=rnd(1.8f,4.9f);
        for(int j=0;j<5;++j){
            const float a=2.4f*j,off=j==0?0.f:r*.63f;
            const float xx=x+off*std::cos(a),zz=z+off*std::sin(a);
            const float w=r*(j==0?.91f:rnd(.31f,.66f));
            const auto green=LerpColor({.081f,.162f,.083f},{.374f,.467f,.177f},rnd(.06f,.91f));
            mass({xx,h(xx,zz),zz},{w,w*rnd(.65f,1.28f),w*.94f},{.019f,.055f,.026f},green,.11f);
        }
    }
    // Beach driftline and small accumulations of pale shells. Keep the strip
    // around the end of the ramp clear as the player's introduction to land.
    for(int i=0;i<108;++i){
        const float angle=-XM_PIDIV2+rnd(-.81f,.81f);
        const float coast=SampleIslandCoastAtAngle(island,angle).waterlineRadius;
        const float r=coast-rnd(3.6f,11.7f), x=r*std::cos(angle),z=r*std::sin(angle);
        if(std::abs(x-2.1f)<2.4f)continue;
        const float size=rnd(.11f,.39f)*(std::abs(x)>19.f?2.2f:.84f);
        const auto tint=LerpColor({.24f,.132f,.059f},{.998f,.816f,.54f},rnd(.1f,.96f));
        for(int j=0;j<4;++j){
            const float xx=x+rnd(-.72f,.72f),zz=z+rnd(-.36f,.36f);
            const float k=j==0?size:size*rnd(.09f,.45f);
            mass({xx,h(xx,zz)-.012f,zz},{k,.53f*k,.72f*k},loam,tint,.06f);
        }
    }
    // Bent blades with a shaded base, arranged in irregular stands. This
    // pass does not add draw calls or collision candidates per blade.
    const auto tuft=[&](float x,float z,float scale,int count){
        const float y=h(x,z)-.095f;
        const auto colour=LerpColor(fern,{.697f,.63f,.135f},rnd(.03f,.85f));
        for(int k=0;k<count && m.vertices.size()<64800;++k){
            const float a=k*2.39996f+x,c=std::cos(a),s=std::sin(a);
            const float w=rnd(.025f,.086f)*scale,bend=scale*rnd(.12f,.67f);
            const float tall=scale*rnd(.34f,.97f);
            const float dx=x+bend*c*.53f,dz=z+bend*s*.53f;
            const auto root=vertex({dx,y,dz},{.044f,.079f,.019f});
            const auto l=vertex({dx+c*bend*.32f-s*w,y+.58f*tall,dz+s*bend*.32f+c*w},colour);
            const auto r=vertex({dx+c*bend*.32f+s*w,y+.58f*tall,dz+s*bend*.32f-c*w},colour);
            const auto tip=vertex({dx+c*bend,y+tall,dz+s*bend},
                                  LerpColor(colour,{.84f,.857f,.26f},.27f));
            m.indices.insert(m.indices.end(),{root,l,r,r,l,tip});
        }
    };
    for(int i=0;i<465;++i){
        const float z=rnd(-52.f,52.f),side=rnd(0.f,1.f)<.5f?-1.f:1.f;
        const bool west=i%3==0;
        const float x=(west?ReturnPathX(z):0.f)+side*rnd(1.93f,west?5.6f:10.f);
        if(std::abs(x)<2.1f || std::abs(x-ReturnPathX(z))<1.8f ||
           (std::abs(z)<8 && std::abs(x)<6) || (z>36 && std::abs(x)<4))continue;
        const float clearance=SmoothStep01(Clamp01((std::abs(x)-2.33f)/2.53f));
        tuft(x,z,rnd(.34f,.98f)*(z< -14.f?.36f+.64f*clearance:1.f),13);
    }
    for(int i=0;i<88;++i){
        const float angle=-XM_PIDIV2+rnd(-.89f,.89f);
        const float r=SampleIslandCoastAtAngle(island,angle).waterlineRadius-rnd(9.6f,16.f);
        const float x=r*std::cos(angle),z=r*std::sin(angle);
        if(std::abs(x)>5.f && std::abs(x-ReturnPathX(z))>2.f)tuft(x,z,rnd(.39f,1.13f),16);
    }
    for(auto& v:m.vertices)if(v.flags.x!=-76.f)v.flags.x=-74.f;
    return m;
}
}
