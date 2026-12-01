#pragma once

#include "rt/core/vec3.hpp"

namespace rt::core {

struct Ray {
    Point3 origin;
    Vec3 direction;  // Expected normalized

    constexpr Ray() noexcept = default;
    constexpr Ray(const Point3& orig, const Vec3& dir) noexcept
        : origin(orig), direction(dir) {}

    [[nodiscard]] constexpr Point3 at(double t) const noexcept {
        return origin + direction * t;
    }
};

}  // namespace rt::core
