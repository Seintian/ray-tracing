#pragma once

#include <optional>
#include <stdexcept>
#include <vector>

#include "rt/scene/light.hpp"
#include "rt/scene/material.hpp"
#include "rt/scene/primitives.hpp"

namespace rt::scene {

class Scene {
public:
  Scene() = default;

  [[nodiscard]] std::size_t add_material(Material mat) {
    materials_.push_back(mat);
    return materials_.size() - 1;
  }

  void add_sphere(const core::Point3 &center, double radius,
                  std::size_t material_index) {
    if (material_index >= materials_.size()) {
      throw std::out_of_range("Material index out of range");
    }
    spheres_.push_back(Sphere{
        .center = center, .radius = radius, .material_index = material_index});
  }

  void set_ground_plane(double y_height, std::size_t material_index) {
    if (material_index >= materials_.size()) {
      throw std::out_of_range("Material index out of range");
    }
    ground_ =
        GroundPlane{.y_height = y_height, .material_index = material_index};
  }

  void add_light(PointLight light) { lights_.push_back(light); }

  [[nodiscard]] const Material &material(std::size_t idx) const noexcept {
    return materials_[idx];
  }

  [[nodiscard]] const std::vector<PointLight> &lights() const noexcept {
    return lights_;
  }
  [[nodiscard]] const std::vector<Sphere> &spheres() const noexcept {
    return spheres_;
  }
  [[nodiscard]] bool has_ground() const noexcept { return ground_.has_value(); }

  [[nodiscard]] std::optional<HitRecord>
  closest_hit(const core::Ray &ray, double t_min, double t_max) const noexcept {
    std::optional<HitRecord> closest;
    double current_max = t_max;

    if (ground_.has_value()) {
      if (auto hit = ground_->intersect(ray, t_min, current_max)) {
        current_max = hit->t;
        closest = hit;
      }
    }

    for (const auto &s : spheres_) {
      if (auto hit = s.intersect(ray, t_min, current_max)) {
        current_max = hit->t;
        closest = hit;
      }
    }

    return closest;
  }

  [[nodiscard]] bool is_occluded(const core::Ray &shadow_ray, double t_min,
                                 double max_dist) const noexcept {
    for (const auto &s : spheres_) {
      if (s.intersect_any(shadow_ray, t_min, max_dist)) {
        return true;
      }
    }
    if (ground_.has_value() &&
        ground_->intersect_any(shadow_ray, t_min, max_dist)) {
      return true;
    }
    return false;
  }

private:
  std::vector<Material> materials_;
  std::vector<Sphere> spheres_;
  std::optional<GroundPlane> ground_;
  std::vector<PointLight> lights_;
};

/// Fluent Builder Pattern for ergonomic, self-documenting scene construction.
class SceneBuilder {
public:
  SceneBuilder &with_ground(double y_height, Material mat) {
    const auto idx = scene_.add_material(mat);
    scene_.set_ground_plane(y_height, idx);
    return *this;
  }

  SceneBuilder &add_sphere(const core::Point3 &center, double radius,
                           Material mat) {
    const auto idx = scene_.add_material(mat);
    scene_.add_sphere(center, radius, idx);
    return *this;
  }

  SceneBuilder &add_light(const core::Point3 &pos, const core::Color &color,
                          double intensity) {
    scene_.add_light(
        PointLight{.position = pos, .color = color, .intensity = intensity});
    return *this;
  }

  [[nodiscard]] Scene build() { return std::move(scene_); }

  /// Default showcase scene: reflective spheres above a reflective checkerboard
  /// ground plane. Deliberately exhibits realistic spatial workload
  /// heterogeneity (sky vs ground vs multi-bounce spheres).
  [[nodiscard]] static Scene build_default_showcase() {
    Material ground{};
    ground.albedo = {0.86, 0.84, 0.80};
    ground.secondary_albedo = {0.16, 0.20, 0.27};
    ground.ambient = 0.08;
    ground.diffuse = 0.72;
    ground.specular = 0.22;
    ground.shininess = 32.0;
    ground.reflectivity = 0.28;
    ground.checkered = true;
    ground.checker_scale = 0.75;

    auto make_metallic = [](core::Color c, double refl, double shine = 128.0) {
      Material m{};
      m.albedo = c;
      m.ambient = 0.06;
      m.diffuse = 0.65 * (1.0 - 0.55 * refl);
      m.specular = 0.55;
      m.shininess = shine;
      m.reflectivity = refl;
      return m;
    };

    return SceneBuilder{}
        .with_ground(0.0, ground)
        // Hero centerpiece spheres
        .add_sphere(
            {0.0, 1.45, 0.0}, 1.45,
            make_metallic({0.92, 0.94, 0.98}, 0.82, 256.0)) // Mirror chrome
        .add_sphere(
            {-2.7, 1.15, -0.4}, 1.15,
            make_metallic({0.95, 0.72, 0.22}, 0.68, 192.0)) // Polished gold
        .add_sphere(
            {2.6, 1.10, -0.3}, 1.10,
            make_metallic({0.18, 0.45, 0.90}, 0.65, 160.0)) // Cobalt blue
        // Mid-ground ring of reflective spheres
        .add_sphere({-1.35, 0.75, 2.1}, 0.75,
                    make_metallic({0.88, 0.20, 0.24}, 0.55, 128.0)) // Crimson
        .add_sphere({1.45, 0.70, 2.2}, 0.70,
                    make_metallic({0.16, 0.76, 0.44}, 0.58, 128.0)) // Emerald
        .add_sphere({0.05, 0.55, 3.1}, 0.55,
                    make_metallic({0.82, 0.42, 0.88}, 0.62, 160.0)) // Amethyst
        .add_sphere({-3.6, 0.80, 1.9}, 0.80,
                    make_metallic({0.85, 0.48, 0.26}, 0.52, 96.0)) // Copper
        .add_sphere({3.7, 0.85, 1.8}, 0.85,
                    make_metallic({0.20, 0.78, 0.82}, 0.60, 140.0)) // Cyan
        // Background gallery spheres (creates deep multi-bounce
        // inter-reflections)
        .add_sphere({-4.2, 1.50, -3.4}, 1.50,
                    make_metallic({0.90, 0.90, 0.92}, 0.78, 220.0))
        .add_sphere({-1.1, 1.30, -3.8}, 1.30,
                    make_metallic({0.92, 0.36, 0.52}, 0.60, 140.0))
        .add_sphere({2.1, 1.40, -3.5}, 1.40,
                    make_metallic({0.96, 0.82, 0.36}, 0.72, 200.0))
        .add_sphere({4.8, 1.25, -2.8}, 1.25,
                    make_metallic({0.32, 0.58, 0.92}, 0.66, 180.0))
        // Small foreground accent spheres
        .add_sphere({-2.3, 0.42, 3.4}, 0.42,
                    make_metallic({0.95, 0.95, 0.95}, 0.85, 256.0))
        .add_sphere({2.5, 0.45, 3.3}, 0.45,
                    make_metallic({0.95, 0.55, 0.15}, 0.55, 110.0))
        .add_sphere({-0.6, 0.36, 4.1}, 0.36,
                    make_metallic({0.25, 0.85, 0.65}, 0.60, 128.0))
        .add_sphere({0.9, 0.38, 4.0}, 0.38,
                    make_metallic({0.92, 0.25, 0.35}, 0.65, 140.0))
        // Two lights: warm key + cool fill
        .add_light({7.5, 11.0, 6.5}, {1.00, 0.96, 0.88}, 1.15)
        .add_light({-8.5, 8.5, 4.5}, {0.72, 0.84, 1.00}, 0.65)
        .build();
  }

private:
  Scene scene_;
};

} // namespace rt::scene
