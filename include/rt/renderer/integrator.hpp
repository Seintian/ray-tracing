#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

#include "rt/core/ray.hpp"
#include "rt/core/vec3.hpp"
#include "rt/scene/camera.hpp"
#include "rt/scene/scene.hpp"

namespace rt::renderer {

struct RenderConfig {
    std::size_t width{3840};
    std::size_t height{2400};
    std::size_t samples_per_pixel{4};
    std::size_t max_reflection_bounces{3};
};

/// Deterministic Whitted-style ray tracer:
/// - 4 stratified camera samples per pixel (2x2 grid)
/// - Up to 3 reflection bounces (iterative loop — zero recursion overhead)
/// - Blinn-Phong diffuse + specular lighting + hard shadows
class WhittedRayTracer {
public:
    WhittedRayTracer(const scene::Scene& scene,
                     const scene::Camera& camera,
                     const RenderConfig& config) noexcept
        : scene_(scene), camera_(camera), config_(config) {}

    [[nodiscard]] core::PixelRGB render_pixel(std::size_t x, std::size_t y) const noexcept {
        core::Color accum{0.0, 0.0, 0.0};
        const std::size_t spp = std::min(config_.samples_per_pixel, scene::Camera::kSampleOffsets.size());

        for (std::size_t s = 0; s < spp; ++s) {
            const auto [ox, oy] = scene::Camera::kSampleOffsets[s];
            const core::Ray primary = camera_.generate_ray(x, y, ox, oy);
            accum += trace_ray(primary);
        }

        const double inv_spp = 1.0 / static_cast<double>(spp);
        return core::to_srgb_pixel(accum * inv_spp);
    }

    [[nodiscard]] const RenderConfig& config() const noexcept { return config_; }

private:
    [[nodiscard]] static core::Color sample_sky(const core::Vec3& unit_dir) noexcept {
        const double t = std::clamp(0.5 * (unit_dir.y + 1.0), 0.0, 1.0);
        const core::Color horizon{0.82, 0.89, 0.97};
        const core::Color zenith{0.18, 0.36, 0.68};
        return core::lerp(horizon, zenith, std::pow(t, 0.75));
    }

    [[nodiscard]] core::Color trace_ray(core::Ray ray) const noexcept {
        constexpr double kEpsilon = 1e-4;
        constexpr double kInfinity = std::numeric_limits<double>::infinity();

        core::Color total_color{0.0, 0.0, 0.0};
        core::Color throughput{1.0, 1.0, 1.0};

        // bounce == 0 is the primary ray; bounce = 1..max_reflection_bounces are reflections.
        for (std::size_t bounce = 0; bounce <= config_.max_reflection_bounces; ++bounce) {
            const auto hit_opt = scene_.closest_hit(ray, kEpsilon, kInfinity);
            if (!hit_opt.has_value()) {
                total_color += throughput * sample_sky(ray.direction);
                break;
            }

            const auto& hit = *hit_opt;
            const auto& mat = scene_.material(hit.material_index);
            const core::Color base_albedo = mat.sample_albedo(hit.point);
            const core::Vec3 view_dir = -ray.direction;

            // Ambient term
            core::Color local_color = base_albedo * mat.ambient;

            // Direct lighting + hard shadows
            const core::Point3 shadow_origin = hit.point + hit.normal * kEpsilon;
            for (const auto& light : scene_.lights()) {
                const core::Vec3 to_light = light.position - hit.point;
                const double dist = to_light.length();
                const core::Vec3 light_dir = to_light * (1.0 / dist);

                const double n_dot_l = core::dot(hit.normal, light_dir);
                if (n_dot_l <= 0.0) {
                    continue;
                }

                const core::Ray shadow_ray{shadow_origin, light_dir};
                if (scene_.is_occluded(shadow_ray, kEpsilon, dist - kEpsilon)) {
                    continue;
                }

                // Gentle distance attenuation so far spheres remain crisp and well-lit
                const double atten = light.intensity / (1.0 + 0.0025 * dist * dist);

                // Diffuse (Lambertian)
                local_color += base_albedo * light.color * (mat.diffuse * n_dot_l * atten);

                // Specular (Blinn-Phong)
                const core::Vec3 half_vec = (light_dir + view_dir).normalized();
                const double n_dot_h = std::max(0.0, core::dot(hit.normal, half_vec));
                const double spec = std::pow(n_dot_h, mat.shininess);
                local_color += light.color * (mat.specular * spec * atten);
            }

            const double refl = mat.reflectivity;
            total_color += throughput * local_color * (1.0 - 0.5 * refl);

            if (refl <= 1e-4 || bounce == config_.max_reflection_bounces) {
                break;
            }

            // Prepare next reflection bounce
            const core::Vec3 refl_dir = core::reflect(ray.direction, hit.normal).normalized();
            ray = core::Ray{hit.point + hit.normal * kEpsilon, refl_dir};
            throughput *= refl;
        }

        return total_color;
    }

    const scene::Scene& scene_;
    const scene::Camera& camera_;
    RenderConfig config_;
};

}  // namespace rt::renderer
