#pragma once

// Shared by mesh, water and atmosphere shaders. The simulation submits finite
// world-space segments; this shader never advances or retraces an ability.
inline constexpr const char* kAtmosphereCutShader = R"ACUT(
cbuffer AtmosphereCutConstants : register(b3)
{
    float4 atmosphereCutMeta;
    float4 atmosphereCutStartRadius[12];
    float4 atmosphereCutEndStrength[12];
    float4 atmosphereCutPreviousStartRadius[12];
    float4 atmosphereCutPreviousEndStrength[12];
    float4 atmosphereCutPreviousEye; // actual last rendered eye; append-only b3, 800 bytes
};

float AtmosphereCutDensityMasked(float3 worldPos, uint candidateMask)
{
  float removal = 0.0f;
  int count = min(12, max(0, (int)(atmosphereCutMeta.x + .5f)));
  [loop] for (int i = 0; i < count; ++i)
  {
    [branch] if (candidateMask == 0xffffffffu || (candidateMask & (1u << i)) != 0u)
    {
      float4 start = atmosphereCutStartRadius[i];
      float4 end = atmosphereCutEndStrength[i];
      float3 axis = end.xyz - start.xyz;
      float squareLength = dot(axis, axis);
      // Keep control flow structured when FXC inlines cloud/fog loops.
      float safeLength2 = max(squareLength, .0001f);
      float safeRadius = max(start.w, .001f);
      float axial = dot(worldPos - start.xyz, axis) / safeLength2;
      // These are the original positive segment/cap predicates. A point
      // outside either cap contributes exactly zero, so do not calculate its
      // radial distance or edge. Keep this point test independent of the ray
      // interval solver's parallel/tangent thresholds.
      bool insideCaps = squareLength >= .0001f && start.w > .001f && end.w > 0.0f &&
        axial > 0.0f && axial < 1.0f;
      [branch] if (insideCaps)
      {
        // End caps are clipped, not hemispheres extending behind the hit wall.
        float3 radial = worldPos - (start.xyz + axis * axial);
        float radius2 = safeRadius * safeRadius;
        float radial2 = dot(radial, radial);
        float valid = radial2 < radius2 ? 1.0f : 0.0f;
        // The old tail multiplies by this exact 0/1 mask. Skip only a zero
        // contribution; keep the full edge and cap formula for valid points.
        [branch] if (valid > 0.0f)
        {
          float along = axial * sqrt(safeLength2);
          float edge = .94f + .06f * sin(dot(radial, float3(.17f,.23f,.19f)) + along * .09f) *
            sin(dot(radial, float3(-.11f,.15f,.29f)) + along * .043f);
          radius2 *= edge * edge;
          float side = 1.0f - smoothstep(radius2 * .4225f, radius2, radial2);
          float feather = min(.18f, safeRadius * .45f * rsqrt(safeLength2));
          float caps = smoothstep(0.0f, feather, axial) * smoothstep(0.0f, feather, 1.0f - axial);
          removal = max(removal, side * caps * saturate(end.w) * valid);
        }
      }
    }
  }
  return 1.0f - saturate(removal);
}

float AtmosphereCutDensity(float3 worldPos)
{
    return AtmosphereCutDensityMasked(worldPos, 0xffffffffu);
}

bool AtmosphereCutRayInterval(float3 origin, float3 unitDirection, float distanceLimit,
    float4 start, float4 end, float padding, out float nearT, out float farT)
{
    nearT = 0.0f; farT = max(distanceLimit, 0.0f);
    float3 axis = end.xyz - start.xyz;
    float length2 = dot(axis, axis);
    if (length2 < .0001f || start.w <= .001f || end.w <= 0.0f || farT <= 0.0f) return false;
    float axisLength = sqrt(length2);
    axis /= axisLength;
    float3 relative = origin - start.xyz;
    float originAxis = dot(relative, axis), directionAxis = dot(unitDirection, axis);
    if (abs(directionAxis) < .000001f)
    {
        if (originAxis < -padding || originAxis > axisLength + padding) return false;
    }
    else
    {
        float a = (-padding - originAxis) / directionAxis;
        float b = (axisLength + padding - originAxis) / directionAxis;
        nearT = max(nearT, min(a, b)); farT = min(farT, max(a, b));
    }
    if (farT <= nearT) return false;
    float3 radialOrigin = relative - axis * originAxis;
    float3 radialDirection = unitDirection - axis * directionAxis;
    float radius = start.w + padding;
    float a = dot(radialDirection, radialDirection);
    float b = dot(radialOrigin, radialDirection);
    float c = dot(radialOrigin, radialOrigin) - radius * radius;
    if (a < .00000001f)
    {
        if (c > 0.0f) return false;
    }
    else
    {
        float discriminant = b * b - a * c;
        if (discriminant <= 0.0f) return false;
        float root = sqrt(discriminant);
        nearT = max(nearT, (-b - root) / a); farT = min(farT, (-b + root) / a);
    }
    return farT > nearT;
}

bool AtmosphereCutHistoryRay(float3 origin, float3 unitDirection, float distanceLimit)
{
    int count = min(12, max(0, (int)(atmosphereCutMeta.x + .5f)));
    int previousCount = min(12, max(0, (int)(atmosphereCutMeta.y + .5f)));
    bool found = false;
    float nearT = 0.0f, farT = 0.0f;
    // Retain early loop exit without returning from inside an inlined loop.
    [loop] for (int i = 0; i < count && !found; ++i)
    {
        float reach = min(distanceLimit, max(length(origin - atmosphereCutStartRadius[i].xyz),
            length(origin - atmosphereCutEndStrength[i].xyz)));
        float padding = max(2.0f, atmosphereCutStartRadius[i].w * .18f) +
            max(atmosphereCutMeta.z, 0.0f) + max(atmosphereCutMeta.w, 0.0f) * reach;
        found = found || AtmosphereCutRayInterval(origin, unitDirection, distanceLimit,
            atmosphereCutStartRadius[i], atmosphereCutEndStrength[i], padding, nearT, farT);
    }
    [loop] for (int j = 0; j < previousCount && !found; ++j)
    {
        float reach = min(distanceLimit, max(length(origin - atmosphereCutPreviousStartRadius[j].xyz),
            length(origin - atmosphereCutPreviousEndStrength[j].xyz)));
        float padding = max(2.0f, atmosphereCutPreviousStartRadius[j].w * .18f) +
            max(atmosphereCutMeta.z, 0.0f) + max(atmosphereCutMeta.w, 0.0f) * reach;
        found = found || AtmosphereCutRayInterval(origin, unitDirection, distanceLimit,
            atmosphereCutPreviousStartRadius[j], atmosphereCutPreviousEndStrength[j], padding, nearT, farT);
    }
    return found;
}

float AtmosphereCutHeightDensity(float y, float4 medium)
{
    float above = max(y - medium.x, 0.0f);
    // The unweighted integral specializes medium to zero. Its height branch
    // is inactive, but FXC still visits this smoothstep during inlining.
    float poolSpan = medium.z > 0.0f ? medium.z : 1.0f;
    return exp(-above / max(medium.y, .1f)) *
        (1.0f + medium.w * (1.0f - smoothstep(medium.x, medium.x + poolSpan, y)));
}

// Height primitive: constant below the base, integrated smooth pool, exact
// exponential above the pool. Four-point integration only spans the short pool.
float AtmosphereCutHeightPrimitive(float height, float4 medium)
{
    float x = height - medium.x;
    float mass = x * (1.0f + medium.w);
    [branch] if (x > 0.0f)
    {
        float upper = min(x, medium.z);
        float halfSpan = upper * .5f;
        float midpoint = medium.x + halfSpan;
        float2 pairMass = 0.0f;
        [loop] for (int sampleIndex = 0; sampleIndex < 4; ++sampleIndex)
        {
            float node = sampleIndex < 2 ? .861136312f : .339981044f;
            float side = (sampleIndex & 1) == 0 ? -1.0f : 1.0f;
            float density = AtmosphereCutHeightDensity(midpoint + halfSpan * node * side, medium);
            if (sampleIndex < 2) pairMass.x += density;
            else pairMass.y += density;
        }
        mass = halfSpan * (.347854845f * pairMass.x + .652145155f * pairMass.y);
        if (x > medium.z)
            mass += medium.y * (exp(-medium.z / medium.y) - exp(-x / medium.y));
    }
    return mass;
}

// Explicit components keep FXC from trying to unroll dynamic vector writes.
// Select values directly: a dot/mask sum could contaminate lanes with Inf/NaN.
float4 AtmosphereCutCacheStore(float4 bank, int component, float value)
{
    return float4(component == 0 ? value : bank.x, component == 1 ? value : bank.y,
        component == 2 ? value : bank.z, component == 3 ? value : bank.w);
}
float AtmosphereCutCacheLoad(float4 bank, int component)
{
    return component == 0 ? bank.x : (component == 1 ? bank.y :
        (component == 2 ? bank.z : bank.w));
}

// Integrate only finite intersections, subdivided at every segment boundary.
// The union is sampled once with max removal, never summed per beam segment.
// This also catches a narrow opening between the normal fog's coarse samples.
float AtmosphereCutRemovedMediumIntegral(float3 origin, float3 unitDirection,
    float startT, float endT, float rampStart, float rampEnd, float4 heightMedium)
{
    int count = min(12, max(0, (int)(atmosphereCutMeta.x + .5f)));
    bool heightBoundaries = heightMedium.y > 0.0f && abs(unitDirection.y) > .000001f;
    float heightDirection = heightBoundaries ? unitDirection.y : 1.0f;
    int maximumSpans = count > 0 ? count * 2 + (heightBoundaries ? 8 : 0) + 1 : 0;
    float safeRampEnd = rampEnd > rampStart ? rampEnd : rampStart + 1.0f;
    float cursor = startT;
    float removed = 0.0f;
    // Each ray/segment intersection is invariant across this integral's spans.
    // Cache the original clipped endpoints once, without a local array: three
    // float4 banks hold 12 intervals and a bit retains the original validity test.
    float4 cachedNear0 = 0.0f, cachedNear1 = 0.0f, cachedNear2 = 0.0f;
    float4 cachedFar0 = 0.0f, cachedFar1 = 0.0f, cachedFar2 = 0.0f;
    uint validIntervals = 0u;
    int intervalCount = startT < endT ? count : 0;
    [loop] for (int cutIndex = 0; cutIndex < intervalCount; ++cutIndex)
    {
        float nearT, farT;
        bool intersects = AtmosphereCutRayInterval(origin, unitDirection, endT,
            atmosphereCutStartRadius[cutIndex], atmosphereCutEndStrength[cutIndex], 0.0f, nearT, farT);
        nearT = max(nearT, startT);
        if (intersects && farT > nearT)
        {
            validIntervals |= 1u << cutIndex;
            int component = cutIndex & 3;
            if (cutIndex < 4) {
                cachedNear0 = AtmosphereCutCacheStore(cachedNear0, component, nearT);
                cachedFar0 = AtmosphereCutCacheStore(cachedFar0, component, farT);
            } else if (cutIndex < 8) {
                cachedNear1 = AtmosphereCutCacheStore(cachedNear1, component, nearT);
                cachedFar1 = AtmosphereCutCacheStore(cachedFar1, component, farT);
            } else {
                cachedNear2 = AtmosphereCutCacheStore(cachedNear2, component, nearT);
                cachedFar2 = AtmosphereCutCacheStore(cachedFar2, component, farT);
            }
        }
    }
    // Visit the same ordered near/far and height boundaries. Reuse endpoints
    // without changing the comparison order, quadrature nodes or density calls.
    [loop] for (int span = 0; span < maximumSpans && cursor < endT; ++span)
    {
        float nextT = endT;
        bool inside = false;
        [loop] for (int i = 0; i < count; ++i)
        {
            if ((validIntervals & (1u << i)) != 0u)
            {
                int component = i & 3;
                float nearT, farT;
                if (i < 4) {
                    nearT = AtmosphereCutCacheLoad(cachedNear0, component);
                    farT = AtmosphereCutCacheLoad(cachedFar0, component);
                } else if (i < 8) {
                    nearT = AtmosphereCutCacheLoad(cachedNear1, component);
                    farT = AtmosphereCutCacheLoad(cachedFar1, component);
                } else {
                    nearT = AtmosphereCutCacheLoad(cachedNear2, component);
                    farT = AtmosphereCutCacheLoad(cachedFar2, component);
                }
                if (nearT > cursor) nextT = min(nextT, nearT);
                if (farT > cursor) nextT = min(nextT, farT);
                inside = inside || (nearT <= cursor && farT > cursor);
            }
        }
        if (heightBoundaries)
        {
            // Keep all eight original boundaries and their comparison order,
            // without a further loop nested around the channel-density graph.
            float t = (heightMedium.x + 0.0f - origin.y) / heightDirection;
            if (t > cursor && t < nextT) nextT = t;
            t = (heightMedium.x + heightMedium.z - origin.y) / heightDirection;
            if (t > cursor && t < nextT) nextT = t;
            t = (heightMedium.x + heightMedium.y * .5f - origin.y) / heightDirection;
            if (t > cursor && t < nextT) nextT = t;
            t = (heightMedium.x + heightMedium.y - origin.y) / heightDirection;
            if (t > cursor && t < nextT) nextT = t;
            t = (heightMedium.x + heightMedium.y * 2.0f - origin.y) / heightDirection;
            if (t > cursor && t < nextT) nextT = t;
            t = (heightMedium.x + heightMedium.y * 4.0f - origin.y) / heightDirection;
            if (t > cursor && t < nextT) nextT = t;
            t = (heightMedium.x + heightMedium.y * 8.0f - origin.y) / heightDirection;
            if (t > cursor && t < nextT) nextT = t;
            t = (heightMedium.x + heightMedium.y * 12.0f - origin.y) / heightDirection;
            if (t > cursor && t < nextT) nextT = t;
        }
        float halfSpan = (nextT - cursor) * .5f;
        float midpoint = (nextT + cursor) * .5f;
        if (inside && halfSpan > .00001f)
        {
            float3 contributions = 0.0f;
            [loop] for (int sampleIndex = 0; sampleIndex < 3; ++sampleIndex)
            {
                float node = sampleIndex == 0 ? -.774596669f : (sampleIndex == 1 ? 0.0f : .774596669f);
                float sampleT = midpoint + halfSpan * node;
                float weight = (sampleIndex == 1 ? 8.0f : 5.0f) / 9.0f;
                if (rampEnd > rampStart) weight *= smoothstep(rampStart, safeRampEnd, sampleT);
                if (heightMedium.y > 0.0f)
                    weight *= AtmosphereCutHeightDensity(origin.y + unitDirection.y * sampleT, heightMedium);
                float contribution = (1.0f - AtmosphereCutDensity(origin + unitDirection * sampleT)) * weight;
                if (sampleIndex == 0) contributions.x = contribution;
                else if (sampleIndex == 1) contributions.y = contribution;
                else contributions.z = contribution;
            }
            removed += (contributions.x + contributions.y + contributions.z) * halfSpan;
        }
        cursor = nextT;
    }
    return max(removed, 0.0f);
}

float AtmosphereCutRemovedIntegral(float3 origin, float3 unitDirection,
    float startT, float endT, float rampStart, float rampEnd)
{
    return AtmosphereCutRemovedMediumIntegral(origin, unitDirection, startT, endT,
        rampStart, rampEnd, float4(0,0,0,0));
}

float AtmosphereCutSegmentDensity(float3 start, float3 end)
{
    float3 delta = end - start;
    float distance = length(delta);
    float residual = 1.0f;
    [branch] if (atmosphereCutMeta.x > .5f && distance > .0001f)
        residual = 1.0f - saturate(AtmosphereCutRemovedIntegral(start, delta / distance,
            0.0f, distance, 0.0f, 0.0f) / distance);
    return residual;
}

// Preserve this integral's operation order across its material/outline callers.
// FXC otherwise recursively reassociates its nested-loop result with consumers
// and overflows during optimization. No nodes, samples or fog terms are removed.
precise float AtmosphereCutHeightSegmentDensity(float3 start, float3 end, float4 medium)
{
    float3 delta = end - start;
    float distance = length(delta);
    float residual = 1.0f;
    [branch] if (atmosphereCutMeta.x >= .5f && distance > .0001f)
    {
        medium.y = max(medium.y, .1f); medium.z = max(medium.z, .1f);
        float mass = 0.0f;
        if (abs(delta.y) < .0001f)
            mass = AtmosphereCutHeightDensity((start.y + end.y) * .5f, medium) * distance;
        else
            mass = abs(AtmosphereCutHeightPrimitive(end.y, medium) - AtmosphereCutHeightPrimitive(start.y, medium)) * distance / abs(delta.y);
        [branch] if (mass > .0000001f)
        {
            float removed = AtmosphereCutRemovedMediumIntegral(start, delta / distance,
                0.0f, distance, 0.0f, 0.0f, medium);
            residual = 1.0f - saturate(removed / mass);
        }
    }
    return residual;
}

float AtmosphereCutOpacity(float opacity, float density)
{
    if (density >= 1.0f || opacity <= 0.0f) return opacity;
    return 1.0f - pow(max(1.0f - saturate(opacity), .000001f), saturate(density));
}
)ACUT";
