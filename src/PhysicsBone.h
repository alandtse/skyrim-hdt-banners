#ifndef BANNER_PHYSICS_BONE_H
#define BANNER_PHYSICS_BONE_H
#include "hdtSkyrimPhysicsWorld.h"

namespace BP {
    // One simulated bone. Callers use only these operations; each maps to a body operation of the
    // hdtSMP64 plugin API 2.3, so a second backend can replace the hdtSMP64-internals one.
    class Bone {
    public:
        Bone() = default;
        Bone(hdt::SkinnedMeshBone* bone) : bone(bone) {}

        explicit operator bool() const {
            return bone != nullptr;
        }

        bool operator==(const Bone&) const = default;

        btTransform transform() const {
            return bone->m_rig.getWorldTransform();
        }

        btVector3 position() const {
            return bone->m_rig.getWorldTransform().getOrigin();
        }

        btVector3 linearVelocity() const {
            return bone->m_rig.getLinearVelocity();
        }

        float inverseMass() const {
            return bone->m_rig.getInvMass();
        }

        bool isFixed() const {
            return bone->m_rig.isStaticOrKinematicObject();
        }

        float scale() const {
            return bone->m_currentTransform.getScale();
        }

        const char* name() const {
            return bone->m_name.c_str();
        }

        void applyImpulse(const btVector3& impulse) const {
            bone->m_rig.activate(true);
            bone->m_rig.applyCentralImpulse(impulse);
        }

        void applyForce(const btVector3& force) const {
            bone->m_rig.applyCentralForce(force);
        }

        void setLinearVelocity(const btVector3& velocity) const {
            bone->m_rig.setLinearVelocity(velocity);
        }

        // Teleports the body, keeping the interpolation copies consistent.
        void setState(const btTransform& transform, const btVector3& velocity) const {
            bone->m_rig.setWorldTransform(transform);
            bone->m_rig.setInterpolationWorldTransform(transform);
            bone->m_rig.setLinearVelocity(velocity);
            bone->m_rig.setInterpolationLinearVelocity(velocity);
        }

        hdt::SkinnedMeshBone* hdtBone() const {
            return bone;
        }

    private:
        hdt::SkinnedMeshBone* bone = nullptr;
    };
}

#endif
