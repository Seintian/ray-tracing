#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace rt::core {

struct alignas(16) Vec3 {
    double x{0.0};
    double y{0.0};
    double z{0.0};

    constexpr Vec3() noexcept = default;
    constexpr Vec3(double x_, double y_, double z_) noexcept : x(x_), y(y_), z(z_) {}

    [[nodiscard]] constexpr Vec3 operator-() const noexcept { return {-x, -y, -z}; }

    constexpr Vec3& operator+=(const Vec3& rhs) noexcept {
        x += rhs.x;
        y += rhs.y;
        z += rhs.z;
        return *this;
    }

    constexpr Vec3& operator-=(const Vec3& rhs) noexcept {
        x -= rhs.x;
        y -= rhs.y;
        z -= rhs.z;
        return *this;
    }

    constexpr Vec3& operator*=(double s) noexcept {
        x *= s;
        y *= s;
        z *= s;
        return *this;
    }

    constexpr Vec3& operator*=(const Vec3& rhs) noexcept {
        x *= rhs.x;
        y *= rhs.y;
        z *= rhs.z;
        return *this;
    }

    [[nodiscard]] constexpr double length_squared() const noexcept {
        return x * x + y * y + z * z;
    }

    [[nodiscard]] double length() const noexcept {
        return std::sqrt(length_squared());
    }

    [[nodiscard]] Vec3 normalized() const noexcept {
        const double len = length();
        if (len <= 0.0) {
            return {};
        }
        const double inv = 1.0 / len;
        return {x * inv, y * inv, z * inv};
    }
};

[[nodiscard]] constexpr Vec3 operator+(const Vec3& a, const Vec3& b) noexcept {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

[[nodiscard]] constexpr Vec3 operator-(const Vec3& a, const Vec3& b) noexcept {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

[[nodiscard]] constexpr Vec3 operator*(const Vec3& a, const Vec3& b) noexcept {
    return {a.x * b.x, a.y * b.y, a.z * b.z};
}

[[nodiscard]] constexpr Vec3 operator*(const Vec3& v, double s) noexcept {
    return {v.x * s, v.y * s, v.z * s};
}

[[nodiscard]] constexpr Vec3 operator*(double s, const Vec3& v) noexcept {
    return v * s;
}

[[nodiscard]] constexpr Vec3 operator/(const Vec3& v, double s) noexcept {
    const double inv = 1.0 / s;
    return {v.x * inv, v.y * inv, v.z * inv};
}

[[nodiscard]] constexpr double dot(const Vec3& a, const Vec3& b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

[[nodiscard]] constexpr Vec3 cross(const Vec3& a, const Vec3& b) noexcept {
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    };
}

[[nodiscard]] constexpr Vec3 reflect(const Vec3& v, const Vec3& n) noexcept {
    return v - 2.0 * dot(v, n) * n;
}

[[nodiscard]] constexpr Vec3 lerp(const Vec3& a, const Vec3& b, double t) noexcept {
    return a * (1.0 - t) + b * t;
}

using Point3 = Vec3;
using Color  = Vec3;

struct PixelRGB {
    std::uint8_t r{0};
    std::uint8_t g{0};
    std::uint8_t b{0};

    [[nodiscard]] constexpr bool operator==(const PixelRGB&) const noexcept = default;
};

[[nodiscard]] inline PixelRGB to_srgb_pixel(const Color& linear) noexcept {
    auto encode = [](double c) noexcept -> std::uint8_t {
        const double clamped = std::clamp(c, 0.0, 1.0);
        const double gamma = std::pow(clamped, 1.0 / 2.2);
        return static_cast<std::uint8_t>(std::clamp(std::lround(gamma * 255.0), 0L, 255L));
    };
    return {encode(linear.x), encode(linear.y), encode(linear.z)};
}

}  // namespace rt::core
