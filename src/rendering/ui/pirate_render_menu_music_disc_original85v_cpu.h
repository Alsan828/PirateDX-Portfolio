#pragma once
// Exact CPU-only original BuildMenuSceneAssets disc recipe. This template has
// no shop/HUD/business include: geometry startup must not pull late Game-TU
// input/world dependencies through the shared music drawing header.
namespace PirateRender
{
template<class Mesh,class Geometry>
inline Mesh BuildOriginalMenuMusicDisc85vCpu(Geometry& geometry)
{
    Mesh disc;
    geometry.AddDiscRing(disc, 0.0f, 0.20f, geometry.Color(0.92f, 0.56f, 0.14f), 1.0f, geometry.Color(0.52f, 0.22f, 0.07f), 1.0f, 48);
    geometry.AddDiscRing(disc, 0.20f, 0.88f, geometry.Color(0.10f, 0.12f, 0.14f), 1.0f, geometry.Color(0.025f, 0.030f, 0.036f), 1.0f, 64);
    geometry.AddDiscRing(disc, 0.88f, 1.0f, geometry.Color(0.36f, 0.39f, 0.42f), 1.0f, geometry.Color(0.12f, 0.14f, 0.16f), 1.0f, 64);
    disc.collisionBoxes.clear();
    return disc;
}
}
