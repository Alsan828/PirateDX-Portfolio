#pragma once
#include <algorithm>
// Workspace 85v exact original helpers. No native input permission is created.
// Game must reference actual original globals/audio/HWND, never a copied state.
namespace PirateRender
{
template<class Game,class Point>
inline bool OriginalMenuMusicPlayerHit85vCpu(Game& game,const Point& point)
{
    const auto bounds=game.Layout().Bounds();
    return game.Visible() && game.HitRect(point,bounds.x,bounds.y,bounds.w,bounds.h);
}

template<class Game,class Point>
inline bool OriginalMenuMusicMinimizeButtonHit85vCpu(Game& game,const Point& point)
{
    const auto bounds=game.Layout().Toggle();
    return game.HitRect(point,bounds.x,bounds.y,bounds.w,bounds.h);
}

template<class Game,class Point>
inline bool OriginalMenuMusicDragHandleHit85vCpu(Game& game,const Point& point)
{
    const auto layout=game.Layout();
    const auto bounds=layout.DragHandle();
    return !layout.compact && game.HitRect(point,bounds.x,bounds.y,bounds.w,bounds.h);
}

template<class Game,class Point>
inline bool ProduceOriginalMenuMusicControlClick85vCpu(Game& game,const Point& point)
{
    if (!game.Visible())
    {
        return false;
    }
    const auto layout = game.Layout();
    if (OriginalMenuMusicMinimizeButtonHit85vCpu(game,point))
    {
        game.Click();
        game.Audio().menuMusicPlayerMinimized = !game.Audio().menuMusicPlayerMinimized;
        game.Audio().menuMusicPlayerLeft=layout.left;
        game.Audio().menuMusicPlayerTop=layout.top+layout.height-game.Layout().height;
        game.ClampPosition();
        return true;
    }
    if (layout.compact)
    {
        return false;
    }
    for(int index=0;index<5;++index)
    {
        const auto button=layout.Control(index);
        if(!game.HitRect(point,button.x,button.y,button.w,button.h))continue;
        game.Click();
        switch(index)
        {
        case 0: game.Cycle(-1); break;
        case 1: game.SetPaused(!game.Audio().menuMusicPaused); break;
        case 2: game.Cycle(1); break;
        default:
            game.State().musicVolume=std::clamp(game.State().musicVolume+(index==3?-.10f:.10f),0.f,1.f);
            game.UpdateAudio(.08f);
            break;
        }
        return true;
    }
    return false;
}

template<class Game,class Window,class Point>
inline void ProduceOriginalMenuMusicBeginPointer85vCpu(Game& game,Window hwnd,const Point& point)
{
    if (!OriginalMenuMusicPlayerHit85vCpu(game,point))
    {
        return;
    }
    game.PointerDown() = true;
    if (OriginalMenuMusicDragHandleHit85vCpu(game,point))
    {
        const auto layout = game.Layout();
        game.Dragging() = true;
        game.DragOffset() = {point.x - layout.left, point.y - layout.top};
        game.SetCapture(hwnd);
    }
}

template<class Game,class Window,class Point>
inline void ProduceOriginalMenuMusicUpdatePointer85vCpu(Game& game,Window hwnd,const Point& point)
{
    if (!game.Dragging())
    {
        return;
    }
    game.Audio().menuMusicPlayerLeft = point.x - game.DragOffset().x;
    game.Audio().menuMusicPlayerTop = point.y - game.DragOffset().y;
    game.ClampPosition();
    game.Invalidate(hwnd);
}

template<class Game,class Point>
inline bool ProduceOriginalMenuMusicEndPointer85vCpu(Game& game,const Point& point)
{
    if (!game.PointerDown())
    {
        return false;
    }
    game.PointerDown() = false;
    if (game.Dragging())
    {
        game.Dragging() = false;
        game.ReleaseCapture();
    }
    (void)point;
    return true;
}

}
