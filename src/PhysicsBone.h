#ifndef BANNER_PHYSICS_BONE_H
#define BANNER_PHYSICS_BONE_H
#include "PluginSystemAPI.h"
#include "BannerMath.h"

namespace BP {
    inline hdt::Vec3 ToVec3(const RE::NiPoint3& v) {
        return {v.x, v.y, v.z};
    }

    class Bone {
    public:
        Bone() = default;
        Bone(hdt::IPluginSystem* system, std::uint32_t index) : system(system), index(index) {}

        explicit operator bool() const {
            return system != nullptr;
        }

        bool operator==(const Bone&) const = default;

        RE::NiPoint3 position() const {
            hdt::BodyState state;
            return system->getBodyState(index, state)
                       ? RE::NiPoint3(state.position.x, state.position.y, state.position.z)
                       : RE::NiPoint3(0, 0, 0);
        }

        RE::NiPoint3 linearVelocity() const {
            hdt::BodyState state;
            return system->getBodyState(index, state)
                       ? RE::NiPoint3(state.linearVelocity.x, state.linearVelocity.y, state.linearVelocity.z)
                       : RE::NiPoint3(0, 0, 0);
        }

        float inverseMass() const {
            return system->getInverseMass(index);
        }

        bool isFixed() const {
            return system->isBoneKinematic(index);
        }

        std::uint32_t id() const {
            return index;
        }

        float scale() const {
            return system->getBoneScale(index);
        }

        const char* name() const {
            return system->boneName(index);
        }

        RE::NiNode* node() const {
            return system->boneNode(index);
        }

    private:
        hdt::IPluginSystem* system = nullptr;
        std::uint32_t index = 0;
    };
}

#endif
