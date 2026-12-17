#pragma once

#include <array>

namespace mb {

// The indices of these presets are persisted. Append new presets at the end.
struct Palette {
    const wchar_t* name;
    std::array<float, 18> stops; // Six RGB triples in the shader's 0..255 range.
};

inline constexpr std::array<Palette, 13> palettes{{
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
    {L"Cobalt & gold", { 0,  0, 71,   28,116,197,  180,239,255,  255,240,183,  186,100, 37,   43,  0, 15}},
}};
inline constexpr int gardenPalette = 12;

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
    int palette = gardenPalette;
    int quality = 3;
    double speed = 1.0;
    int place = 0;
    bool repeat = false;
    bool cycleColours = false;
};

inline constexpr double minSpeed = 0.01;
inline constexpr double maxSpeed = 2.0;
bool valid(const Settings& settings);
double speedToPosition(double speed);
double positionToSpeed(double position);
int iterationLimit(int quality, double span);

// Place indices are saved in Preferences. Spans are horizontal at 16:9.
// A nonzero landing step identifies the algebraic centre at which the
// critical orbit first reaches a repelling fixed point.
struct Region {
    const wchar_t* name;
    const wchar_t* description;
    const wchar_t* section;
    double real, imaginary, startSpan, endSpan;
    int landing = 0;
};

inline constexpr std::array<Region, 16> regions{{
    {L"Whole set", L"Follow the antenna to a tiny copy.", L"START WIDE",
        -1.76, 0, 6.0, 0.14},
    {L"Miniature Mandelbrot", L"A small copy on the antenna.", nullptr,
        -1.76, 0.0, 0.14, 0.046},

    {L"Deep star", L"Six rays studded with smaller stars.", L"DEEP ZOOM",
        0.4245127190500397, 0.20753022816674532, 4e-13, 4e-15, 7},
    {L"Pinwheel", L"Curled spokes around a fine hub.", nullptr,
        0.3842204298836765, 0.09842538008758565, 1.2e-27, 1.2e-29, 10},
    {L"Deep crosses", L"Four fronds meet at a point.", nullptr,
        0.36636298342276435, 0.5915337732614453, 4e-14, 4e-16, 5},
    {L"Deep branches", L"A web of eight branching arms.", nullptr,
        -0.3915179598266063, 0.6778883727235296, 4e-30, 4e-32, 10},
    {L"Deep fork", L"A fork at the edge of a filament.", nullptr,
        0.0016429555471498961, 0.8224665300190914, 2e-20, 2e-22, 7},
    {L"Googol spiral", L"Five arms spiral into the distance.", nullptr,
        0.45494632120659206, 0.3275915048610586, 6e-100, 6e-102, 9},

    {L"Bulb junction", L"Between the two largest bulbs.", L"VALLEYS AND SPIRALS",
        -0.746, 0.098, 0.32, 0.013},
    {L"Seahorse Valley", L"A winding shore of paired curls.", nullptr,
        -0.743643887037151, 0.13182590420533, 0.09, 0.00065},
    {L"Spiral heart", L"Nested scrolls inside the valley.", nullptr,
        -0.7450048, 0.1130054, 0.0048, 0.00006},
    {L"Spiral garden", L"A chain of smaller spirals.", nullptr,
        -0.8032529432337429, 0.17804437382008656, 0.047, 0.00002},

    {L"Northern satellite", L"A crown of delicate branches.", L"SATELLITES AND FILAMENTS",
        -0.127, 0.889, 0.64, 0.028},
    {L"Northern filaments", L"Slender threads on the upper rim.", nullptr,
        -0.16, 1.0405, 0.16, 0.012},
    {L"Three rivers", L"Three branches fan into a delta.", nullptr,
        -0.10109636384562216, 0.9562865108091415, 0.135, 0.001},
    {L"Antenna island", L"An island on the western tip.", nullptr,
        -1.94115, 0, 0.068, 0.007},
}};

struct View {
    int region;
    double real, imaginary, span, opacity, phase;
};

inline constexpr double regionSeconds = 32.0;
inline constexpr double initialElapsed = 0.0;
inline constexpr double wideSpan = 6.0;
int adjacent(int place, int direction);
View sample(double elapsed, const Settings& settings = {});
View fitView(View view, int width, int height);

// Motion uses physical pixels and wall-clock seconds, independent of speed.
inline constexpr double motionGraceSeconds = 0.8;
bool motionDismisses(int dx, int dy, double elapsed);

} // namespace mb
