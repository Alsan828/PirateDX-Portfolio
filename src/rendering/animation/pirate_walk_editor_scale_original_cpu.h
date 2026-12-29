#pragma once
#include <stdexcept>
// Original walk classification and prop scale math, included at ApplyEditorScale.
// This owns only the two actually consumed FP editor size/shape values.
struct EditorScaleInputOriginalCpu final
{
    float size;
    XMFLOAT3 shape;
    explicit EditorScaleInputOriginalCpu(const EditorTweak& original)
        : size(original.size), shape(original.shape) {}
};
struct EditorScaleDefaultSourcesCpu final
{
    const EditorTweak& Tweak(EditorTarget target) const {return ConstEditorTweakFor(target);}
};
template<class InputValues>
struct FirstPersonEditorScaleOwnedSourcesCpu final
{
    const InputValues& inputs;
    const EditorScaleInputOriginalCpu& Tweak(EditorTarget target) const
    {
        switch(target) {
        case EditorTarget::MeleeWeapon:return inputs.originalMeleeEditorScale;
        case EditorTarget::RangedWeapon:return inputs.originalRangedEditorScale;
        default:throw std::runtime_error("Private FP Missing uncaptured editor-scale target.");
        }
    }
};
template<class Sources>
XMFLOAT3 ApplyEditorScaleOriginalCpu(const XMFLOAT3& baseScale, EditorTarget target, const Sources& sources)
{
    // Captain and crew retain their authored gameplay proportions.
    if (target == EditorTarget::Captain || target == EditorTarget::Crew)
    {
        return baseScale;
    }
    const auto& tweak = sources.Tweak(target);
    return {
        baseScale.x * tweak.size * tweak.shape.x,
        baseScale.y * tweak.size * tweak.shape.y,
        baseScale.z * tweak.size * tweak.shape.z};
}
template<class OriginalState>
bool IsWalkModeOriginalCpu(const OriginalState& state)
{
    return state.mode == PlayerMode::DeckWalk || state.mode == PlayerMode::IslandWalk || state.mode == PlayerMode::Swimming;
}
