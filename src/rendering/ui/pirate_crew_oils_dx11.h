#pragma once

// The four rows are painted headwear variants. The four columns are real
// beard variants of each sitter. One extra byte of coverage identifies which
// cloth dye to change while preserving the artist's original light and brush.
namespace PirateCrewOils
{
struct Portrait
{
    int key=-1;
    std::uint64_t used=0;
    PirateRenderDX11::UiTextureAsset texture;
};
struct Studio
{
    ComPtr<ID3D11Device> device;
    MenuBackgroundRaster masters;
    std::vector<std::uint8_t> cloth;
    std::array<Portrait,12> portraits{};
    std::uint64_t serial=0;
};
inline Studio& Current()
{
    static Studio studio;
    if(studio.device.Get()==g_renderer.device.Get())return studio;
    studio={};
    studio.device=g_renderer.device;
    MenuBackgroundRaster masks;
    if(!studio.device||!LoadMenuBackgroundRaster(L"voyage_crew_print.png",studio.masters)||
        !LoadMenuBackgroundRaster(L"saltwake_crew_dyes.png",masks)||
        masks.width!=studio.masters.width||masks.height!=studio.masters.height||
        masks.width%4!=0||masks.height%4!=0){
        studio.masters={};
        return studio;
    }
    studio.cloth.resize(std::size_t(masks.width)*masks.height);
    for(std::size_t i=0;i<studio.cloth.size();++i)studio.cloth[i]=masks.bgra[i*4];
    return studio;
}
inline ID3D11ShaderResourceView* Paint(const CharacterAppearance& look,float& aspect)
{
    auto& studio=Current();
    if(studio.cloth.empty())return nullptr;
    const unsigned hat=std::clamp(look.hat,0,3),beard=std::clamp(look.beard,0,3);
    const int shirt=std::clamp(look.shirt,0,4),pants=std::clamp(look.pants,0,4);
    const int key=int((hat*4+beard)*25)+shirt*5+pants;
    const unsigned width=studio.masters.width/4,height=studio.masters.height/4;
    aspect=float(width)/float(height);
    ++studio.serial;
    for(auto& entry:studio.portraits)if(entry.key==key&&entry.texture){
        entry.used=studio.serial;
        return entry.texture.Get();
    }
    // BGR mixtures in shadow, half-light and direct sun. Lavender shadows
    // and warm or sky-lit highlights survive when the wearer changes coat.
    constexpr int pigments[5][3][3]={
        {{91,40,44},{174,91,51},{224,194,152}},
        {{98,48,92},{65,88,205},{135,199,253}},
        {{116,76,86},{75,164,210},{160,238,252}},
        {{89,70,42},{112,150,51},{137,224,196}},
        {{59,35,39},{88,72,75},{147,143,138}}};
    MenuBackgroundRaster painting;
    painting.width=width;painting.height=height;
    painting.bgra.resize(std::size_t(width)*height*4);
    for(unsigned y=0;y<height;++y){
        const auto row=(std::size_t(hat*height+y)*studio.masters.width)+beard*width;
        const auto target=std::size_t(y)*width*4;
        std::memcpy(painting.bgra.data()+target,studio.masters.bgra.data()+row*4,std::size_t(width)*4);
        for(unsigned x=0;x<width;++x){
            const int code=studio.cloth[row+x],mix=code&127;
            if(!mix)continue;
            auto* pixel=painting.bgra.data()+target+std::size_t(x)*4;
            const bool lower=(code&128)!=0;
            const int dye=lower?pants:shirt;
            if((lower&&dye==3)||(!lower&&dye==1))continue;
            const int luma=(pixel[0]*19+pixel[1]*139+pixel[2]*98)>>8;
            const auto& pigment=pigments[dye];
            const int band=luma>130?1:0;
            const int weight=band?(luma-130)*255/125:luma*255/130;
            for(int c=0;c<3;++c){
                const int tone=(pigment[band][c]*(255-weight)+pigment[band+1][c]*weight+127)/255;
                pixel[c]=static_cast<std::uint8_t>((pixel[c]*(127-mix)+tone*mix+63)/127);
            }
        }
    }
    auto& oldest=*std::min_element(studio.portraits.begin(),studio.portraits.end(),
        [](const Portrait& a,const Portrait& b){return a.used<b.used;});
    oldest.texture=CreateMenuBackgroundTexture(painting);
    oldest.key=key;oldest.used=studio.serial;
    return oldest.texture.Get();
}
}
