#pragma once

#include <memory>

namespace JPH
{
class BodyInterface;
class ContactListener;
class PhysicsSystem;
}

class PhysicsWorld
{
public:
    PhysicsWorld();
    ~PhysicsWorld();

    PhysicsWorld(const PhysicsWorld&) = delete;
    PhysicsWorld& operator=(const PhysicsWorld&) = delete;

    void update(float deltaTime);
    float interpolationAlpha() const;
    void optimizeBroadPhase();
    void setContactListener(JPH::ContactListener* listener);

    JPH::PhysicsSystem& system();
    JPH::BodyInterface& bodyInterface();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
