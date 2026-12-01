#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <stdexcept>
#include <utility>

#include "rt/core/ray.hpp"

namespace rt::scene {

struct CameraConfig {
  core::Point3 look_from{0.0, 2.8, 9.5};
  core::Point3 look_at{0.0, 1.15, 0.0};
  core::Vec3 vup{0.0, 1.0, 0.0};
  double vfov_degrees{40.0};
  std::size_t image_width{3840};
  std::size_t image_height{2400};
};

class Camera {
public:
  /// Deterministic 2x2 stratified subpixel offsets for 4 camera samples per
  /// pixel. Determinism guarantees bit-for-bit identical output across all
  /// scheduling strategies.
  static constexpr std::array<std::pair<double, double>, 4> kSampleOffsets{{
      {0.25, 0.25},
      {0.75, 0.25},
      {0.25, 0.75},
      {0.75, 0.75},
  }};

  explicit Camera(const CameraConfig &cfg) : origin_(cfg.look_from) {
    if (cfg.image_width == 0 || cfg.image_height == 0) {
      throw std::invalid_argument("Camera image dimensions must be positive");
    }
    inv_width_ = 1.0 / static_cast<double>(cfg.image_width);
    inv_height_ = 1.0 / static_cast<double>(cfg.image_height);
    const double aspect = static_cast<double>(cfg.image_width) /
                          static_cast<double>(cfg.image_height);
    const double theta = cfg.vfov_degrees * (std::numbers::pi / 180.0);
    const double h = std::tan(theta * 0.5);
    const double viewport_height = 2.0 * h;
    const double viewport_width = aspect * viewport_height;

    const core::Vec3 w = (cfg.look_from - cfg.look_at).normalized();
    const core::Vec3 u = core::cross(cfg.vup, w).normalized();
    const core::Vec3 v = core::cross(w, u);

    horizontal_ = u * viewport_width;
    vertical_ = v * viewport_height;
    upper_left_corner_ = origin_ - horizontal_ * 0.5 + vertical_ * 0.5 - w;
  }

  [[nodiscard]] core::Ray generate_ray(std::size_t px, std::size_t py,
                                       double offset_x,
                                       double offset_y) const noexcept {
    const double u = (static_cast<double>(px) + offset_x) * inv_width_;
    const double v = (static_cast<double>(py) + offset_y) * inv_height_;
    const core::Vec3 dir =
        (upper_left_corner_ + horizontal_ * u - vertical_ * v - origin_)
            .normalized();
    return {origin_, dir};
  }

private:
  core::Point3 origin_;
  core::Point3 upper_left_corner_;
  core::Vec3 horizontal_;
  core::Vec3 vertical_;
  double inv_width_{0.0};
  double inv_height_{0.0};
};

} // namespace rt::scene
