#pragma once
// Loaded with the duel's warships. Keep a small material palette; damage
// changes swap only the base cloth map. The original rig and wind stay live.
namespace Tidebreak::Cloth {
using Map=ComPtr<ID3D11ShaderResourceView>;
struct Versions {
    std::weak_ptr<const AuthoredMeshSurface> original;
    std::array<std::shared_ptr<const AuthoredMeshSurface>,2> grade;
};
struct Weave {
    std::array<Map,12> sheets;
    std::array<Versions,32> surfaces;
    ID3D11Device* device=nullptr;
};
inline Weave palette;
inline float Random(unsigned i){
    i^=i>>16;i*=0x7feb352du;i^=i>>15;i*=0x846ca68bu;i^=i>>16;
    return (i&0xffffu)*(1.f/65535.f);
}
inline float Noise(float u,float v,unsigned seed){
    int x=int(u),y=int(v);float tx=u-x,ty=v-y;
    auto at=[&](int ix,int iy){return Random(seed+unsigned(ix)*18971u+unsigned(iy)*118979u);};
    auto lerp=[](float a,float b,float t){return a+(b-a)*t*t*(3-2*t);};
    return lerp(lerp(at(x,y),at(x+1,y),tx),lerp(at(x,y+1),at(x+1,y+1),tx),ty);
}
inline void Prepare(){
    if(palette.device==g_renderer.device.Get() || !g_renderer.device)return;
    auto source=pirate::town::ReadTexturePtex(std::filesystem::u8path(ResolveCubeRigAssetPath(
        "assets/models/ships/warship_p0/runtime/m1_base.ptex")),0);
    constexpr int n=int(PirateRender::kPirateSailTextureSizeCpu);
    if(source.width!=n || source.height!=n || source.mips[0].pixels.size()!=n*n*4)return;
    palette={};
    std::vector<uint32_t> linen(n*n);
    std::memcpy(linen.data(),source.mips[0].pixels.data(),n*n*4);
    const auto crimson=TidebreakSunCloth();
    std::array<std::vector<uint32_t>,4> maps;
    for(auto& pixels:maps)pixels.resize(n*n);
    struct Tear{float u,v,sw,sh,slope;};
    for(int group=0;group<3;group++){
        const unsigned seed=8309+group*674;
        std::array<Tear,16> tears{};
        for(int i=0;i<16;i++){
            const unsigned key=seed+i*17;
            auto& r=tears[i];
            r.u=.025f+.95f*Random(key);r.v=.17f+.78f*Random(key+1);
            if(i==0 || i==4 || i==9)r.v=.96f;
            r.sw=1.f/(.018f+.095f*Random(key+2));r.sh=1.f/(.039f+.106f*Random(key+3));
            r.slope=Random(key+4)*.36f-.18f;
        }
        for(int y=0;y<n;++y)for(int x=0;x<n;++x){
            const float u=(x+.5f)/n,v=(y+.5f)/n;
            const float rough=(Noise(u*32,v*23,seed)-.5f)*.72f+
                (Noise(u*144,v*44,seed+1)-.5f)*.52f+
                (Noise(u*283,v*129,seed+3)-.5f)*.30f;
            const float fringe=(Noise(u*23,v*3,seed+11)+.55f*Noise(u*122,v*1,seed+23));
            float cut=(1-v)*10.f+1.31f-fringe*.59f;
            for(int stage=0;stage<2;++stage){
                for(int i=stage?6:0;i<(stage?16:6);++i){
                    auto& r=tears[i];
                    float vv=v-r.v;
                    float du=(u-r.u+vv*r.slope)*r.sw, dv=vv*r.sh;
                    cut=std::min(cut,du*du+dv*dv);
                }
                const float value=cut+rough-(stage?1.12f:.64f);
                const float rim=std::clamp(value*1.58f,0.f,1.f);
                const float soot=(.17f+.83f*rim)*(.67f+.33f*std::clamp(value*.34f,0.f,1.f));
                const int p=y*n+x;
                for(int ship=0;ship<2;ship++){
                    uint32_t base=ship?crimson[p]:linen[p];
                    uint32_t r=uint32_t((base&255)*soot+24*(1-rim));
                    uint32_t g=uint32_t(((base>>8)&255)*soot+8*(1-rim));
                    uint32_t b=uint32_t(((base>>16)&255)*soot);
                    maps[2*ship+stage][p]=r|(g<<8)|(b<<16)|(value>0?0xff000000u:0u);
                }
            }
        }
        for(int index=0;index<4;index++)
            palette.sheets[group*4+index]=UploadDuelCloth(maps[index]);
    }
    palette.device=g_renderer.device.Get();
}
inline void Apply(RenderMesh& mesh,int ship){
    if(!palette.device || !mesh.authoredSurface)return;
    auto& wear=duel.wear[ship];
    if(wear.impacts<4)return;
    const auto& name=mesh.authoredSurface->sourceName;
    if(name.size()<16 || name.rfind("sail_warship_",0)!=0)return;
    const int id=(name[13]-'0')*10+(name[14]-'0');
    if(id<0 || id>=16)return;
    const int mast=id<12?id/4:id<14?0:id-13;
    const int anchor=mast==0?4:mast==1?2:0;
    const int local=wear.scars[anchor].blows+wear.scars[anchor+5].blows;
    const int load=wear.impacts+local*2;
    const int limit=6+((id*7+ship*5)%13);
    if(load<limit)return;
    const int stage=int(load>=limit+11);
    auto& cache=palette.surfaces[ship*16+id];
    if(cache.original.lock()!=mesh.authoredSurface){
        cache={};cache.original=mesh.authoredSurface;
    }
    if(!cache.grade[stage]){
        auto a=std::make_shared<AuthoredMeshSurface>(*mesh.authoredSurface);
        const int group=(id+mast+ship)%3;
        a->worldTextures[0]={};
        a->textures[0]=palette.sheets[group*4+ship*2+stage];
        a->surface.w=.43f;
        cache.grade[stage]=std::move(a);
    }
    mesh.authoredSurface=cache.grade[stage];
}
}

