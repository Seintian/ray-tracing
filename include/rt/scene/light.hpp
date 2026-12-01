#pragma once

#include "rt/core/vec3.hpp"

namespace rt::scene {

struct PointLight {
    core::Point3 position;
    core::Color color{1.0, 1.0, 1.0};
    double intensity{1.0};
};

}  // namespace rt::scene
