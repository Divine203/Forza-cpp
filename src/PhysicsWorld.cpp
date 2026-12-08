#include "PhysicsWorld.h"

#include "PhysicsLayers.h"

#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <algorithm>

namespace
{
constexpr float fixedTimeStep = 1.0f / 120.0f;

class ObjectLayerPairFilterImpl final : public JPH::ObjectLayerPairFilter
{
public:
    bool ShouldCollide(JPH::ObjectLayer first, JPH::ObjectLayer second) const override
    {
        if (first == Layers::NON_MOVING)
            return second == Layers::MOVING;
        return true;
    }
};

class BroadPhaseLayerInterfaceImpl final : public JPH::BroadPhaseLayerInterface
{
public:
    BroadPhaseLayerInterfaceImpl()
    {
        objectToBroadPhase[Layers::NON_MOVING] = BroadPhaseLayers::NON_MOVING;
        objectToBroadPhase[Layers::MOVING] = BroadPhaseLayers::MOVING;
    }

    unsigned int GetNumBroadPhaseLayers() const override
    {
        return BroadPhaseLayers::NUM_LAYERS;
    }

    JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer layer) const override
    {
        return objectToBroadPhase[layer];
    }

    const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer layer) const override
    {
        return layer == BroadPhaseLayers::NON_MOVING ? "NON_MOVING" : "MOVING";
    }

private:
    JPH::BroadPhaseLayer objectToBroadPhase[Layers::NUM_LAYERS];
};

class ObjectVsBroadPhaseLayerFilterImpl final : public JPH::ObjectVsBroadPhaseLayerFilter
{
public:
    bool ShouldCollide(JPH::ObjectLayer layer, JPH::BroadPhaseLayer broadPhaseLayer) const override
    {
        if (layer == Layers::NON_MOVING)
            return broadPhaseLayer == BroadPhaseLayers::MOVING;
        return true;
    }
};

int physicsInstanceCount = 0;

void initializeJolt()
{
    if (physicsInstanceCount++ == 0)
    {
        JPH::RegisterDefaultAllocator();
        JPH::Factory::sInstance = new JPH::Factory();
        JPH::RegisterTypes();
    }
}

void shutdownJolt()
{
    if (--physicsInstanceCount == 0)
    {
        JPH::UnregisterTypes();
        delete JPH::Factory::sInstance;
        JPH::Factory::sInstance = nullptr;
    }
}
}

struct PhysicsWorld::Impl
{
    Impl()
    {
        system.Init(
            4096,
            0,
            4096,
            4096,
            broadPhaseLayerInterface,
            objectVsBroadPhaseLayerFilter,
            objectLayerPairFilter);
        system.SetGravity(JPH::Vec3(0.0f, -9.81f, 0.0f));
    }

    ~Impl()
    {
        system.SetContactListener(nullptr);
    }

    BroadPhaseLayerInterfaceImpl broadPhaseLayerInterface;
    ObjectVsBroadPhaseLayerFilterImpl objectVsBroadPhaseLayerFilter;
    ObjectLayerPairFilterImpl objectLayerPairFilter;
    JPH::PhysicsSystem system;
    JPH::TempAllocatorImpl tempAllocator{10 * 1024 * 1024};
    JPH::JobSystemSingleThreaded jobSystem{JPH::cMaxPhysicsJobs};
    float accumulator = 0.0f;
};

PhysicsWorld::PhysicsWorld()
{
    initializeJolt();
    impl = std::make_unique<Impl>();
}

PhysicsWorld::~PhysicsWorld()
{
    impl->system.SetContactListener(nullptr);
    impl.reset();
    shutdownJolt();
}

void PhysicsWorld::update(float deltaTime)
{
    impl->accumulator = std::min(impl->accumulator + deltaTime, 0.15f);

    while (impl->accumulator >= fixedTimeStep)
    {
        impl->system.Update(fixedTimeStep, 1, &impl->tempAllocator, &impl->jobSystem);
        impl->accumulator -= fixedTimeStep;
    }
}

float PhysicsWorld::interpolationAlpha() const
{
    return std::clamp(impl->accumulator / fixedTimeStep, 0.0f, 1.0f);
}

void PhysicsWorld::optimizeBroadPhase()
{
    impl->system.OptimizeBroadPhase();
}

void PhysicsWorld::setContactListener(JPH::ContactListener* listener)
{
    impl->system.SetContactListener(listener);
}

JPH::PhysicsSystem& PhysicsWorld::system()
{
    return impl->system;
}

JPH::BodyInterface& PhysicsWorld::bodyInterface()
{
    return impl->system.GetBodyInterface();
}
