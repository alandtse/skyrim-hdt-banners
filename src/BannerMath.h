#ifndef BANNER_MATH_H
#define BANNER_MATH_H
#include <DirectXMath.h>
#include <algorithm>

namespace hdt {
    constexpr float kBannerFar = 1e18f;

    inline RE::NiPoint3 Normalized(RE::NiPoint3 v) {
        v.Unitize();
        return v;
    }

    inline RE::NiPoint3 Lerp(const RE::NiPoint3& from, const RE::NiPoint3& to, float t) {
        return from + (to - from) * t;
    }

    inline RE::NiPoint3 Min(const RE::NiPoint3& a, const RE::NiPoint3& b) {
        return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)};
    }

    inline RE::NiPoint3 Max(const RE::NiPoint3& a, const RE::NiPoint3& b) {
        return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)};
    }

    inline DirectX::XMVECTOR ToVector(const RE::NiQuaternion& q) {
        return DirectX::XMVectorSet(q.x, q.y, q.z, q.w);
    }

    inline RE::NiQuaternion ToQuaternion(DirectX::FXMVECTOR q) {
        DirectX::XMFLOAT4 v;
        DirectX::XMStoreFloat4(&v, q);
        return {v.w, v.x, v.y, v.z};
    }

    // The rotation that turns `from` into `to`, in `from`'s own axes.
    inline RE::NiQuaternion RotationBetween(const RE::NiQuaternion& from, const RE::NiQuaternion& to) {
        return ToQuaternion(
            DirectX::XMQuaternionMultiply(ToVector(to), DirectX::XMQuaternionConjugate(ToVector(from))));
    }

    // Turns `current` part of the way to `base` followed by `local`, the short way round.
    inline RE::NiQuaternion TurnTowards(const RE::NiQuaternion& current, const RE::NiQuaternion& base,
                                        const RE::NiQuaternion& local, float fraction) {
        const auto target = DirectX::XMQuaternionMultiply(ToVector(local), ToVector(base));
        return ToQuaternion(
            DirectX::XMQuaternionNormalize(DirectX::XMQuaternionSlerp(ToVector(current), target, fraction)));
    }
}

#endif
