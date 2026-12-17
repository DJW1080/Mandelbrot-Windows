#version 400 core

uniform dvec2 uCentre;
uniform double uPixelSpan;
uniform vec2 uResolution;
uniform int uIterations;
uniform int uSamples;
const int PALETTE_STOP_COUNT = 6;
uniform vec3 uPaletteStops[PALETTE_STOP_COUNT];
uniform float uPhase;
uniform int uGarden;
uniform int uStart;
uniform dvec2 uFixed;
uniform dvec2 uLinear;
uniform dvec2 uQuadratic;
out vec4 fragmentColour;

const double ESCAPE_RADIUS_SQUARED = 65536.0LF;
const vec3 INTERIOR = vec3(0.0);
const float COLOUR_CYCLES_PER_ITERATION = 0.028;
const vec2 SAMPLE_OFFSETS[4] = vec2[4](
    vec2(-0.375, -0.125), vec2(0.125, -0.375),
    vec2(0.375, 0.125), vec2(-0.125, 0.375));

bool knownInterior(dvec2 c) {
    double shifted = c.x - 0.25LF;
    double imaginarySquared = c.y * c.y;
    double radius = shifted * shifted + imaginarySquared;
    bool cardioid = radius * (radius + shifted) <= 0.25LF * imaginarySquared;
    bool bulb = (c.x + 1.0LF) * (c.x + 1.0LF) + imaginarySquared <= 0.0625LF;
    return cardioid || bulb;
}

dvec2 product(dvec2 a, dvec2 b) {
    return dvec2(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x);
}

bool escaped(dvec2 pixel, out float smoothIteration) {
    // Avoid adding sub-pixel displacements to the centre until they have
    // grown large enough. At the deep destinations the reference orbit
    // has already landed on its fixed point (see orbit.hpp).
    precise dvec2 dc = pixel * uPixelSpan;
    precise dvec2 c = uCentre + dc;
    precise dvec2 z = dvec2(0.0LF);
    int step = uStart;
    if (step > 0) {
        dvec2 u = pixel / double(uResolution.x);
        precise dvec2 dz = product(u, uLinear + product(u, uQuadratic));
        while (step < uIterations && dot(dz, dz) < 0.01LF) {
            dz = product(dz, 2.0LF * uFixed + dz) + dc;
            ++step;
        }
        z = uFixed + dz;
    } else if (knownInterior(c)) return false;
    for (int iteration = step + 1; iteration <= uIterations; ++iteration) {
        z = dvec2(z.x * z.x - z.y * z.y, 2.0LF * z.x * z.y) + c;
        double magnitudeSquared = dot(z, z);
        if (magnitudeSquared > ESCAPE_RADIUS_SQUARED) {
            smoothIteration = float(iteration) + 1.0 - log2(log(sqrt(float(magnitudeSquared))));
            return true;
        }
    }
    return false;
}

vec3 paletteStop(int index) {
    return uPaletteStops[(index + PALETTE_STOP_COUNT) % PALETTE_STOP_COUNT] / 255.0;
}

vec3 palette(float smoothIteration) {
    float rate = uGarden != 0 ? 1.0 / 41.2 : COLOUR_CYCLES_PER_ITERATION;
    float position = fract(smoothIteration * rate + uPhase) * float(PALETTE_STOP_COUNT);
    int index = int(floor(position));
    float t = fract(position);
    vec3 before = paletteStop(index - 1);
    vec3 first = paletteStop(index);
    vec3 second = paletteStop(index + 1);
    vec3 after = paletteStop(index + 2);
    // Cyclic Catmull-Rom interpolation has continuous slopes at the colour stops.
    return clamp(0.5 * ((2.0 * first) + (-before + second) * t
        + (2.0 * before - 5.0 * first + 4.0 * second - after) * t * t
        + (-before + 3.0 * first - 3.0 * second + after) * t * t * t), 0.0, 1.0);
}

vec3 toLinear(vec3 colour) {
    return mix(colour / 12.92, pow((colour + 0.055) / 1.055, vec3(2.4)),
               greaterThan(colour, vec3(0.04045)));
}

vec3 toSRGB(vec3 colour) {
    return mix(colour * 12.92, 1.055 * pow(colour, vec3(1.0 / 2.4)) - 0.055,
               greaterThan(colour, vec3(0.0031308)));
}

void main() {
    vec3 linearColour = vec3(0.0);
    for (int index = 0; index < uSamples; ++index) {
        vec2 offset = uSamples == 1 ? vec2(0.0) : SAMPLE_OFFSETS[index];
        if (uSamples == 2) offset = index == 0 ? vec2(-0.25) : vec2(0.25);
        float smoothIteration;
        dvec2 pixel = dvec2(gl_FragCoord.xy + offset) - dvec2(uResolution) * 0.5LF;
        vec3 colour = escaped(pixel, smoothIteration) ? palette(smoothIteration) : INTERIOR;
        linearColour += toLinear(colour);
    }
    vec3 colour = toSRGB(linearColour / float(uSamples));
    // Stationary sub-LSB dithering softens 8-bit gradients without temporal noise.
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    fragmentColour = vec4(clamp(colour + (noise - 0.5) / 255.0, 0.0, 1.0), 1.0);
}
