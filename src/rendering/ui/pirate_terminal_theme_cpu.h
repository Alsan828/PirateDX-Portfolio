#pragma once
#include <algorithm>
#include <cmath>
#include <initializer_list>

// Authored, resolution-independent fleet and creature insignia. Rect emitters
// work in the native UI and retained CPU producers without a new texture/shader.
namespace PirateUi
{
enum class Crest { Fleet, Depth, Sky, Anchor };
struct CrestPoint { float x,y; };

// Continuous vector strokes, never a bitmap or font-symbol substitution.
// Emit a bounded immutable triangle list once per device/ink combination.
template<class Emit>
inline void TerminalCrestGeometry(Crest kind,Emit&& emit)
{
    const auto polygon=[&](std::initializer_list<CrestPoint> points){
        const auto* p=points.begin();for(size_t i=1;i+1<points.size();++i)emit(p[0],p[i],p[i+1]);
    };
    const auto stroke=[&](std::initializer_list<CrestPoint> points,float weight=.025f){
        const auto* p=points.begin();
        for(size_t i=1;i<points.size();++i){
            const float dx=p[i].x-p[i-1].x,dy=p[i].y-p[i-1].y;
            const float d=std::sqrt(dx*dx+dy*dy);if(d<.0001f)continue;
            const float nx=-dy/d*weight*.5f,ny=dx/d*weight*.5f;
            polygon({{p[i-1].x+nx,p[i-1].y+ny},{p[i].x+nx,p[i].y+ny},
                {p[i].x-nx,p[i].y-ny},{p[i-1].x-nx,p[i-1].y-ny}});
        }
    };
    if(kind==Crest::Fleet){
        stroke({{.12f,.04f},{.12f,.94f}},.035f);
        stroke({{.06f,.94f},{.27f,.94f}},.025f);
        stroke({{.14f,.10f},{.34f,.06f},{.58f,.11f},{.90f,.08f},{.81f,.30f},
            {.88f,.53f},{.61f,.56f},{.38f,.50f},{.14f,.55f}},.025f);
        stroke({{.37f,.26f},{.43f,.20f},{.56f,.18f},{.68f,.23f},{.72f,.33f},
            {.67f,.40f},{.63f,.42f},{.62f,.48f},{.47f,.48f},{.46f,.41f},
            {.39f,.38f},{.37f,.26f}},.024f);
        polygon({{.43f,.29f},{.51f,.31f},{.48f,.36f},{.43f,.34f}});
        polygon({{.58f,.31f},{.66f,.29f},{.66f,.34f},{.61f,.36f}});
        polygon({{.55f,.36f},{.58f,.40f},{.52f,.40f}});
        stroke({{.53f,.43f},{.53f,.48f}},.012f);stroke({{.57f,.43f},{.57f,.48f}},.012f);
        stroke({{.36f,.66f},{.73f,.89f}},.035f);stroke({{.73f,.66f},{.36f,.89f}},.035f);
        stroke({{.34f,.63f},{.40f,.64f}},.035f);stroke({{.70f,.91f},{.76f,.92f}},.035f);
        stroke({{.70f,.64f},{.76f,.63f}},.035f);stroke({{.34f,.92f},{.40f,.91f}},.035f);
    }else if(kind==Crest::Depth){
        stroke({{.13f,.08f},{.28f,.31f},{.23f,.45f},{.29f,.66f},{.50f,.90f},
            {.71f,.66f},{.77f,.45f},{.72f,.31f},{.87f,.08f}},.035f);
        stroke({{.29f,.31f},{.41f,.22f},{.50f,.28f},{.59f,.22f},{.71f,.31f}},.030f);
        polygon({{.30f,.38f},{.44f,.44f},{.37f,.48f}});
        polygon({{.70f,.38f},{.56f,.44f},{.63f,.48f}});
        stroke({{.30f,.56f},{.40f,.73f},{.50f,.80f},{.60f,.73f},{.70f,.56f}},.024f);
        polygon({{.30f,.54f},{.37f,.55f},{.40f,.68f}});
        polygon({{.70f,.54f},{.63f,.55f},{.60f,.68f}});
        polygon({{.44f,.77f},{.47f,.66f},{.50f,.80f}});
        polygon({{.56f,.77f},{.53f,.66f},{.50f,.80f}});
        stroke({{.20f,.51f},{.09f,.42f},{.03f,.45f},{.03f,.58f},{.13f,.74f},{.11f,.85f},{.03f,.88f}},.024f);
        stroke({{.80f,.51f},{.91f,.42f},{.97f,.45f},{.97f,.58f},{.87f,.74f},{.89f,.85f},{.97f,.88f}},.024f);
        stroke({{.16f,.36f},{.07f,.30f}},.018f);stroke({{.84f,.36f},{.93f,.30f}},.018f);
    }else if(kind==Crest::Sky){
        polygon({{.49f,.06f},{.54f,.23f},{.52f,.72f},{.50f,.94f},{.47f,.72f},{.46f,.23f}});
        polygon({{.44f,.34f},{.06f,.12f},{.18f,.38f},{.42f,.55f}});
        polygon({{.56f,.34f},{.94f,.12f},{.82f,.38f},{.58f,.55f}});
        stroke({{.05f,.12f},{.16f,.44f},{.37f,.61f},{.43f,.77f}},.022f);
        stroke({{.95f,.12f},{.84f,.44f},{.63f,.61f},{.57f,.77f}},.022f);
        polygon({{.45f,.62f},{.33f,.72f},{.46f,.71f}});polygon({{.55f,.62f},{.67f,.72f},{.54f,.71f}});
    }else{
        stroke({{.50f,.08f},{.58f,.12f},{.61f,.20f},{.57f,.28f},{.50f,.31f},
            {.43f,.28f},{.39f,.20f},{.42f,.12f},{.50f,.08f}},.025f);
        stroke({{.50f,.31f},{.50f,.87f}},.035f);stroke({{.25f,.39f},{.75f,.39f}},.030f);
        stroke({{.12f,.62f},{.20f,.75f},{.34f,.85f},{.50f,.89f},{.66f,.85f},{.80f,.75f},{.88f,.62f}},.035f);
        polygon({{.12f,.62f},{.10f,.76f},{.24f,.67f}});polygon({{.88f,.62f},{.90f,.76f},{.76f,.67f}});
        polygon({{.46f,.88f},{.50f,.96f},{.54f,.88f}});
    }
}

template<class Quad>
inline void TerminalPanel(float x,float y,float w,float h,float cx,float cy,Quad&& quad)
{
    cx=std::min(cx,w*.15f);cy=std::min(cy,h*.15f);
    quad(x,y,w-cx,h-cy);
    quad(x+w-cx,y+cy,cx,h-cy*2.f);
    quad(x+cx,y+h-cy,w-cx,cy);
    // Four short steps describe each clipped corner at a sub-pixel UI scale.
    for(int i=0;i<4;++i){
        const float q=(float(i)+.5f)/4.f;
        quad(x+w-cx,y+cy*float(i)/4.f,cx*q,cy/4.f);
        quad(x+cx*(1.f-q),y+h-cy+cy*float(i)/4.f,cx*q,cy/4.f);
    }
}
}
