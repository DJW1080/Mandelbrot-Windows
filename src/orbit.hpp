#pragma once

#include "model.hpp"

#include <complex>

namespace mb {

using Complex = std::complex<double>;
struct Reference {
    Complex fixed, linear, quadratic;
    int step = 0;
};

// At a selected Misiurewicz point, z[landing] = -z[landing - 1] and
// z[n] = fixed thereafter. Use that identity instead of repeatedly
// squaring a rounded coordinate. In units of the viewport width u,
// z(c + span*u) = z(c) + linear*u + quadratic*u^2 + O(u^3).
// Skip only the tiny initial displacements. Once the linear coefficient
// reaches 1e-9, the shader continues the nonlinear perturbation per pixel.
inline Reference referenceOrbit(const View& view) {
    const int landing = regions[view.region].landing;
    Reference ref{};
    if (!landing) return ref;
    const Complex c(view.real, view.imaginary);
    ref.fixed = 0.5 - std::sqrt(0.25 - c);
    Complex z{};
    while (ref.step < landing || (std::abs(ref.linear) < 1e-9 && ref.step < 4095)) {
        ref.quadratic = 2.0 * z * ref.quadratic + ref.linear * ref.linear;
        ref.linear = 2.0 * z * ref.linear + view.span;
        ++ref.step;
        z = ref.step >= landing ? ref.fixed : z * z + c;
    }
    return ref;
}

} // namespace mb
