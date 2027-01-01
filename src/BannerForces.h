#ifndef BANNER_FORCES_H
#define BANNER_FORCES_H

#include "BannerCollision.h"
#include "BannerMath.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace hdt {
    inline bool BannerArrowClothHit(const RE::NiPoint3& origin, const RE::NiPoint3& delta,
                                    const std::array<RE::NiPoint3, 3>& triangle, float thickness, float& fraction,
                                    RE::NiPoint3& weights) {
        float u, v;
        if (BannerSegmentHit(origin, delta, triangle[0], triangle[1], triangle[2], fraction, u, v)) {
            weights = RE::NiPoint3(1 - u - v, u, v);
            return true;
        }
        const auto closest = BannerClosestCapsuleTriangle({origin, origin + delta, thickness}, triangle);
        if ((closest.cloth - closest.capsule).SqrLength() > thickness * thickness) {
            return false;
        }
        fraction = closest.axisFraction;
        weights = closest.weights;
        return true;
    }

    inline bool BannerArrowBackingReach(const RE::NiPoint3& pierced, const RE::NiPoint3& impact, RE::NiPoint3 direction,
                                        float shaftLength) {
        if (direction.SqrLength() < 0.0001f) {
            return false;
        }
        direction.Unitize();
        const auto offset = impact - pierced;
        const float along = offset.Dot(direction);
        return along >= -4 && along <= shaftLength + 12 && (offset - direction * along).SqrLength() <= 144;
    }

    inline bool BannerArrowBackingTarget(const RE::NiPoint3& surface, RE::NiPoint3 normal, const RE::NiPoint3& pierced,
                                         RE::NiPoint3 incoming, float clearance, RE::NiPoint3& target) {
        if (normal.SqrLength() < 0.0001f || incoming.SqrLength() < 0.0001f) {
            return false;
        }
        normal.Unitize();
        incoming.Unitize();
        const float side = normal.Dot(pierced - surface);
        if (side < -.01f || (std::abs(side) <= .01f && normal.Dot(incoming) > 0.00001f)) {
            normal = -normal;
        }
        target = surface + normal * clearance;
        return true;
    }

    inline float BannerArrowImpactMagnitude(float speed) {
        return std::clamp(speed * 0.08f, 120.0f, 400.0f);
    }

    inline bool BannerArrowShaftContains(const RE::NiPoint3& point, const RE::NiPoint3& center, RE::NiPoint3 direction,
                                         float halfLength) {
        if (direction.SqrLength() < 0.0001f || !std::isfinite(halfLength) || halfLength <= 0) {
            return false;
        }
        direction.Unitize();
        const auto offset = point - center;
        const float axial = offset.Dot(direction);
        return std::abs(axial) <= halfLength + 8 && (offset - direction * axial).SqrLength() <= 144;
    }

    inline bool ResolveBannerArrowPin(std::array<RE::NiPoint3, 3>& positions, std::array<RE::NiPoint3, 3>& velocities,
                                      const std::array<float, 3>& inverseMass, const RE::NiPoint3& weights,
                                      const RE::NiPoint3& target, const RE::NiPoint3& targetVelocity) {
        RE::NiPoint3 point(0, 0, 0), velocity(0, 0, 0);
        float denominator = 0;
        for (size_t i = 0; i < 3; ++i) {
            point += positions[i] * weights[i];
            velocity += velocities[i] * weights[i];
            denominator += weights[i] * weights[i] * inverseMass[i];
        }
        if (denominator < 0.5f || (target - point).SqrLength() > 300.0f * 300.0f) {
            return false;
        }
        for (size_t i = 0; i < 3; ++i) {
            const float factor = weights[i] * inverseMass[i] / denominator;
            positions[i] += (target - point) * factor;
            velocities[i] += (targetVelocity - velocity) * factor;
        }

        RE::NiPoint3 mean(0, 0, 0);
        float freeWeight = 0;
        for (size_t i = 0; i < 3; ++i) {
            if (inverseMass[i] > 0) {
                mean += velocities[i] * weights[i];
                freeWeight += weights[i];
            }
        }
        if (freeWeight > 0.0001f) {
            mean /= freeWeight;
            for (size_t i = 0; i < 3; ++i) {
                if (inverseMass[i] > 0) {
                    velocities[i] = mean + (velocities[i] - mean) * 0.1f;
                }
            }
        }
        return true;
    }

}

namespace hdt {
    inline bool BannerRopeHit(const RE::NiPoint3& origin, const RE::NiPoint3& delta, const RE::NiPoint3& a,
                              const RE::NiPoint3& b, float radius, float& fraction, float& along) {
        if (!std::isfinite(radius) || radius < 0) {
            return false;
        }
        RE::NiPoint3 weights;
        if (!BannerArrowClothHit(origin, delta, {a, b, b}, radius, fraction, weights)) {
            return false;
        }
        along = std::clamp(float(weights.y + weights.z), 0.f, 1.f);
        return true;
    }
}

namespace hdt {
    inline float BannerMagicFalloff(float distance, float radius) {
        if (!std::isfinite(distance) || !std::isfinite(radius) || radius <= 0 || distance >= radius) {
            return 0;
        }
        const float x = std::clamp(1 - distance / radius, 0.f, 1.f);
        return x * x;
    }

    inline float BannerMagicImpulseBudget(bool voice, bool continuous, float force, float dt) {
        if (!std::isfinite(force)) {
            force = 0;
        }
        const float base = (voice ? 320.f : 180.f) + std::clamp(std::sqrt(std::abs(force)) * 3.f, 0.f, 100.f);
        return continuous ? base * 2.5f * std::clamp(dt, 0.f, .05f) : base;
    }

    inline float BannerMagicIntensity(unsigned tier, float magnitude, float power) {
        if (tier >= 1 && tier <= 3) {
            return tier == 1 ? 1.f : tier == 2 ? 2.f : 4.f;
        }
        const float mag =
            std::isfinite(magnitude) && magnitude > 0 ? std::clamp(std::sqrt(magnitude / 25.f), .5f, 2.5f) : 1.f;
        const float cast = std::isfinite(power) && power > 0 ? std::clamp(std::sqrt(power), .5f, 2.f) : 1.f;
        return std::clamp(mag * cast, .2f, 5.f);
    }

    inline bool BannerMagicDamageHit(uint8_t& hits, float& cooldown, float magnitude = 0, bool continuous = false,
                                     bool devastating = false) {
        devastating = devastating || (std::isfinite(magnitude) && magnitude >= 100.f);
        if ((cooldown > 0 && !devastating) || hits >= 20) {
            return false;
        }
        if (devastating) {
            hits = 20;
            cooldown = 1.f;
            return true;
        }
        const float rate = std::isfinite(magnitude) ? std::clamp(magnitude / 25.f, 1.f, 4.f) : 1.f;
        const unsigned amount = continuous ? 1u
                                : std::isfinite(magnitude)
                                    ? unsigned(std::round(std::clamp(magnitude / 8.f, 1.f, 20.f)))
                                    : 1u;
        hits = uint8_t(std::min(unsigned(hits) + amount, 20u));
        cooldown = continuous ? 1.f / rate : 1.f;
        return true;
    }

}

#endif
