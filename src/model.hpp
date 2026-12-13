#pragma once

#include <array>

namespace mb {

// The indices of these presets are persisted. Append new presets at the end.
struct Palette {
    const wchar_t* name;
    std::array<float, 18> stops; // Six RGB triples in the shader's 0..255 range.
};

inline constexpr std::array<Palette, 12> palettes{{
    {L"Aurora",     { 8, 18, 42,   24, 72,112,   43,198,179,  216,244,213,  137,104,196,   33, 28, 82}},
    {L"Ember",      {25,  9, 30,  103, 24, 68,  223, 72, 55,  255,181, 80,  255,240,192,  101, 37, 66}},
    {L"Ocean",      { 3, 16, 40,   10, 59,112,   21,132,182,  116,221,229,  225,249,251,   66,111,171}},
    {L"Forest",     { 5, 22, 19,   13, 69, 46,   48,136, 69,  166,208,101,  238,241,189,   54,100, 73}},
    {L"Violet",     {17,  8, 40,   58, 24,105,  126, 56,180,  204,139,236,  246,227,255,   87, 58,151}},
    {L"Sunset",     {25, 13, 62,   94, 31,117,  209, 57,105,  255,131, 85,  255,223,157,  142, 64,117}},
    {L"Ice",        { 8, 20, 34,   34, 73, 99,   99,155,177,  183,225,233,  244,253,255,   89,117,154}},
    {L"Rose",       {35,  8, 26,  108, 31, 65,  199, 83,120,  245,163,179,  255,235,226,  137, 76,104}},
    {L"Copper",     {25, 15, 12,   83, 43, 27,  165, 90, 45,  221,158,100,  255,232,182,  101, 65, 46}},
    {L"Neon",       {12,  5, 37,   76, 16,150,  241, 37,181,   75,230,246,  206,255,122,   24,102,129}},
    {L"Sandstone",  {31, 24, 35,   94, 63, 65,  173,121, 88,  223,184,130,  250,239,207,  119,104,113}},
    {L"Monochrome", { 9,  9,  9,   45, 45, 45,  109,109,109,  192,192,192,  249,249,249,   93, 93, 93}},
}};

struct Quality {
    const wchar_t* name;
    int samples;
    int baseIterations;
    int iterationsPerOctave;
};

inline constexpr std::array<Quality, 4> qualities{{
    {L"Eco",      1,  256,  32},
    {L"Balanced", 1,  512,  64},
    {L"High",     2,  768,  96},
    {L"Ultra",    4, 1024, 128},
}};

struct Settings {
    int palette = 0;
    int quality = 3;
    double speed = 1.0;
};

inline constexpr double minSpeed = 0.01;
inline constexpr double maxSpeed = 2.0;
bool valid(const Settings& settings);
double speedToPosition(double speed);
double positionToSpeed(double position);
int iterationLimit(int quality, double span);

struct Region {
    const wchar_t* name;
    double real, imaginary, startSpan, endSpan;
};

inline constexpr std::array<Region, 4> regions{{
    {L"Seahorse valley",    -0.743643887037151, 0.13182590420533, 0.09, 0.00002},
    {L"The whole set",      -0.55,              0.0,              3.6,  1.6},
    {L"Spiral garden",      -0.7453,            0.1127,           0.03, 0.0005},
    {L"Northern filaments", -0.16,              1.0405,           0.16, 0.012},
}};

struct View {
    int region;
    double real, imaginary, span, opacity, phase;
};

// Journey time is measured in speed-adjusted seconds. Start past the fade-in.
inline constexpr double initialElapsed = 2.0;
View sample(double elapsed);
double nextRegion(double elapsed);

// Motion uses physical pixels and wall-clock seconds, independent of speed.
inline constexpr double motionGraceSeconds = 0.8;
bool motionDismisses(int dx, int dy, double elapsed);

} // namespace mb
