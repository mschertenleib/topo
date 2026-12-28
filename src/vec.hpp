#ifndef VEC_HPP
#define VEC_HPP

#include <cmath>
#include <concepts>
#include <cstdint>

template <typename T, unsigned int N>
    requires(std::is_arithmetic_v<T> && N >= 2 && N <= 4)
struct vec;

using vec2f = vec<float, 2>;
using vec3f = vec<float, 3>;
using vec4f = vec<float, 4>;
using vec2d = vec<double, 2>;
using vec3d = vec<double, 3>;
using vec4d = vec<double, 4>;
using vec2i = vec<std::int32_t, 2>;
using vec3i = vec<std::int32_t, 3>;
using vec4i = vec<std::int32_t, 4>;

template <typename T>
struct vec<T, 2>
{
    T x;
    T y;

    [[nodiscard]] constexpr bool
    operator==(const vec<T, 2> &) const noexcept = default;
    [[nodiscard]] constexpr bool
    operator!=(const vec<T, 2> &) const noexcept = default;

    template <typename U>
    [[nodiscard]] constexpr explicit operator vec<U, 2>() const noexcept
    {
        return {static_cast<U>(x), static_cast<U>(y)};
    }
};

template <typename T>
struct vec<T, 3>
{
    T x;
    T y;
    T z;

    [[nodiscard]] constexpr bool
    operator==(const vec<T, 3> &) const noexcept = default;
    [[nodiscard]] constexpr bool
    operator!=(const vec<T, 3> &) const noexcept = default;

    template <typename U>
    [[nodiscard]] constexpr explicit operator vec<U, 3>() const noexcept
    {
        return {static_cast<U>(x), static_cast<U>(y), static_cast<U>(z)};
    }
};

template <typename T>
struct vec<T, 4>
{
    T x;
    T y;
    T z;
    T w;

    [[nodiscard]] constexpr bool
    operator==(const vec<T, 4> &) const noexcept = default;
    [[nodiscard]] constexpr bool
    operator!=(const vec<T, 4> &) const noexcept = default;

    template <typename U>
    [[nodiscard]] constexpr explicit operator vec<U, 4>() const noexcept
    {
        return {static_cast<U>(x),
                static_cast<U>(y),
                static_cast<U>(z),
                static_cast<U>(w)};
    }
};

template <typename T, unsigned int N>
[[nodiscard]] constexpr vec<T, N> operator+(const vec<T, N> &v) noexcept
{
    return v;
}

template <typename T>
[[nodiscard]] constexpr vec<T, 2> operator-(const vec<T, 2> &v) noexcept
{
    return {-v.x, -v.y};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 2> operator+(const vec<T, 2> &u,
                                            const vec<T, 2> &v) noexcept
{
    return {u.x + v.x, u.y + v.y};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 2> operator-(const vec<T, 2> &u,
                                            const vec<T, 2> &v) noexcept
{
    return {u.x - v.x, u.y - v.y};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 2> operator*(const vec<T, 2> &u,
                                            const vec<T, 2> &v) noexcept
{
    return {u.x * v.x, u.y * v.y};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 2> operator/(const vec<T, 2> &u,
                                            const vec<T, 2> &v) noexcept
{
    return {u.x / v.x, u.y / v.y};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 2> operator+(const vec<T, 2> &v, T s) noexcept
{
    return {v.x + s, v.y + s};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 2> operator-(const vec<T, 2> &v, T s) noexcept
{
    return {v.x - s, v.y - s};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 2> operator*(const vec<T, 2> &v, T s) noexcept
{
    return {v.x * s, v.y * s};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 2> operator/(const vec<T, 2> &v, T s) noexcept
{
    return {v.x / s, v.y / s};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 2> operator+(T s, const vec<T, 2> &v) noexcept
{
    return {s + v.x, s + v.y};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 2> operator-(T s, const vec<T, 2> &v) noexcept
{
    return {s - v.x, s - v.y};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 2> operator*(T s, const vec<T, 2> &v) noexcept
{
    return {s * v.x, s * v.y};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 2> operator/(T s, const vec<T, 2> &v) noexcept
{
    return {s / v.x, s / v.y};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 3> operator-(const vec<T, 3> &v) noexcept
{
    return {-v.x, -v.y, -v.z};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 3> operator+(const vec<T, 3> &u,
                                            const vec<T, 3> &v) noexcept
{
    return {u.x + v.x, u.y + v.y, u.z + v.z};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 3> operator-(const vec<T, 3> &u,
                                            const vec<T, 3> &v) noexcept
{
    return {u.x - v.x, u.y - v.y, u.z - v.z};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 3> operator*(const vec<T, 3> &u,
                                            const vec<T, 3> &v) noexcept
{
    return {u.x * v.x, u.y * v.y, u.z * v.z};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 3> operator/(const vec<T, 3> &u,
                                            const vec<T, 3> &v) noexcept
{
    return {u.x / v.x, u.y / v.y, u.z / v.z};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 3> operator+(const vec<T, 3> &v, T s) noexcept
{
    return {v.x + s, v.y + s, v.z + s};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 3> operator-(const vec<T, 3> &v, T s) noexcept
{
    return {v.x - s, v.y - s, v.z - s};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 3> operator*(const vec<T, 3> &v, T s) noexcept
{
    return {v.x * s, v.y * s, v.z * s};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 3> operator/(const vec<T, 3> &v, T s) noexcept
{
    return {v.x / s, v.y / s, v.z / s};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 3> operator+(T s, const vec<T, 3> &v) noexcept
{
    return {s + v.x, s + v.y, s + v.z};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 3> operator-(T s, const vec<T, 3> &v) noexcept
{
    return {s - v.x, s - v.y, s - v.z};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 3> operator*(T s, const vec<T, 3> &v) noexcept
{
    return {s * v.x, s * v.y, s * v.z};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 3> operator/(T s, const vec<T, 3> &v) noexcept
{
    return {s / v.x, s / v.y, s / v.z};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 4> operator-(const vec<T, 4> &v) noexcept
{
    return {-v.x, -v.y, -v.z, -v.w};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 4> operator+(const vec<T, 4> &u,
                                            const vec<T, 4> &v) noexcept
{
    return {u.x + v.x, u.y + v.y, u.z + v.z, u.w + v.w};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 4> operator-(const vec<T, 4> &u,
                                            const vec<T, 4> &v) noexcept
{
    return {u.x - v.x, u.y - v.y, u.z - v.z, u.w - v.w};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 4> operator*(const vec<T, 4> &u,
                                            const vec<T, 4> &v) noexcept
{
    return {u.x * v.x, u.y * v.y, u.z * v.z, u.w * v.w};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 4> operator/(const vec<T, 4> &u,
                                            const vec<T, 4> &v) noexcept
{
    return {u.x / v.x, u.y / v.y, u.z / v.z, u.w / v.w};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 4> operator+(const vec<T, 4> &v, T s) noexcept
{
    return {v.x + s, v.y + s, v.z + s, v.w + s};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 4> operator-(const vec<T, 4> &v, T s) noexcept
{
    return {v.x - s, v.y - s, v.z - s, v.w - s};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 4> operator*(const vec<T, 4> &v, T s) noexcept
{
    return {v.x * s, v.y * s, v.z * s, v.w * s};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 4> operator/(const vec<T, 4> &v, T s) noexcept
{
    return {v.x / s, v.y / s, v.z / s, v.w / s};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 4> operator+(T s, const vec<T, 4> &v) noexcept
{
    return {s + v.x, s + v.y, s + v.z, s + v.w};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 4> operator-(T s, const vec<T, 4> &v) noexcept
{
    return {s - v.x, s - v.y, s - v.z, s - v.w};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 4> operator*(T s, const vec<T, 4> &v) noexcept
{
    return {s * v.x, s * v.y, s * v.z, s * v.w};
}

template <typename T>
[[nodiscard]] constexpr vec<T, 4> operator/(T s, const vec<T, 4> &v) noexcept
{
    return {s / v.x, s / v.y, s / v.z, s / v.w};
}

template <typename T, unsigned int N>
constexpr vec<T, N> &operator+=(vec<T, N> &u, const vec<T, N> &v) noexcept
{
    u = u + v;
    return u;
}

template <typename T, unsigned int N>
constexpr vec<T, N> &operator-=(vec<T, N> &u, const vec<T, N> &v) noexcept
{
    u = u - v;
    return u;
}

template <typename T, unsigned int N>
constexpr vec<T, N> &operator*=(vec<T, N> &u, const vec<T, N> &v) noexcept
{
    u = u * v;
    return u;
}

template <typename T, unsigned int N>
constexpr vec<T, N> &operator/=(vec<T, N> &u, const vec<T, N> &v) noexcept
{
    u = u / v;
    return u;
}

template <typename T, unsigned int N>
constexpr vec<T, N> &operator+=(vec<T, N> &v, T s) noexcept
{
    v = v + s;
    return v;
}

template <typename T, unsigned int N>
constexpr vec<T, N> &operator-=(vec<T, N> &v, T s) noexcept
{
    v = v - s;
    return v;
}

template <typename T, unsigned int N>
constexpr vec<T, N> &operator*=(vec<T, N> &v, T s) noexcept
{
    v = v * s;
    return v;
}

template <typename T, unsigned int N>
constexpr vec<T, N> &operator/=(vec<T, N> &v, T s) noexcept
{
    v = v / s;
    return v;
}

template <typename T>
[[nodiscard]] constexpr T dot(const vec<T, 2> &u, const vec<T, 2> &v) noexcept
{
    return u.x * v.x + u.y * v.y;
}

template <typename T>
[[nodiscard]] constexpr T dot(const vec<T, 3> &u, const vec<T, 3> &v) noexcept
{
    return u.x * v.x + u.y * v.y + u.z * v.z;
}

template <typename T>
[[nodiscard]] constexpr T dot(const vec<T, 4> &u, const vec<T, 4> &v) noexcept
{
    return u.x * v.x + u.y * v.y + u.z * v.z + u.w * v.w;
}

template <typename T>
[[nodiscard]] constexpr vec<T, 3> cross(const vec<T, 3> &u,
                                        const vec<T, 3> &v) noexcept
{
    return {
        u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
}

template <std::floating_point T, unsigned int N>
[[nodiscard]] inline T norm(const vec<T, N> &v) noexcept
{
    return std::sqrt(dot(v, v));
}

template <std::floating_point T, unsigned int N>
[[nodiscard]] inline vec<T, N> normalize(const vec<T, N> &v) noexcept
{
    return v * (T(1.0) / norm(v));
}

template <std::floating_point T>
[[nodiscard]] inline vec<T, 2> floor(const vec<T, 2> &v) noexcept
{
    return {std::floor(v.x), std::floor(v.y)};
}

template <std::floating_point T>
[[nodiscard]] inline vec<T, 3> floor(const vec<T, 3> &v) noexcept
{
    return {std::floor(v.x), std::floor(v.y), std::floor(v.z)};
}

template <std::floating_point T>
[[nodiscard]] inline vec<T, 4> floor(const vec<T, 4> &v) noexcept
{
    return {std::floor(v.x), std::floor(v.y), std::floor(v.z), std::floor(v.w)};
}

template <std::floating_point T>
[[nodiscard]] inline vec<T, 2> ceil(const vec<T, 2> &v) noexcept
{
    return {std::ceil(v.x), std::ceil(v.y)};
}

template <std::floating_point T>
[[nodiscard]] inline vec<T, 3> ceil(const vec<T, 3> &v) noexcept
{
    return {std::ceil(v.x), std::ceil(v.y), std::ceil(v.z)};
}

template <std::floating_point T>
[[nodiscard]] inline vec<T, 4> ceil(const vec<T, 4> &v) noexcept
{
    return {std::ceil(v.x), std::ceil(v.y), std::ceil(v.z), std::ceil(v.w)};
}

#endif
