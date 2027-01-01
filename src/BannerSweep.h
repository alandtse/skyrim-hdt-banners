#ifndef BANNER_SWEEP_H
#define BANNER_SWEEP_H
#include "BannerCollision.h"
#include <vector>

// Sweeps a moving capsule against moving cloth, four triangles at a time: each register holds one value per triangle.
namespace hdt::sweep {
    using namespace DirectX;
    using Lanes = XMVECTOR;

    struct Points {
        Lanes x, y, z;

        friend Points operator+(const Points& a, const Points& b) {
            return {XMVectorAdd(a.x, b.x), XMVectorAdd(a.y, b.y), XMVectorAdd(a.z, b.z)};
        }
        friend Points operator-(const Points& a, const Points& b) {
            return {XMVectorSubtract(a.x, b.x), XMVectorSubtract(a.y, b.y), XMVectorSubtract(a.z, b.z)};
        }
        friend Points operator*(const Points& a, FXMVECTOR scale) {
            return {XMVectorMultiply(a.x, scale), XMVectorMultiply(a.y, scale), XMVectorMultiply(a.z, scale)};
        }
    };

    inline Points Splat(const RE::NiPoint3& p) {
        return {XMVectorReplicate(p.x), XMVectorReplicate(p.y), XMVectorReplicate(p.z)};
    }

    inline Lanes Dot(const Points& a, const Points& b) {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    inline Points Cross(const Points& a, const Points& b) {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }

    inline Points Lerp(const Points& from, const Points& to, FXMVECTOR t) {
        return from + (to - from) * t;
    }

    inline Lanes Both(FXMVECTOR a, FXMVECTOR b) {
        return XMVectorAndInt(a, b);
    }

    inline Lanes AtMost(FXMVECTOR a, FXMVECTOR b) {
        return XMVectorLessOrEqual(a, b);
    }

    inline Lanes Choose(FXMVECTOR otherwise, FXMVECTOR value, FXMVECTOR when) {
        return XMVectorSelect(otherwise, value, when);
    }

    inline Points Choose(const Points& otherwise, const Points& value, FXMVECTOR when) {
        return {Choose(otherwise.x, value.x, when), Choose(otherwise.y, value.y, when),
                Choose(otherwise.z, value.z, when)};
    }

    inline unsigned Bits(FXMVECTOR mask) {
        return static_cast<unsigned>(_mm_movemask_ps(mask));
    }

    using Triangles = std::array<Points, 3>;

    struct Closest {
        Points weights;
        Lanes distanceSquared;
    };

    // Later choices override earlier ones.
    inline Points ClosestWeights(const Points& p, const Triangles& tri) {
        const Lanes zero = XMVectorZero(), one = XMVectorSplatOne();
        const Points ab = tri[1] - tri[0], ac = tri[2] - tri[0];
        const Points ap = p - tri[0], bp = p - tri[1], cp = p - tri[2];
        const Lanes d1 = Dot(ab, ap), d2 = Dot(ac, ap), d3 = Dot(ab, bp), d4 = Dot(ac, bp);
        const Lanes d5 = Dot(ab, cp), d6 = Dot(ac, cp);
        const Lanes va = d3 * d6 - d5 * d4, vb = d5 * d2 - d1 * d6, vc = d1 * d4 - d3 * d2;
        const Lanes sum = va + vb + vc;
        const Points cornerA{one, zero, zero}, cornerB{zero, one, zero}, cornerC{zero, zero, one};

        Points weights{va / sum, vb / sum, vc / sum};
        weights = Choose(weights, cornerA, XMVectorLess(XMVectorAbs(sum), XMVectorReplicate(1e-10f)));
        const Lanes alongBC = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        weights = Choose(weights, {zero, one - alongBC, alongBC},
                         Both(AtMost(va, zero), Both(AtMost(d3, d4), AtMost(d6, d5))));
        const Lanes alongAC = d2 / (d2 - d6);
        weights = Choose(weights, {one - alongAC, zero, alongAC},
                         Both(AtMost(vb, zero), Both(AtMost(zero, d2), AtMost(d6, zero))));
        weights = Choose(weights, cornerC, Both(AtMost(zero, d6), AtMost(d5, d6)));
        const Lanes alongAB = d1 / (d1 - d3);
        weights = Choose(weights, {one - alongAB, alongAB, zero},
                         Both(AtMost(vc, zero), Both(AtMost(zero, d1), AtMost(d3, zero))));
        weights = Choose(weights, cornerB, Both(AtMost(zero, d3), AtMost(d4, d3)));
        return Choose(weights, cornerA, Both(AtMost(d1, zero), AtMost(d2, zero)));
    }

    inline Closest ClosestToSegment(const Points& a, const Points& b, const Triangles& tri) {
        const Lanes zero = XMVectorZero(), one = XMVectorSplatOne(), tiny = XMVectorReplicate(1e-8f);
        const Points axis = b - a;
        Closest best{{one, zero, zero}, XMVectorReplicate(kBannerFar)};
        const auto consider = [&](const Points& weights, FXMVECTOR along) {
            const Points cloth = tri[0] * weights.x + tri[1] * weights.y + tri[2] * weights.z;
            const Points gap = cloth - (a + axis * along);
            const Lanes squared = Dot(gap, gap);
            // Must stay a less-than: NaN fails it, which drops collapsed triangles.
            const Lanes closer = XMVectorLess(squared, best.distanceSquared);
            best.weights = Choose(best.weights, weights, closer);
            best.distanceSquared = Choose(best.distanceSquared, squared, closer);
        };
        consider(ClosestWeights(a, tri), zero);
        consider(ClosestWeights(b, tri), one);

        const Lanes axisSquared = Dot(axis, axis), axisIsPoint = XMVectorLess(axisSquared, tiny);
        for (std::size_t from = 0; from < 3; ++from) {
            const std::size_t to = (from + 1) % 3;
            const Points edge = tri[to] - tri[from], offset = a - tri[from];
            const Lanes slant = Dot(axis, edge), edgeSquared = Dot(edge, edge);
            const Lanes d = Dot(axis, offset), f = Dot(edge, offset);
            const Lanes edgeIsPoint = XMVectorLess(edgeSquared, tiny);
            const Lanes atEdgeStart = XMVectorSaturate(XMVectorNegate(d) / axisSquared);
            const Lanes atEdgeEnd = XMVectorSaturate((slant - d) / axisSquared);
            const Lanes denominator = axisSquared * edgeSquared - slant * slant;
            Lanes s = Choose(zero, XMVectorSaturate((slant * f - edgeSquared * d) / denominator),
                             XMVectorLess(tiny, denominator));
            Lanes t = (slant * s + f) / edgeSquared;
            s = Choose(s, atEdgeStart, XMVectorLess(t, zero));
            s = Choose(s, atEdgeEnd, XMVectorLess(one, t));
            s = Choose(s, atEdgeStart, edgeIsPoint);
            s = Choose(s, zero, axisIsPoint);
            t = Choose(t, f / edgeSquared, axisIsPoint);
            t = Choose(XMVectorSaturate(t), zero, edgeIsPoint);
            std::array<Lanes, 3> weights{zero, zero, zero};
            weights[from] = one - t;
            weights[to] = t;
            consider({weights[0], weights[1], weights[2]}, s);
        }

        const Points e1 = tri[1] - tri[0], e2 = tri[2] - tri[0], p = Cross(axis, e2), start = a - tri[0];
        const Lanes determinant = Dot(e1, p);
        const Points q = Cross(start, e1);
        const Lanes u = Dot(start, p) / determinant, v = Dot(axis, q) / determinant, along = Dot(e2, q) / determinant;
        const Lanes inside = Both(Both(AtMost(zero, u), AtMost(zero, v)), AtMost(u + v, one));
        const Lanes crosses = Both(Both(inside, Both(AtMost(zero, along), AtMost(along, one))),
                                   AtMost(XMVectorReplicate(1e-5f), XMVectorAbs(determinant)));
        best.weights = Choose(best.weights, {one - u - v, u, v}, crosses);
        best.distanceSquared = Choose(best.distanceSquared, zero, crosses);
        return best;
    }
}

namespace hdt {
    class BannerSweepTriangles {
    public:
        using Ids = std::array<std::size_t, 3>;

        void add(const Ids& ids, const std::array<RE::NiPoint3, 88>& before, const std::array<RE::NiPoint3, 88>& now) {
            const std::size_t lane = m_ids.size() % kLanes;
            if (lane == 0) {
                m_groups.emplace_back();
            }
            auto& group = m_groups.back();
            for (std::size_t corner = 0; corner < 3; ++corner) {
                group.before[corner].set(lane, before[ids[corner]]);
                group.now[corner].set(lane, now[ids[corner]]);
            }
            m_ids.push_back(ids);
        }

        // Calls `hit` with the bones and weights of every triangle the capsule touches on its way, in the order added.
        template <class Hit>
        void sweep(const BannerActorCapsule& before, const BannerActorCapsule& now, Hit&& hit) const {
            using namespace sweep;
            const float radius = std::max(before.radius, now.radius);
            BannerBounds path;
            for (const auto& end : {before.a, before.b, now.a, now.b}) {
                path.include(end, radius);
            }
            const Points low = Splat(path.low), high = Splat(path.high);
            const Points a0 = Splat(before.a), b0 = Splat(before.b), a1 = Splat(now.a), b1 = Splat(now.b);
            const Lanes capsuleSpeed =
                XMVectorReplicate(std::max((now.a - before.a).Length(), (now.b - before.b).Length()));
            const Lanes reach = XMVectorReplicate(radius), contact = XMVectorReplicate(radius + 0.01f);

            for (std::size_t index = 0; index < m_groups.size(); ++index) {
                const auto& group = m_groups[index];
                const Triangles from = group.load(group.before), to = group.load(group.now);
                const std::size_t used = std::min(kLanes, m_ids.size() - index * kLanes);
                Lanes moving = Both(Overlaps(from, to, low, high),
                                    XMVectorLess(kLaneNumbers, XMVectorReplicate(static_cast<float>(used))));
                if (!Bits(moving)) {
                    continue;
                }
                Lanes clothSquared = XMVectorZero();
                for (std::size_t corner = 0; corner < 3; ++corner) {
                    const Points step = to[corner] - from[corner];
                    clothSquared = XMVectorMax(clothSquared, Dot(step, step));
                }
                const Lanes speed = XMVectorSqrt(clothSquared) + capsuleSpeed;
                Lanes time = XMVectorZero();
                Points weights{time, time, time};
                unsigned hits = 0;
                for (int iteration = 0; iteration < 160 && Bits(moving); ++iteration) {
                    Triangles at;
                    for (std::size_t corner = 0; corner < 3; ++corner) {
                        at[corner] = Lerp(from[corner], to[corner], time);
                    }
                    const auto closest = ClosestToSegment(Lerp(a0, a1, time), Lerp(b0, b1, time), at);
                    const Lanes distance = XMVectorSqrt(closest.distanceSquared);
                    const Lanes touching = Both(moving, AtMost(distance, contact));
                    weights = Choose(weights, closest.weights, touching);
                    hits |= Bits(touching);
                    time = time + (distance - reach) / speed;
                    moving = Both(XMVectorAndCInt(moving, touching), AtMost(time, XMVectorSplatOne()));
                }
                if (!hits) {
                    continue;
                }
                XMFLOAT4A u, v, w;
                XMStoreFloat4A(&u, weights.x);
                XMStoreFloat4A(&v, weights.y);
                XMStoreFloat4A(&w, weights.z);
                for (std::size_t lane = 0; lane < used; ++lane) {
                    if (hits >> lane & 1) {
                        hit(m_ids[index * kLanes + lane],
                            std::array<float, 3>{(&u.x)[lane], (&v.x)[lane], (&w.x)[lane]});
                    }
                }
            }
        }

        bool empty() const {
            return m_ids.empty();
        }

    private:
        static constexpr std::size_t kLanes = 4;
        static constexpr DirectX::XMVECTORF32 kLaneNumbers{{{0, 1, 2, 3}}};

        struct Corner {
            std::array<float, kLanes> x{}, y{}, z{};

            void set(std::size_t lane, const RE::NiPoint3& p) {
                x[lane] = p.x;
                y[lane] = p.y;
                z[lane] = p.z;
            }
        };

        struct Group {
            std::array<Corner, 3> before, now;

            static sweep::Triangles load(const std::array<Corner, 3>& corners) {
                sweep::Triangles result;
                for (std::size_t i = 0; i < 3; ++i) {
                    const auto read = [](const std::array<float, kLanes>& values) {
                        return DirectX::XMLoadFloat4(reinterpret_cast<const DirectX::XMFLOAT4*>(values.data()));
                    };
                    result[i] = {read(corners[i].x), read(corners[i].y), read(corners[i].z)};
                }
                return result;
            }
        };

        static sweep::Lanes Overlaps(const sweep::Triangles& from, const sweep::Triangles& to, const sweep::Points& low,
                                     const sweep::Points& high) {
            const auto axis = [&](sweep::Lanes sweep::Points::* component) {
                sweep::Lanes least = from[0].*component, most = least;
                for (const auto* corners : {&from, &to}) {
                    for (const auto& corner : *corners) {
                        least = DirectX::XMVectorMin(least, corner.*component);
                        most = DirectX::XMVectorMax(most, corner.*component);
                    }
                }
                return sweep::Both(sweep::AtMost(least, high.*component), sweep::AtMost(low.*component, most));
            };
            return sweep::Both(axis(&sweep::Points::x), sweep::Both(axis(&sweep::Points::y), axis(&sweep::Points::z)));
        }

        std::vector<Group> m_groups;
        std::vector<Ids> m_ids;
    };
}

#endif
