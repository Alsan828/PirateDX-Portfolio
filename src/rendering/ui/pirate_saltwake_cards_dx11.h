#pragma once

// Idle information surfaces use their fill and spacing. Controls get a thin
// brass edge, and selection/alerts still have their own visible mark.
namespace SaltwakeCard
{
enum class Stock : unsigned { Midnight, Indigo, Slate, Selected, Hovered, Disabled, Pressed };
inline Stock StockFromMesh(const RenderMesh& mesh)
{
    const auto id=mesh.vertexBuffer.Get();
    if(id==g_hudKeyActiveMesh.vertexBuffer.Get())return Stock::Selected;
    if(id==g_hudDarkMesh.vertexBuffer.Get())return Stock::Midnight;
    if(id==g_hudPanelRaisedMesh.vertexBuffer.Get()||id==g_hudGridCellMesh.vertexBuffer.Get())return Stock::Slate;
    if(id==g_hudGridDisabledMesh.vertexBuffer.Get())return Stock::Disabled;
    return Stock::Indigo;
}
inline void Draw(float x,float y,float w,float h,Stock stock,const RenderMesh& edge,bool button=false)
{
    if(w<=0||h<=0)return;
    using namespace Quiet;
    const auto k=edge.vertexBuffer.Get();
    const bool alert=k==g_hudEnemyMesh.vertexBuffer.Get();
    const bool selected=stock==Stock::Selected||k==g_hudKeyActiveMesh.vertexBuffer.Get();
    const bool hot=stock==Stock::Hovered||stock==Stock::Pressed;
    const bool disabled=stock==Stock::Disabled;
    const bool veil=!button && (stock==Stock::Midnight||h>.12f);
    if(button){
        const auto tone=alert?Rust:Gold;
        if(!disabled && (hot||selected))
            Halo(x+w*.5f,y+h*.5f,w*1.43f,h*1.66f,Dim(tone,stock==Stock::Pressed?.31f:hot?.19f:.10f));
        const float span=hot?w*.79f:selected?w*.56f:w*.32f;
        Rule(x+(w-span)*.5f,y+h-.002f,span,Dim(tone,disabled?.12f:hot?.9f:selected?.78f:.31f),hot?.00165f:.001f);
    }else{
        Wash(x,y,w,h,veil?Dim(Depth,.944f):disabled?Dim(Depth,.52f):hot||selected?Mix(Indigo,Gold,.16f):Dim(Indigo,.89f));
        if(veil&&w>.13f)Rule(x,y,w,Dim(Gold,.36f));
        if(selected||hot||alert){
            const float span=w*.61f;
            Rule(x+(w-span)*.5f,y+h-.001f,span,Dim(alert?Rust:Gold,.91f),.002f);
        }
    }
}
}
