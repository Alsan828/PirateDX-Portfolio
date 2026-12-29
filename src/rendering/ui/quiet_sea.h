#pragma once
// Quiet Sea. X is a fraction of the client width; type, glints and pen
// weights are fractions of the client height. Never use the ocean render size.
namespace Quiet
{
using Ink = XMFLOAT4;
inline bool inspect=false;
inline const Ink Pearl{.965f,.916f,.823f,1}, Gold{.865f,.744f,.545f,1}, Mist{.776f,.793f,.790f,1},
    Indigo{.056f,.075f,.114f,1}, Depth{.031f,.045f,.076f,1}, Rust{.828f,.362f,.256f,1},
    Foam{.702f,.804f,.786f,1}, White{1,1,1,1};
inline bool JA(){return g_gameLanguage==GameLanguage::Japanese;}
inline bool ZH(){return g_gameLanguage==GameLanguage::SimplifiedChinese;}
inline bool EN(){return !JA()&&!ZH();}
inline const wchar_t* L10(const wchar_t* en,const wchar_t* zh,const wchar_t* ja){return ZH()?zh:JA()?ja:en;}
inline std::wstring Title(std::wstring text,bool sentence=false){
    if(!EN()||text.empty())return text;
    if(text==L"FATHERS SWORD")return L"Father’s Sword";
    if(text==L"MY FATHERS SWORD")return L"My Father’s Sword";
    // Only fixed all-capital labels are converted. Player names, copy
    // containing proper sentence case and mixed scripts pass through.
    if(text.find_first_of(L"abcdefghijklmnopqrstuvwxyz")!=text.npos)return text;
    size_t i=0;
    while(i<text.size()){
        if(text[i]<L'A'||text[i]>L'Z'){++i;continue;}
        size_t j=i;
        while(j<text.size()&&((text[j]>=L'A'&&text[j]<=L'Z')||text[j]==L'\''))++j;
        const auto s=text.substr(i,j-i);
        if(s==L"I"||s==L"HP"||s==L"UI"||s==L"FPS"||s==L"DX"||s==L"LMB"||s==L"RMB"||s==L"WASD"||s==L"XP"){i=j;continue;}
        const bool lower=i && (sentence||s==L"OF"||s==L"AND"||s==L"TO"||s==L"THE"||s==L"OR");
        for(auto k=i+(lower?0:1);k<j;++k)if(text[k]>=L'A'&&text[k]<=L'Z')text[k]+=32;
        i=j;
    }
    return text;
}
inline float Clamp(float t){return std::clamp(t,0.f,1.f);}
inline float Ease(float t){t=Clamp(t);return t*t*(3-2*t);}
inline Ink Dim(Ink c,float a){c.w*=Clamp(a);return c;}
inline Ink Mix(Ink a,Ink b,float t){t=Clamp(t);return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t,a.w+(b.w-a.w)*t};}
inline float H(){return float(std::max(1u,g_renderer.height));}
inline float W(){return float(std::max(1u,g_renderer.width));}
inline float X(float h){return h*H()/W();}
inline float Now(){static const auto epoch=GetTickCount64();return float(GetTickCount64()-epoch)*.001f;}
inline bool HiddenTest()
{
    static const bool hidden=[](){
        wchar_t root[1024]{},profile[1024]{},opt[8]{};
        const auto count=GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",root,1024);
        return count && count<1024 && GetEnvironmentVariableW(L"PIRATEDX_SAVE_DIRECTORY",profile,1024)==count &&
            !wcscmp(root,profile) && wcsstr(root,L"ui_validation") &&
            GetEnvironmentVariableW(L"PIRATEDX_QUIET_QA",opt,8)==1 && opt[0]==L'1';
    }();
    return hidden;
}
inline void Wash(float x,float y,float w,float h,Ink c){
    PirateRoundedPanel::Draw(nullptr,x,y,w,h,0,{0,0,1,1},c);
}
inline void Rule(float x,float y,float w,Ink c,float h=.001f){
    if(w<=0)return;
    const float px=std::max(1.f,std::round(h*H()));
    Wash(x,std::round(y*H()-.5f*px)/H(),w,px/H(),c);
}
enum class Brush{Edge,Glint,Halo,Atelier,Foot,Dial,Sight,Count};
// Immutable coverage maps, independent of resolution, language or colour.
inline ID3D11ShaderResourceView* Mask(Brush type){
    static PirateRenderDX11::UiTextureAsset masks[int(Brush::Count)];
    static Microsoft::WRL::ComPtr<ID3D11Device> owner;
    if(!g_renderer.device)return nullptr;
    if(owner.Get()!=g_renderer.device.Get()){
        for(auto& item:masks)item=PirateRenderDX11::UiTextureAsset{};
        owner=g_renderer.device;
    }
    auto& item=masks[int(type)];
    if(!item.Get()){
        const unsigned n=type==Brush::Dial?768u:128u;
        std::vector<unsigned> data(n*n);
        for(unsigned i=0;i<n*n;++i){
            const float u=(float(i%n)+.5f)/n,v=(float(i/n)+.5f)/n;
            const float x=fabsf(u*2-1),y=fabsf(v*2-1);
            const float r=sqrtf(x*x+y*y);
            float a=Ease(u);
            if(type==Brush::Glint){
                const float k=std::min(x,y)/(.026f+.18f*powf(1-std::max(x,y),3.f));
                a=Clamp((1.1f-k)*3.f)*Ease((1-r)*1.6f)+.20f*expf(-r*5);
            }else if(type==Brush::Halo)a=1-Ease(r);
            else if(type==Brush::Foot)a=Ease(v);
            else if(type==Brush::Sight){
                const float arcs=Clamp((.046f-fabsf(r-.735f))*46.f)*Ease((std::min(x,y)-.12f)*16.f);
                a=std::max(arcs,Clamp((.094f-r)*35.f));
            }
            else if(type==Brush::Dial){
                const float theta=atan2f(x,y)*40.f/XM_2PI;
                const float tick=fabsf(theta-roundf(theta));
                const float len=(int(roundf(theta))%5==0)?.046f:.021f;
                const float hair=Clamp(1.18f-fabsf(r-.94f)*362.f);
                const float index=Clamp(1.02f-tick*39.f)*Clamp((.939f-r)*330.f)*Clamp((r-.94f+len)*330.f);
                a=std::max(.62f*hair,.92f*index);
            }
            else if(type==Brush::Atelier){
                const float side=1.f-Ease((u-.24f)/.33f);
                const float bottom=Ease((v-.40f)/.36f);
                const float sky=.23f*(1-Ease(v/.34f));
                a=1.f-(1.f-side)*(1.f-bottom*.865f)*(1.f-sky);
            }
            data[i]=0x00ffffffu|(unsigned(Clamp(a)*255.f+.5f)<<24);
        }
        item=PirateRenderDX11::UploadUiTexture(owner.Get(),{data.data(),data.size()*4,n,n});
    }
    return item.Get();
}
inline void Edge(float x,float y,float w,float h,Ink c,bool reverse=false){
    if(c.w>.001f)PirateRoundedPanel::Draw(Mask(Brush::Edge),x,y,w,h,0,reverse?Ink{1,0,0,1}:Ink{0,0,1,1},c);
}
inline void Halo(float x,float y,float w,float h,Ink c){
    if(c.w>.001f)PirateRoundedPanel::Draw(Mask(Brush::Halo),x-w*.5f,y-h*.5f,w,h,0,{0,0,1,1},c);
}
inline void Star(float x,float y,float size,Ink c){
    if(c.w>.001f)PirateRoundedPanel::Draw(Mask(Brush::Glint),x-X(size)*.5f,y-size*.5f,X(size),size,0,{0,0,1,1},c);
}
inline void Rose(float radius,float strength){
    const float d=radius*2/.94f;
    PirateRoundedPanel::Draw(Mask(Brush::Dial),.5f-X(d*.5f),.5f-d*.5f,X(d),d,0,{0,0,1,1},Dim(Gold,strength));
}
struct Motion{
    float value=0,target=0,from=0,start=-1;
    float To(float next,float duration=.18f){
        const float now=Now();
        if(start<0){from=value=target=next;start=now;}
        value=from+(target-from)*Ease((now-start)/duration);
        if(next!=target){from=value;target=next;start=now;}
        return value;
    }
};
// Numeric runs reuse ten glyphs. Colour and opacity are uniforms, not cache
// keys. Optical centres include descenders and mixed-script fallbacks.
inline float Type(float x,float y,const std::wstring& str,float h,Ink c,
    float limit=1.f,float anchor=.5f,float track=0.f,bool shadow=false,bool serif=true,bool paint=true)
{
    if(str.empty() || !g_renderer.device || limit<=0 || h<=0)return 0;
    auto runs=[&](auto emit){
        if(track==0){PirateUiText::Runs(str,emit);return;}
        for(size_t j=0;j<str.size();){
            size_t len=(str[j]>=0xd800 && str[j]<=0xdbff && j+1<str.size())?2:1;
            emit(str.substr(j,len));j+=len;
        }
    };
    int px=std::clamp(int(lroundf(h*H())),12,220);
    float width=0,spacing=0;
    int top=INT_MAX,bottom=INT_MIN;
    for(int attempt=0;attempt<2;++attempt){
        top=INT_MAX;bottom=INT_MIN;
        spacing=px*track;width=-spacing;
        runs([&](const std::wstring& r){
            const auto& tile=PirateUiText::Get(r,px,false,White,serif);
            width+=tile.advance+spacing;
            if(tile.inkBottom>tile.inkTop){
                top=std::min(top,tile.inkTop);bottom=std::max(bottom,tile.inkBottom);
            }
        });
        if(width<=limit*W()||attempt||px<=12)break;
        px=std::max(12,int(px*limit*W()/width));
    }
    const float scale=std::min(1.f,limit*W()/std::max(1.f,width));
    const float extent=width*scale/W();
    if(!paint||c.w<=.002f||top>=bottom)return extent;
    float cursor=x*W()-width*scale*anchor;
    const float row=roundf(y*H()-((top+bottom)*.5f+2.f)*scale);
    runs([&](const std::wstring& r){
        const auto& tile=PirateUiText::Get(r,px,false,White,serif);
        const float l=roundf(cursor-2*scale),w=tile.width*scale/W(),height=tile.height*scale/H();
        if(shadow){
            const float d=std::max(1.f,roundf(H()*.0014f));
            PirateRoundedPanel::Draw(tile.texture.Get(),l/W(),(row+d)/H(),w,height,0,{0,0,1,1},Dim(Depth,.8f*c.w));
        }
        PirateRoundedPanel::Draw(tile.texture.Get(),l/W(),row/H(),w,height,0,{0,0,1,1},c);
        cursor+=(tile.advance+spacing)*scale;
    });
    return extent;
}
inline float Span(const std::wstring& str,float h,float track=0){
    return Type(0,0,str,h,White,20,.5f,track,false,true,false);
}
inline std::vector<std::wstring> Lines(const std::wstring& str,float h,float width)
{
    // Dialogue and captions keep their breaks while the text is on screen.
    // Keeping measured lines only avoids retaining textures after a device reset.
    struct Layout{
        std::wstring copy;
        std::vector<std::wstring> rows;
        float size=0,width=0,clientX=0,clientY=0;
        int language=-1;
    };
    static Layout cache[8];
    static unsigned slot=0;
    for(const auto& layout:cache)if(layout.size==h && layout.width==width &&
        layout.language==int(g_gameLanguage) && layout.clientX==W() && layout.clientY==H() && layout.copy==str)
        return layout.rows;
    std::vector<std::wstring> rows;
    size_t i=0;
    while(i<str.size()){
        while(i<str.size()&&str[i]==L' ')++i;
        if(i==str.size())break;
        const auto nl=str.find(L'\n',i);
        size_t end=nl==str.npos?str.size():nl;
        if(end==i){++i;continue;}
        size_t hi=end,lo=i;
        while(lo<hi){
            const size_t m=(lo+hi+1)/2;
            if(Span(str.substr(i,m-i),h)<=width)lo=m;else hi=m-1;
        }
        size_t cut=std::max(lo,i+1);
        if(cut<end){
            const size_t blank=str.rfind(L' ',cut);
            if(blank!=str.npos && blank>i && (EN() || (blank-i)*4>(cut-i)*3))cut=blank;
            while(cut>i+1 && (wcschr(L"、。，．？！；：…」』）】〉》!?.,:;’”",str[cut]) ||
                wcschr(L"「『（【〈《‘“",str[cut-1]) || (str[cut]>=0xdc00 && str[cut]<=0xdfff)))--cut;
        }
        rows.push_back(str.substr(i,cut-i));i=cut;
    }
    cache[(slot++)%8]={str,rows,h,width,W(),H(),int(g_gameLanguage)};
    return rows;
}
} // namespace Quiet
