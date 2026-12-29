// Included locally during DX11 shader construction. Only the two material
// programs used by the solid fleet need this fragment. Keep the base mesh,
// character, water, town and depth programs byte-for-byte compatible.
const auto applyShipShelter=[&](std::string& shader){
    constexpr std::string_view skyAnchor="    visibility *= CloudShadowAt(input.worldPosition);";
    const auto access=shader.find(skyAnchor);
    const auto color=shader.find(castAnchor);
    if(access==std::string::npos || color==std::string::npos || access>=color ||
       shader.find(skyAnchor,access+1)!=std::string::npos || shader.find(castAnchor,color+1)!=std::string::npos)
        throw std::runtime_error("Fleet light shader anchors changed.");
    shader.insert(color+castAnchor.size(),R"SHADE(
    [branch] if(input.flags.y < -34.95f && input.flags.y > -35.05f){
        // Keep sun visibility separate from cloud cover. CSM follows the
        // live wheel and cloth. The short-range term only shelters sky fill.
        float shelter=saturate(-input.flags.x);
        float facing=dot(normal,lightDir);
        float horizon=1.f-smoothstep(-.50f,.34f,facing);
        float overhang=1.f-smoothstep(-.64f,.18f,normal.y);
        float shaded=max(sunOcclusion,horizon*sceneLightingParams.y*.51f);
        float fade=saturate(1.f-nightAmount*.62f);
        float3 skyLoss=float3(.48f,.439f,.385f)*shelter;
        skyLoss+=float3(.26f,.209f,.142f)*shaded*fade;
        skyLoss+=float3(.112f,.099f,.079f)*overhang;
        // Water bounce, direct reflections and lantern emissions retain
        // their independent paths, including the hull's reflected sunlight.
        color-=ambientDiffuse*min(.72f.xxx,skyLoss);
        color-=ambientSpecular*(.34f*shelter+.155f*shaded);
    }
)SHADE");
    shader.insert(access,"    float sunOcclusion = saturate(1.f-visibility);\n");
};
