#pragma once

// Inside ShipWake, after WetWakeHull. Observe the resolved player waterline
// once per pressure-source tick (5 Hz); all existing foam, packets, random
// sequence, and ship support queries keep their original paths.
inline void EmitOceanInteractionContacts(const WetWakeHull& hull, const Pose& pose,
    XMFLOAT2 velocity, XMFLOAT2 current, float angularVelocity,double contactTime)
{
    if (hull.contacts.empty()) return;
    struct Patch
    {
        float width = 0, normalSpeedSquared = 0;
        XMFLOAT2 centroid{}, anchor{};
        float nearest = std::numeric_limits<float>::max();
    };
    std::array<Patch,2> patches{};
    const auto forEachFace = [&](auto&& visit) {
        for (size_t i = 0; i < hull.contacts.size(); ++i) {
            const auto& face = hull.contacts[i];
            const XMFLOAT2 relative{velocity.x-current.x + angularVelocity*(face.position.z-pose.p.z),
                velocity.y-current.y - angularVelocity*(face.position.x-pose.p.x)};
            const float normalSpeed = relative.x*face.normal.x + relative.y*face.normal.y;
            if (std::abs(normalSpeed) < 0.15f) continue;
            const float width = hull.edges[i].length * face.immersion * std::abs(normalSpeed) / Length(relative);
            if (width <= 0) continue;
            visit(patches[normalSpeed < 0], XMFLOAT2{face.position.x,face.position.z}, width, normalSpeed);
        }
    };
    forEachFace([](Patch& patch, XMFLOAT2 point, float width, float normalSpeed) {
        patch.width += width;
        patch.centroid.x += width * point.x;
        patch.centroid.y += width * point.y;
        patch.normalSpeedSquared += width * normalSpeed * normalSpeed;
    });
    for (auto& patch : patches) if (patch.width > 0) {
        patch.centroid.x /= patch.width;
        patch.centroid.y /= patch.width;
    }
    // A centroid can lie in a dry gap while rolling or pitching. Anchor each
    // input on an actually immersed face nearest to its flux-weighted centre.
    forEachFace([](Patch& patch, XMFLOAT2 point, float, float) {
        const float dx = point.x-patch.centroid.x, dz = point.y-patch.centroid.y;
        const float distance = dx*dx + dz*dz;
        if (distance < patch.nearest) { patch.nearest = distance; patch.anchor = point; }
    });
    constexpr float metre = PirateCloudAltitude::WorldUnitsPerMetre;
    for (int i = 0; i < 2; ++i) {
        const auto& patch = patches[i];
        if (patch.width <= 0) continue;
        const float beamMetres = patch.width / metre;
        const float radiusMetres = std::clamp(beamMetres*0.35f,0.75f,2.75f);
        // Normal-flow dynamic head in metres, limited for a visual-only
        // pressure perturbation. Wetted projected width fades partial contact.
        const float speed2 = patch.normalSpeedSquared / (patch.width * metre * metre);
        const float heightMetres = std::min(0.18f,speed2 * (0.1f/(2*9.81f))) * Clamp01(beamMetres/2.0f);
        const float signedHeight=i==0 ? heightMetres : -heightMetres;
        const bool accepted=OceanInteractionV2Controls::followTurningWake ?
            OceanInteractionV2::AddSweptShipImpulse(patch.anchor,radiusMetres,signedHeight,i,contactTime) :
            OceanInteractionV2::AddImpulse(patch.anchor,radiusMetres,signedHeight);
        if (accepted) {
            if (i == 0) ++OceanInteractionV2Controls::bowImpulses;
            else ++OceanInteractionV2Controls::sternImpulses;
        }
    }
}
