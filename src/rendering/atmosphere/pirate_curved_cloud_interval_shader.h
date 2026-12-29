#pragma once

// Included only by the atmosphere composite/trace program. Water and meshes
// retain their own world-curvature transform.
inline constexpr const char* kCurvedCloudIntervalShader = R"CCINTERVAL(
// The post-process buffer is declared later in the assembled shader.
float CloudPhysicalUnitsPerMetre();
float CloudPlanetRadius()
{
    return 6371000.0f*CloudPhysicalUnitsPerMetre();
}
float CloudPlanetRenderHeight(float altitude,float2 offset,float radius)
{
    // Local tangent coordinates. Rationalize sqrt((R+h)^2-r^2)-R
    // to preserve small changes in altitude at the sea and the horizon.
    float shell=radius+altitude;
    float square=dot(offset,offset);
    float vertical=sqrt(max(shell*shell-square,0.0f));
    return altitude-square/max(shell+vertical,.001f);
}
float CloudPlanetPhysicalHeight(float height,float2 offset,float radius)
{
    float vertical=radius+height;
    float square=dot(offset,offset);
    return height+square/max(sqrt(vertical*vertical+square)+vertical,.001f);
}
float3 CloudCurvatureRenderPoint(float3 physicalWorld)
{
    if(WorldCurvatureEnabled())
    {
        if(CloudPhysicalUnitsPerMetre()>0.0f)
            physicalWorld.y=CloudPlanetRenderHeight(physicalWorld.y,physicalWorld.xz-curvatureEyeEnabled.xz,CloudPlanetRadius());
        else physicalWorld.y-=WorldCurvatureRadialDrop(physicalWorld,curvatureEyeEnabled.xyz);
    }
    return physicalWorld;
}
float3 CloudCurvaturePhysicalPoint(float3 renderedWorld)
{
    if(WorldCurvatureEnabled())
    {
        if(CloudPhysicalUnitsPerMetre()>0.0f)
            renderedWorld.y=CloudPlanetPhysicalHeight(renderedWorld.y,renderedWorld.xz-curvatureEyeEnabled.xz,CloudPlanetRadius());
        else renderedWorld.y+=WorldCurvatureRadialDrop(renderedWorld,curvatureEyeEnabled.xyz);
    }
    return renderedWorld;
}
float3 CloudCurvaturePreviousRenderPoint(float3 physicalWorld)
{
    if(curvaturePreviousEyeEnabled.w>.5f)
    {
        if(CloudPhysicalUnitsPerMetre()>0.0f)
            physicalWorld.y=CloudPlanetRenderHeight(physicalWorld.y,physicalWorld.xz-curvaturePreviousEyeEnabled.xz,CloudPlanetRadius());
        else physicalWorld.y-=WorldCurvatureRadialDrop(physicalWorld,curvaturePreviousEyeEnabled.xyz);
    }
    return physicalWorld;
}
float4 CloudCurvaturePreviousClip(float3 physicalWorld)
{
    return mul(float4(CloudCurvaturePreviousRenderPoint(physicalWorld),1),curvaturePreviousViewProjection);
}
float3 CloudCurvatureEffectPoint(float3 physicalCloudPoint)
{
    // Shared channels and local beams follow the entity display map. Query
    // their physical domain at this cloud sample's actual displayed point.
    return WorldCurvaturePhysicalPoint(CloudCurvatureRenderPoint(physicalCloudPoint));
}
float2 CloudCurveScale(float2 range,float scale)
{
    float2 value=range*scale;
    return float2(min(value.x,value.y),max(value.x,value.y));
}
float2 CloudCurveProduct(float2 a,float2 b)
{
    float4 product=float4(a.x*b.x,a.x*b.y,a.y*b.x,a.y*b.y);
    return float2(min(min(product.x,product.y),min(product.z,product.w)),
        max(max(product.x,product.y),max(product.z,product.w)));
}
float2 CloudCurveSquare(float2 range)
{
    float2 square=range*range;
    return float2(range.x<=0.0f && range.y>=0.0f ? 0.0f : min(square.x,square.y),max(square.x,square.y));
}
float2 CloudCurveLinear(float origin,float direction,float2 distance)
{
    return origin+CloudCurveScale(distance,direction);
}
bool CloudPlanetShellRoots(float3 origin,float3 ray,float altitude,out float2 roots)
{
    float radius=CloudPlanetRadius();
    float2 offset=origin.xz-curvatureEyeEnabled.xz;
    float a=dot(ray,ray);
    float b=dot(offset,ray.xz)+(radius+origin.y)*ray.y;
    // Factor differences of squared radii before rounding to float32.
    float c=dot(offset,offset)+(origin.y-altitude)*(2.0f*radius+origin.y+altitude);
    float discriminant=b*b-a*c;
    float error=(b*b+abs(a*c))*2.4e-7f;
    roots=0.0f;
    if(a<=1e-16f || discriminant < -error) return false;
    if(discriminant<=0.0f) {roots=-b/a;return true;}
    float s=sqrt(discriminant);
    float q=-b-(b<0.0f ? -s : s);
    if(abs(q)<1e-14f) {roots=-b/a;return true;}
    // Compute the small root from the product. (-b+s)/a loses it on
    // near-vertical rays from just above or below the sheet.
    float t0=q/a,t1=c/q;
    roots=float2(min(t0,t1),max(t0,t1));
    return true;
}
float2 CloudCurvePhysicalHeightBounds(float3 origin,float3 ray,float2 distance)
{
    float2 height=CloudCurveLinear(origin.y,ray.y,distance);
    if(!WorldCurvatureEnabled()) return height;
    float2 offset=origin.xz-curvatureEyeEnabled.xz;
    if(CloudPhysicalUnitsPerMetre()>0.0f)
    {
        float radius=CloudPlanetRadius();
        float nearT=clamp(-(dot(offset,ray.xz)+(radius+origin.y)*ray.y)/max(dot(ray,ray),1e-16f),distance.x,distance.y);
        float low=CloudPlanetPhysicalHeight(origin.y+ray.y*nearT,offset+ray.xz*nearT,radius);
        float high=max(CloudPlanetPhysicalHeight(origin.y+ray.y*distance.x,offset+ray.xz*distance.x,radius),
            CloudPlanetPhysicalHeight(origin.y+ray.y*distance.y,offset+ray.xz*distance.y,radius));
        float slack=.004f+(max(abs(low),abs(high))+distance.y)*1e-6f;
        return float2(low-slack,high+slack);
    }
    float squareRate=dot(ray.xz,ray.xz);
    float closest=clamp(-dot(offset,ray.xz)/max(squareRate,1e-20f),distance.x,distance.y);
    float nearRadius=length(offset+ray.xz*closest);
    float radiusA=length(offset+ray.xz*distance.x);
    float radiusB=length(offset+ray.xz*distance.y);
    float nearBeyond=max(nearRadius-70.0f,0.0f);
    float2 beyond=max(float2(radiusA,radiusB)-70.0f,0.0f);
    float2 endpointHeight=origin.y+ray.y*distance+beyond*beyond/32000.0f;
    // max(length(offset+t*ray.xz)-70,0)^2 is convex. Its minimum radius
    // gives a conservative lower bound; the maximum height is at an endpoint.
    // This also covers an arbitrary origin, vertical rays and tangent shells.
    height=float2(height.x+nearBeyond*nearBeyond/32000.0f,
        max(endpointHeight.x,endpointHeight.y));
    if(!all(isfinite(height))) return float2(-1e30f,1e30f);
    float padding=.01f+(max(abs(height.x),abs(height.y))+length(origin)+distance.y)*.00002f;
    return height+float2(-padding,padding);
}
bool CloudCurveIntervalMayMeet(float3 origin,float3 ray,float2 distance,float2 slab)
{
    float2 height=CloudCurvePhysicalHeightBounds(origin,ray,distance);
    return height.y>=slab.x && height.x<=slab.y;
}
float2 WorldCurvatureCloudViewInterval(float3 origin,float3 ray,float2 slab,float limit)
{
    if(limit<=0.0f || slab.y<=slab.x) return float2(0,0);
    if(!WorldCurvatureEnabled())
    {
        if(abs(ray.y)<.00001f) return origin.y>=slab.x && origin.y<slab.y ? float2(0,limit) : float2(0,0);
        float2 hit=(slab-origin.y)/ray.y;
        return float2(max(min(hit.x,hit.y),0.0f),min(max(hit.x,hit.y),limit));
    }
    if(CloudPhysicalUnitsPerMetre()>0.0f)
    {
        float2 outer,inner;
        if(!CloudPlanetShellRoots(origin,ray,slab.y,outer)) return float2(0,0);
        float enter=max(outer.x,0.0f),leave=min(outer.y,limit);
        if(CloudPlanetShellRoots(origin,ray,slab.x,inner))
        {
            // When both portions of the shell are visible, retain both in
            // the interval. A sole portion may end or begin on the inner shell.
            if(enter>=inner.x && enter<inner.y) enter=inner.y;
            if(leave>inner.x && leave<=inner.y) leave=inner.x;
        }
        return leave>enter ? float2(enter,leave) : float2(0,0);
    }
    if(!CloudCurveIntervalMayMeet(origin,ray,float2(0,limit),slab)) return float2(0,0);
    // Each search only discards an entire prefix/suffix after its height bound
    // proves it misses. A false-positive bound merely leaves a wider interval.
    // Both visits to a curved shell therefore remain inside this outer range.
    float2 first=float2(0,limit),last=first;
    float target=max(2.0f,(slab.y-slab.x)*.125f);
    int levels=clamp((int)ceil(log2(max(limit/target,1.0f))),6,12);
    [loop] for(int level=0;level<levels;++level)
    {
        float middle=(first.x+first.y)*.5f;
        if(CloudCurveIntervalMayMeet(origin,ray,float2(first.x,middle),slab)) first.y=middle;
        else first.x=middle;
        middle=(last.x+last.y)*.5f;
        if(CloudCurveIntervalMayMeet(origin,ray,float2(middle,last.y),slab)) last.x=middle;
        else last.y=middle;
    }
    return float2(first.x,max(first.x,last.y));
}
float CloudMetricShellDistanceInOrder(float3 origin,float3 ray,float altitude,float limit,bool farthest)
{
    if(limit<=0.0f) return -1.0f;
    if(!WorldCurvatureEnabled())
    {
        if(abs(ray.y)<.00001f) return -1.0f;
        float distance=(altitude-origin.y)/ray.y;
        return distance>=0.0f && distance<=limit ? distance : -1.0f;
    }
    float2 roots;
    if(!CloudPlanetShellRoots(origin,ray,altitude,roots)) return -1.0f;
    float first=farthest?roots.y:roots.x,second=farthest?roots.x:roots.y;
    if(first>=0.0f && first<=limit) return first;
    return second>=0.0f && second<=limit ? second : -1.0f;
}
float CloudCurveShellDistanceInOrder(float3 origin,float3 ray,float altitude,float limit,bool farthest)
{
    if(limit<=0.0f) return -1.0f;
    if(!WorldCurvatureEnabled() || CloudPhysicalUnitsPerMetre()>0.0f)
        return CloudMetricShellDistanceInOrder(origin,ray,altitude,limit,farthest);
    // A sub-metre shell makes a tangent intersection well-defined. Search in
    // original camera-ray t, in either order. Actual heights, never an uncertain
    // bound alone, choose a hit. Radial height is convex, so opposite endpoint
    // signs bracket exactly one crossing and can be refined immediately.
    const float thickness=.5f;
    float2 stack[16];int depths[16];int pending=1;
    stack[0]=float2(0,limit);depths[0]=0;
    // Depth 14 bounds the complete traversal to 32767 nodes. Do not stop at
    // an unrelated work quota while potentially intersecting nodes remain.
    [loop] while(pending>0)
    {
        --pending;
        float2 interval=stack[pending];int level=depths[pending];
        float2 height=CloudCurvePhysicalHeightBounds(origin,ray,interval);
        if(height.y<altitude-thickness || height.x>altitude+thickness) continue;
        float a=CloudCurvaturePhysicalPoint(origin+ray*interval.x).y-altitude;
        float b=CloudCurvaturePhysicalPoint(origin+ray*interval.y).y-altitude;
        if(!farthest && abs(a)<=thickness) return interval.x;
        if(farthest && abs(b)<=thickness) return interval.y;
        if(a*b<0.0f)
        {
            float2 bracket=interval;
            float bracketStart=a;
            [loop] for(int refine=0;refine<16;++refine)
            {
                float middle=(bracket.x+bracket.y)*.5f;
                float value=CloudCurvaturePhysicalPoint(origin+ray*middle).y-altitude;
                if((value<0.0f)==(bracketStart<0.0f)) {bracket.x=middle;bracketStart=value;}
                else bracket.y=middle;
            }
            float resolved=(bracket.x+bracket.y)*.5f;
            float residual=CloudCurvaturePhysicalPoint(origin+ray*resolved).y-altitude;
            if(abs(residual)<=thickness) return resolved;
            // Float resolution or a very steep ray can leave a wide height
            // residual. Continue the bounded subdivision instead of claiming
            // a surface hit at a point outside the supported thin shell.
        }
        float middle=(interval.x+interval.y)*.5f;
        if(level>=14 || interval.y-interval.x<=.125f)
        {
            float value=CloudCurvaturePhysicalPoint(origin+ray*middle).y-altitude;
            if(abs(value)<=thickness) return middle;
            if(!farthest && abs(b)<=thickness) return interval.y;
            if(farthest && abs(a)<=thickness) return interval.x;
            continue;
        }
        // DFS needs at most depth+1 slots. Push the opposite half first, so
        // the requested end owns the next crossing even when there are two.
        stack[pending]=farthest ? float2(interval.x,middle) : float2(middle,interval.y);
        depths[pending]=level+1;++pending;
        stack[pending]=farthest ? float2(middle,interval.y) : float2(interval.x,middle);
        depths[pending]=level+1;++pending;
    }
    return -1.0f;
}
float WorldCurvatureCloudShellDistance(float3 origin,float3 ray,float altitude,float limit)
{
    return CloudCurveShellDistanceInOrder(origin,ray,altitude,limit,false);
}
float WorldCurvatureCloudShellLastDistance(float3 origin,float3 ray,float altitude,float limit)
{
    return CloudCurveShellDistanceInOrder(origin,ray,altitude,limit,true);
}
)CCINTERVAL";
