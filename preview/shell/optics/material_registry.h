// Generated from kit/glass.json; run kit/generate_materials.py --check
#pragma once
namespace SaikoMaterial {
constexpr auto revision = "regular-r3-refinement.1";
constexpr auto digest = "b165bf5ad42546016fd2d6bd022c6bd8d244753a8622967ceeabb7b2a3511dfe";
enum class Surface { RegisteredCarousel, SearchPopup, Unsupported };
constexpr int regularPanel(Surface s, bool requested, bool sdr, bool light) {
    return (s==Surface::RegisteredCarousel || s==Surface::SearchPopup) && requested && sdr ? (light ? 2 : 1) : 0;
}
constexpr float regularSigma(bool light, float setting) {
    return (light ? 8.5f : 7.0f)*setting;
}
}
