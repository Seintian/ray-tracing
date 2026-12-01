#pragma once

#include <cmath>

#include "rt/core/vec3.hpp"

namespace rt::scene {

struct Material {
    core::Color albedo{0.8, 0.8, 0.8};
    core::Color secondary_albedo{0.2, 0.2, 0.2};  // Used when checkered == true
    double ambient{0.08};
    double diffuse{0.72};
    double specular{0.35};
    double shininess{64.0};
    double reflectivity{0.0};  // [0.0, 1.0]
    bool checkered{false};
    double checker_scale{1.0};

    [[nodiscard]] core::Color sample_albedo(const core::Point3& p) const noexcept {
        if (!checkered) {
            return albedo;
        }
        const auto cx = static_cast<long long>(std::floor(p.x * checker_scale));
        const auto cz = static_cast<long long>(std::floor(p.z * checker_scale));
        const bool is_even = ((cx + cz) & 1LL) == 0;
        return is_even ? albedo : secondary_albedo;
    }
};

}  // namespace rt::scene
