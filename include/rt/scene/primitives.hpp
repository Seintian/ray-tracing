#pragma once

#include <cmath>
#include <cstddef>
#include <optional>

#include "rt/core/ray.hpp"
#include "rt/scene/hit_record.hpp"

namespace rt::scene {

struct Sphere {
  core::Point3 center;
  double radius{1.0};
  std::size_t material_index{0};

  [[nodiscard]] std::optional<HitRecord>
  intersect(const core::Ray &ray, double t_min, double t_max) const noexcept {
    if (radius <= 0.0) {
      return std::nullopt;
    }
    const core::Vec3 oc = ray.origin - center;
    // Ray direction is normalized -> a = 1.0
    const double half_b = core::dot(oc, ray.direction);
    const double c = oc.length_squared() - radius * radius;
    const double discriminant = half_b * half_b - c;
    if (discriminant < 0.0) {
      return std::nullopt;
    }

    const double sqrt_d = std::sqrt(discriminant);
    double root = -half_b - sqrt_d;
    if (root < t_min || root > t_max) {
      root = -half_b + sqrt_d;
      if (root < t_min || root > t_max) {
        return std::nullopt;
      }
    }

    const core::Point3 pt = ray.at(root);
    const core::Vec3 outward_normal = (pt - center) * (1.0 / radius);
    const core::Vec3 normal = core::dot(ray.direction, outward_normal) < 0.0
                                  ? outward_normal
                                  : -outward_normal;

    return HitRecord{.t = root,
                     .point = pt,
                     .normal = normal,
                     .material_index = material_index};
  }

  [[nodiscard]] bool intersect_any(const core::Ray &ray, double t_min,
                                   double t_max) const noexcept {
    if (radius <= 0.0) {
      return false;
    }
    const core::Vec3 oc = ray.origin - center;
    const double half_b = core::dot(oc, ray.direction);
    const double c = oc.length_squared() - radius * radius;
    const double discriminant = half_b * half_b - c;
    if (discriminant < 0.0) {
      return false;
    }
    const double sqrt_d = std::sqrt(discriminant);
    const double r1 = -half_b - sqrt_d;
    if (r1 >= t_min && r1 <= t_max) {
      return true;
    }
    const double r2 = -half_b + sqrt_d;
    return (r2 >= t_min && r2 <= t_max);
  }
};

struct GroundPlane {
  double y_height{0.0};
  std::size_t material_index{0};

  [[nodiscard]] std::optional<HitRecord>
  intersect(const core::Ray &ray, double t_min, double t_max) const noexcept {
    constexpr double kParallelEps = 1e-8;
    if (std::abs(ray.direction.y) < kParallelEps) {
      return std::nullopt;
    }
    const double t = (y_height - ray.origin.y) / ray.direction.y;
    if (t < t_min || t > t_max) {
      return std::nullopt;
    }
    const core::Point3 pt = ray.at(t);
    const core::Vec3 normal = ray.direction.y < 0.0
                                  ? core::Vec3{0.0, 1.0, 0.0}
                                  : core::Vec3{0.0, -1.0, 0.0};
    return HitRecord{.t = t,
                     .point = pt,
                     .normal = normal,
                     .material_index = material_index};
  }

  [[nodiscard]] bool intersect_any(const core::Ray &ray, double t_min,
                                   double t_max) const noexcept {
    constexpr double kParallelEps = 1e-8;
    if (std::abs(ray.direction.y) < kParallelEps) {
      return false;
    }
    const double t = (y_height - ray.origin.y) / ray.direction.y;
    return t >= t_min && t <= t_max;
  }
};

} // namespace rt::scene
