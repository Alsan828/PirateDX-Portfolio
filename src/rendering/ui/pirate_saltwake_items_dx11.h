#pragma once

namespace SaltwakeItems
{
constexpr unsigned Columns=8,Rows=10,WorldPixels=32;
static_assert(kItemCount==Columns*Rows,"The item atlas must cover the entire live item registry.");

struct Cell
{
    float u0=0,v0=0,u1=0,v1=0,aspect=0;
    // Existing world-space icon billboards use vertex colour; keep a bounded,
    // alpha-weighted reduction of the same illustration for this mesh family.
    struct Pixel {uint8_t r=0,g=0,b=0,a=0;};
    std::array<Pixel,WorldPixels*WorldPixels> world{};
};
inline std::array<Cell,kItemCount> cells;
inline PirateRenderDX11::UiTextureAsset texture;
inline MenuBackgroundRaster image;
inline bool attempted=false,decoded=false;

inline bool Read()
{
    if(attempted)return decoded;
    attempted=true;
    if(!LoadMenuBackgroundRaster(L"saltwake_items.png",image) ||
        !image.width||!image.height||image.width%Columns||image.height%Rows ||
        image.width/Columns!=image.height/Rows)return false;
    const unsigned side=image.width/Columns;
    for(unsigned id=0;id<kItemCount;++id)
    {
        const unsigned x0=id%Columns*side,y0=id/Columns*side;
        unsigned minX=side,minY=side,maxX=0,maxY=0;
        const auto pixel=[&](unsigned x,unsigned y) {
            return &image.bgra[(size_t(y0+y)*image.width+x0+x)*4];
        };
        for(unsigned y=0;y<side;++y)for(unsigned x=0;x<side;++x)
        {
            if(pixel(x,y)[3]<12)continue;
            minX=std::min(minX,x);minY=std::min(minY,y);
            maxX=std::max(maxX,x);maxY=std::max(maxY,y);
        }
        if(minX>maxX || minY>maxY)continue;
        auto& cell=cells[id];
        const unsigned pad=std::max(1u,side/40u);
        minX-=std::min(pad,minX);minY-=std::min(pad,minY);
        maxX=std::min(side-1,maxX+pad);maxY=std::min(side-1,maxY+pad);
        const unsigned w=maxX+1-minX,h=maxY+1-minY;
        cell.aspect=float(w)/float(h);
        cell.u0=(x0+minX+.5f)/image.width;cell.u1=(x0+maxX+.5f)/image.width;
        cell.v0=(y0+minY+.5f)/image.height;cell.v1=(y0+maxY+.5f)/image.height;
        // Preserve the square world canvas and its item scale at all camera angles.
        for(unsigned ty=0;ty<WorldPixels;++ty)for(unsigned tx=0;tx<WorldPixels;++tx)
        {
            const unsigned xBegin=tx*side/WorldPixels,yBegin=ty*side/WorldPixels;
            const unsigned xEnd=std::max(xBegin+1,(tx+1)*side/WorldPixels);
            const unsigned yEnd=std::max(yBegin+1,(ty+1)*side/WorldPixels);
            std::uint64_t r=0,g=0,b=0,a=0;
            for(unsigned y=yBegin;y<yEnd;++y)for(unsigned x=xBegin;x<xEnd;++x)
            {
                const auto* px=pixel(x,y);
                a+=px[3];r+=px[2]*px[3];g+=px[1]*px[3];b+=px[0]*px[3];
            }
            if(a)cell.world[ty*WorldPixels+tx]={uint8_t(r/a),uint8_t(g/a),uint8_t(b/a),
                uint8_t(a/((xEnd-xBegin)*(yEnd-yBegin)))};
        }
    }
    decoded=true;
    return true;
}

inline void Upload()
{
    texture={};
    if(!Read())return;
    if(image.bgra.empty() && !LoadMenuBackgroundRaster(L"saltwake_items.png",image))return;
    texture=CreateMenuBackgroundTexture(image);
    image={};
}

inline bool Draw(int item,bool rotated,float x,float y,float w,float h)
{
    if(!texture || !IsValidItemIndex(item) || w<=0.f || h<=0.f)return false;
    const auto& cell=cells[size_t(item)];
    if(cell.aspect<=0.f)return false;
    const float physicalWidth=w/std::max(.0001f,HudXFromY(1.f));
    const float height=rotated?std::min(physicalWidth,h/cell.aspect):std::min(h,physicalWidth/cell.aspect);
    const float angle=rotated?-XM_PIDIV2:0.f;
    DrawMenuBackgroundLayerUv(texture.Get(),x+w*.5f,y+h*.5f,HudXFromY(height*cell.aspect),height,
        angle,true,cell.u0,cell.v0,cell.u1,cell.v1,true);
    return true;
}

inline bool Billboard(size_t item,CpuMesh& mesh)
{
    // The gang token has a dedicated UI texture and no legacy actor billboard.
    if(item>=kItemCount || item==kGangTokenItemIndex || !Read() || cells[item].aspect<=0)return false;
    const auto& pixels=cells[item].world;
    for(unsigned y=0;y<WorldPixels;++y)for(unsigned x=0;x<WorldPixels;++x)
    {
        const auto& p=pixels[y*WorldPixels+x];
        if(p.a<82)continue;
        const float left=float(x)/WorldPixels-.5f,right=float(x+1)/WorldPixels-.5f;
        const float top=.5f-float(y)/WorldPixels,bottom=.5f-float(y+1)/WorldPixels;
        AddUvQuad(mesh,{left,bottom,0},{right,bottom,0},{right,top,0},{left,top,0},
            {p.r/255.f,p.g/255.f,p.b/255.f},1.f,{0,0},{1,1});
    }
    return !mesh.indices.empty();
}
}
