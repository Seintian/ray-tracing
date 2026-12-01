#pragma once

#include <cstddef>

#include "rt/core/vec3.hpp"

namespace rt::scene {

struct HitRecord {
    double t{0.0};
    core::Point3 point;
    core::Vec3 normal;
    std::size_t material_index{0};
};

}  // namespace rt::scene
