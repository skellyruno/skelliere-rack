#pragma once
#include <array>
#include <algorithm>
#include <cmath>
namespace skl::ui::coffin {
struct Point {float x,y;};
// Orthographic projection of a thick lid on its left-hand hinge. The small
// vertical skew models the camera's downward viewing angle; all motion is
// confined to the bay, not the neighbouring effect or the insert target.
struct Projection {
    float cosine,sine,skew;
    Point point(float x,float y,float z=0)const noexcept {
        return {x*cosine-z*sine, y-x*skew+z*.35f*cosine};
    }
};
inline Projection project(float amount) noexcept {
    const float a=std::clamp(std::isfinite(amount)?amount:0.f,0.f,1.f)*1.29154365f; // 74 degrees
    const float s=std::sin(a);return {std::cos(a),s,.105f*s};
}
inline constexpr float leftEdge(float y) noexcept {
    return y<=.25f?.27f*(1.f-std::clamp(y,0.f,.25f)/.25f):.28f*(std::clamp(y,.25f,1.f)-.25f)/.75f;
}
inline constexpr std::array<float,2> hingeHeights{{.34f,.72f}};
inline constexpr std::array<Point,6> outline{{{.27f,0.f},{.73f,0.f},{1.f,.25f},{.72f,1.f},{.28f,1.f},{0.f,.25f}}};
}
