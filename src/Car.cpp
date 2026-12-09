#include "Car.h"

#include "PhysicsLayers.h"
#include "PhysicsWorld.h"
#include "RoadPath.h"
#include "Shader.h"
#include "Terrain.h"

#include <GLFW/glfw3.h>
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Vehicle/VehicleCollisionTester.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace
{
void roadSpawn(const Terrain& terrain, JPH::RVec3& position, JPH::Quat& rotation)
{
    const float z = RoadPath::spawnZ;
    const float x = RoadPath::centerX(z);
    const float roadDirectionX = RoadPath::centerX(z - 1.0f) - RoadPath::centerX(z + 1.0f);
    const float heading = std::atan2(-roadDirectionX, 2.0f);

    position = JPH::RVec3(x, terrain.heightAt(x, z) + 1.0f, z);
    rotation = JPH::Quat::sRotation(JPH::Vec3::sAxisY(), heading);
}

JPH::Ref<JPH::WheelSettings> createWheel(float x, float z, bool frontWheel)
{
    JPH::Ref<JPH::WheelSettingsWV> wheel = new JPH::WheelSettingsWV();
    wheel->mPosition = JPH::Vec3(x, -0.30f, z);
    wheel->mSuspensionDirection = JPH::Vec3(0.0f, -1.0f, 0.0f);
    wheel->mSteeringAxis = JPH::Vec3(0.0f, 1.0f, 0.0f);
    wheel->mWheelUp = JPH::Vec3(0.0f, 1.0f, 0.0f);
    wheel->mWheelForward = JPH::Vec3(0.0f, 0.0f, -1.0f);
    wheel->mSuspensionMinLength = 0.15f;
    wheel->mSuspensionMaxLength = 0.50f;
    wheel->mSuspensionPreloadLength = 0.0f;
    wheel->mSuspensionSpring = JPH::SpringSettings(JPH::ESpringMode::FrequencyAndDamping, 2.3f, 0.82f);
    wheel->mRadius = 0.35f;
    wheel->mWidth = frontWheel ? 0.24f : 0.30f;
    wheel->mMaxSteerAngle = frontWheel ? JPH::DegreesToRadians(45.0f) : 0.0f;
    wheel->mMaxBrakeTorque = 4800.0f;
    wheel->mMaxHandBrakeTorque = frontWheel ? 0.0f : 6500.0f;
    wheel->mEnableSuspensionForcePoint = true;
    wheel->mSuspensionForcePoint = JPH::Vec3(x, -0.30f, z);

    wheel->mLongitudinalFriction.Clear();
    wheel->mLongitudinalFriction.AddPoint(0.0f, 1.65f);
    wheel->mLongitudinalFriction.AddPoint(0.08f, 1.95f);
    wheel->mLongitudinalFriction.AddPoint(0.35f, 1.65f);
    wheel->mLongitudinalFriction.AddPoint(1.0f, 1.25f);

    wheel->mLateralFriction.Clear();
    const float lateralGrip = frontWheel ? 2.55f : 2.75f;
    wheel->mLateralFriction.AddPoint(0.0f, lateralGrip * 0.85f);
    wheel->mLateralFriction.AddPoint(4.0f, lateralGrip);
    wheel->mLateralFriction.AddPoint(15.0f, lateralGrip * 0.96f);
    wheel->mLateralFriction.AddPoint(30.0f, lateralGrip * 0.88f);

    return JPH::StaticCast<JPH::WheelSettings>(wheel);
}
}

struct Car::Impl
{
    struct CrashListener final : public JPH::ContactListener
    {
        Impl* vehicle = nullptr;

        void OnContactAdded(
            const JPH::Body& first,
            const JPH::Body& second,
            const JPH::ContactManifold& manifold,
            JPH::ContactSettings&) override
        {
            if (first.GetID() != vehicle->bodyID && second.GetID() != vehicle->bodyID)
                return;

            vehicle->hasBodyContact = true;

            if (vehicle->crashTimer > 0.0f)
                return;

            const JPH::Vec3 relativeVelocity = first.GetLinearVelocity() - second.GetLinearVelocity();
            const float impactSpeed = std::abs(relativeVelocity.Dot(manifold.mWorldSpaceNormal));
            if (impactSpeed >= 6.0f)
            {
                vehicle->crashTimer = 1.5f;
                vehicle->pendingCrashSoundGain = std::clamp((impactSpeed - 6.0f) / 18.0f, 0.2f, 1.0f);
                std::cout << "Crash detected. Press R to reset the car.\n";
            }
        }

        void OnContactPersisted(
            const JPH::Body& first,
            const JPH::Body& second,
            const JPH::ContactManifold&,
            JPH::ContactSettings&) override
        {
            if (first.GetID() == vehicle->bodyID || second.GetID() == vehicle->bodyID)
                vehicle->hasBodyContact = true;
        }
    };

    explicit Impl(PhysicsWorld& physics)
        : physicsWorld(&physics)
    {
        listener.vehicle = this;
    }

    ~Impl()
    {
        physicsWorld->setContactListener(nullptr);
        if (vehicle)
        {
            physicsWorld->system().RemoveStepListener(vehicle.GetPtr());
            physicsWorld->system().RemoveConstraint(vehicle.GetPtr());
        }

        if (!bodyID.IsInvalid())
        {
            physicsWorld->bodyInterface().RemoveBody(bodyID);
            physicsWorld->bodyInterface().DestroyBody(bodyID);
        }
    }

    PhysicsWorld* physicsWorld;
    JPH::BodyID bodyID;
    JPH::Ref<JPH::VehicleConstraint> vehicle;
    JPH::WheeledVehicleController* controller = nullptr;
    CrashListener listener;
    glm::vec3 previousPosition = glm::vec3(0.0f);
    glm::quat previousOrientation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    glm::vec3 currentPosition = glm::vec3(0.0f);
    glm::quat currentOrientation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    float smoothedSteering = 0.0f;
    float rawSteering = 0.0f;
    bool handBrakeActive = false;
    float crashTimer = 0.0f;
    float pendingCrashSoundGain = 0.0f;
    float flipTimer = 0.0f;
    float airborneTimer = 0.0f;
    float lastUprightYaw = 0.0f;
    bool hasBodyContact = false;
};

Car::Car(const std::string& modelPath, const Terrain& terrain, PhysicsWorld& physicsWorld)
    : model(modelPath), impl(std::make_unique<Impl>(physicsWorld))
{
    JPH::RVec3 spawnPosition;
    JPH::Quat spawnRotation;
    roadSpawn(terrain, spawnPosition, spawnRotation);

    JPH::BoxShapeSettings shapeSettings(JPH::Vec3(1.0f, 0.55f, 2.35f));
    shapeSettings.SetEmbedded();
    JPH::Shape::ShapeResult shapeResult = shapeSettings.Create();
    if (shapeResult.HasError())
        throw std::runtime_error("Could not create the car collision shape.");

    JPH::BodyCreationSettings bodySettings(
        shapeResult.Get(),
        spawnPosition,
        spawnRotation,
        JPH::EMotionType::Dynamic,
        Layers::MOVING);
    bodySettings.mOverrideMassProperties = JPH::EOverrideMassProperties::MassAndInertiaProvided;
    bodySettings.mMassPropertiesOverride.mMass = 1400.0f;
    bodySettings.mMassPropertiesOverride.mInertia = JPH::Mat44::sScale(JPH::Vec3(2718.0f, 3040.0f, 608.0f));
    bodySettings.mFriction = 0.4f;
    bodySettings.mRestitution = 0.05f;
    bodySettings.mLinearDamping = 0.01f;
    bodySettings.mAngularDamping = 0.25f;
    bodySettings.mAllowSleeping = false;
    bodySettings.mMotionQuality = JPH::EMotionQuality::LinearCast;
    bodySettings.mEnhancedInternalEdgeRemoval = true;

    JPH::BodyInterface& bodyInterface = physicsWorld.bodyInterface();
    JPH::Body* body = bodyInterface.CreateBody(bodySettings);
    if (!body)
        throw std::runtime_error("Could not create the car rigid body.");

    impl->bodyID = body->GetID();
    bodyInterface.AddBody(impl->bodyID, JPH::EActivation::Activate);

    JPH::VehicleConstraintSettings vehicleSettings;
    vehicleSettings.mUp = JPH::Vec3(0.0f, 1.0f, 0.0f);
    vehicleSettings.mForward = JPH::Vec3(0.0f, 0.0f, -1.0f);
    vehicleSettings.mMaxPitchRollAngle = JPH::JPH_PI;
    vehicleSettings.mWheels.push_back(createWheel(-0.85f, -1.65f, true));
    vehicleSettings.mWheels.push_back(createWheel(0.85f, -1.65f, true));
    vehicleSettings.mWheels.push_back(createWheel(-0.85f, 1.55f, false));
    vehicleSettings.mWheels.push_back(createWheel(0.85f, 1.55f, false));

    JPH::VehicleAntiRollBar frontAntiRollBar;
    frontAntiRollBar.mLeftWheel = 0;
    frontAntiRollBar.mRightWheel = 1;
    frontAntiRollBar.mStiffness = 1400.0f;
    vehicleSettings.mAntiRollBars.push_back(frontAntiRollBar);

    JPH::VehicleAntiRollBar rearAntiRollBar;
    rearAntiRollBar.mLeftWheel = 2;
    rearAntiRollBar.mRightWheel = 3;
    rearAntiRollBar.mStiffness = 1400.0f;
    vehicleSettings.mAntiRollBars.push_back(rearAntiRollBar);

    JPH::Ref<JPH::WheeledVehicleControllerSettings> controllerSettings =
        new JPH::WheeledVehicleControllerSettings();
    controllerSettings->mEngine.mMaxTorque = 2800.0f;
    controllerSettings->mEngine.mMinRPM = 1000.0f;
    controllerSettings->mEngine.mMaxRPM = 11000.0f;
    controllerSettings->mEngine.mInertia = 0.35f;
    controllerSettings->mEngine.mNormalizedTorque.Clear();
    controllerSettings->mEngine.mNormalizedTorque.AddPoint(0.0f, 1.0f);
    controllerSettings->mEngine.mNormalizedTorque.AddPoint(0.5f, 1.0f);
    controllerSettings->mEngine.mNormalizedTorque.AddPoint(0.85f, 0.95f);
    controllerSettings->mEngine.mNormalizedTorque.AddPoint(1.0f, 0.85f);

    controllerSettings->mTransmission.mGearRatios = {3.20f, 2.35f, 1.80f, 1.42f, 1.15f, 0.94f};
    controllerSettings->mTransmission.mReverseGearRatios = {-3.20f};
    controllerSettings->mTransmission.mSwitchTime = 0.04f;
    controllerSettings->mTransmission.mClutchReleaseTime = 0.04f;
    controllerSettings->mTransmission.mSwitchLatency = 0.08f;
    controllerSettings->mTransmission.mShiftUpRPM = 9800.0f;
    controllerSettings->mTransmission.mShiftDownRPM = 3800.0f;
    controllerSettings->mTransmission.mClutchStrength = 40.0f;

    JPH::VehicleDifferentialSettings frontDifferential;
    frontDifferential.mLeftWheel = 0;
    frontDifferential.mRightWheel = 1;
    frontDifferential.mDifferentialRatio = 3.42f;
    frontDifferential.mEngineTorqueRatio = 0.45f;
    frontDifferential.mLimitedSlipRatio = 1.4f;
    controllerSettings->mDifferentials.push_back(frontDifferential);

    JPH::VehicleDifferentialSettings rearDifferential;
    rearDifferential.mLeftWheel = 2;
    rearDifferential.mRightWheel = 3;
    rearDifferential.mDifferentialRatio = 3.42f;
    rearDifferential.mEngineTorqueRatio = 0.55f;
    rearDifferential.mLimitedSlipRatio = 1.4f;
    controllerSettings->mDifferentials.push_back(rearDifferential);
    vehicleSettings.mController = controllerSettings;

    impl->vehicle = new JPH::VehicleConstraint(*body, vehicleSettings);
    impl->vehicle->SetVehicleCollisionTester(new JPH::VehicleCollisionTesterRay(Layers::MOVING));
    impl->vehicle->SetPreStepCallback([this](JPH::VehicleConstraint& vehicle, const JPH::PhysicsStepListenerContext&) {
        impl->hasBodyContact = false;
        JPH::Body* vehicleBody = vehicle.GetVehicleBody();
        const JPH::RVec3 bodyPos = vehicleBody->GetCenterOfMassPosition();
        const JPH::Quat bodyRot = vehicleBody->GetRotation();
        impl->previousPosition = glm::vec3(bodyPos.GetX(), bodyPos.GetY(), bodyPos.GetZ());
        impl->previousOrientation = glm::quat(bodyRot.GetW(), bodyRot.GetX(), bodyRot.GetY(), bodyRot.GetZ());

        const JPH::Vec3 bodyUp = bodyRot * JPH::Vec3::sAxisY();
        if (bodyUp.GetY() > 0.3f)
        {
            const JPH::Vec3 linearVel = vehicleBody->GetLinearVelocity();
            const float currentSpeed = linearVel.Length();
            const float speedSq = std::min(currentSpeed * currentSpeed, 14400.0f);
            vehicleBody->AddForce(-bodyUp * (2.2f * speedSq));

            int groundedWheels = 0;
            for (const JPH::Wheel* w : vehicle.GetWheels())
            {
                if (w->HasContact())
                    ++groundedWheels;
            }

            const JPH::Vec3 bodyForward = bodyRot * JPH::Vec3(0.0f, 0.0f, -1.0f);
            const float forwardSpeed = linearVel.Dot(bodyForward);
            if (groundedWheels >= 2 && !impl->handBrakeActive && forwardSpeed > 8.0f)
            {
                const float speedNorm = std::clamp(currentSpeed / 110.0f, 0.0f, 1.0f);
                const float maxYawRate = 1.65f - 0.85f * speedNorm;
                const float targetYawRate = -impl->rawSteering * maxYawRate;
                const float currentYawRate = vehicleBody->GetAngularVelocity().Dot(bodyUp);
                const float yawTorque = std::clamp((targetYawRate - currentYawRate) * 14000.0f, -26000.0f, 26000.0f);
                vehicleBody->AddTorque(bodyUp * yawTorque);

                if (groundedWheels >= 3 && currentSpeed > 15.0f)
                {
                    const JPH::Vec3 rightRaw = bodyForward.Cross(bodyUp);
                    if (rightRaw.LengthSq() > 1e-6f)
                    {
                        const JPH::Vec3 bodyRight = rightRaw.Normalized();
                        const float lateralSpeed = linearVel.Dot(bodyRight);
                        const float gripForce = std::clamp(-lateralSpeed * 4200.0f, -26000.0f, 26000.0f);
                        vehicleBody->AddForce(bodyRight * gripForce);
                    }
                }
            }
        }
    });
    impl->controller = static_cast<JPH::WheeledVehicleController*>(impl->vehicle->GetController());

    physicsWorld.system().AddConstraint(impl->vehicle.GetPtr());
    physicsWorld.system().AddStepListener(impl->vehicle.GetPtr());
    physicsWorld.setContactListener(&impl->listener);

    reset(terrain);
}

Car::~Car() = default;

void Car::processInput(GLFWwindow* window, float deltaTime)
{
    if (impl->crashTimer > 0.0f)
    {
        impl->smoothedSteering = 0.0f;
        impl->rawSteering = 0.0f;
        impl->handBrakeActive = true;
        impl->controller->SetDriverInput(0.0f, 0.0f, 1.0f, 1.0f);
        return;
    }

    float forwardInput = 0.0f;
    float desiredSteer = 0.0f;
    float brakeInput = 0.0f;
    const float handBrakeInput = glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS ? 1.0f : 0.0f;
    impl->handBrakeActive = handBrakeInput > 0.5f;

    const glm::vec3 forward = getForward();
    const JPH::Vec3 velocity = impl->physicsWorld->bodyInterface().GetLinearVelocity(impl->bodyID);
    const float forwardSpeed = velocity.Dot(JPH::Vec3(forward.x, forward.y, forward.z));

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        forwardInput += 1.0f;

    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
    {
        if (forwardSpeed > 1.0f)
            brakeInput = 1.0f;
        else
            forwardInput -= 0.75f;
    }

    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        desiredSteer += 1.0f;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        desiredSteer -= 1.0f;

    const float clampedDt = std::min(deltaTime, 0.05f);
    const float rawRate = desiredSteer == 0.0f ? 28.0f : 14.0f;
    impl->rawSteering = glm::mix(impl->rawSteering, desiredSteer, 1.0f - std::exp(-rawRate * clampedDt));

    const float steeringScale = 1.0f - 0.65f * std::clamp(speed / 110.0f, 0.0f, 1.0f);
    const float targetWheelSteer = desiredSteer * steeringScale;
    const float wheelRate = desiredSteer == 0.0f ? 28.0f : 16.0f;
    impl->smoothedSteering = glm::mix(impl->smoothedSteering, targetWheelSteer, 1.0f - std::exp(-wheelRate * clampedDt));

    impl->controller->SetDriverInput(forwardInput, impl->smoothedSteering, brakeInput, handBrakeInput);
}

void Car::clearInput()
{
    impl->smoothedSteering = 0.0f;
    impl->rawSteering = 0.0f;
    impl->handBrakeActive = false;
    impl->controller->SetDriverInput(0.0f, 0.0f, 0.0f, 0.0f);
}

void Car::updateFromPhysics(float deltaTime, float interpolationAlpha)
{
    const JPH::RVec3 bodyPosition = impl->physicsWorld->bodyInterface().GetCenterOfMassPosition(impl->bodyID);
    const JPH::Quat bodyRotation = impl->physicsWorld->bodyInterface().GetRotation(impl->bodyID);
    impl->currentPosition = glm::vec3(bodyPosition.GetX(), bodyPosition.GetY(), bodyPosition.GetZ());
    impl->currentOrientation = glm::quat(bodyRotation.GetW(), bodyRotation.GetX(), bodyRotation.GetY(), bodyRotation.GetZ());

    const float alpha = std::clamp(interpolationAlpha, 0.0f, 1.0f);
    position = glm::mix(impl->previousPosition, impl->currentPosition, alpha);
    orientation = glm::normalize(glm::slerp(impl->previousOrientation, impl->currentOrientation, alpha));
    speed = impl->physicsWorld->bodyInterface().GetLinearVelocity(impl->bodyID).Length();
    impl->crashTimer = std::max(0.0f, impl->crashTimer - deltaTime);

    bool isGrounded = impl->hasBodyContact;
    if (!isGrounded)
    {
        for (const JPH::Wheel* wheel : impl->vehicle->GetWheels())
        {
            if (wheel->HasContact())
            {
                isGrounded = true;
                break;
            }
        }
    }

    const glm::vec3 up = impl->currentOrientation * glm::vec3(0.0f, 1.0f, 0.0f);
    if (up.y < 0.25f)
    {
        if (isGrounded)
        {
            impl->airborneTimer = 0.0f;
            impl->flipTimer += deltaTime;
            if (impl->flipTimer >= 3.0f)
                flipUpright();
        }
        else
        {
            impl->airborneTimer += deltaTime;
            if (impl->airborneTimer >= 0.3f)
                impl->flipTimer = 0.0f;
        }
    }
    else
    {
        impl->flipTimer = 0.0f;
        impl->airborneTimer = 0.0f;
        glm::vec3 physicsForward = impl->currentOrientation * glm::vec3(0.0f, 0.0f, -1.0f);
        physicsForward.y = 0.0f;
        if (glm::dot(physicsForward, physicsForward) >= 0.0001f)
        {
            physicsForward = glm::normalize(physicsForward);
            impl->lastUprightYaw = std::atan2(-physicsForward.x, -physicsForward.z);
        }
    }
}

void Car::flipUpright()
{
    const JPH::RVec3 uprightPosition(impl->currentPosition.x, impl->currentPosition.y + 0.75f, impl->currentPosition.z);
    const JPH::Quat uprightRotation = JPH::Quat::sRotation(JPH::Vec3::sAxisY(), impl->lastUprightYaw);

    JPH::BodyInterface& bodyInterface = impl->physicsWorld->bodyInterface();
    bodyInterface.SetPositionAndRotation(
        impl->bodyID,
        uprightPosition,
        uprightRotation,
        JPH::EActivation::Activate);
    bodyInterface.SetLinearVelocity(impl->bodyID, JPH::Vec3::sZero());
    bodyInterface.SetAngularVelocity(impl->bodyID, JPH::Vec3::sZero());

    for (JPH::Wheel* wheel : impl->vehicle->GetWheels())
        wheel->SetAngularVelocity(0.0f);

    impl->smoothedSteering = 0.0f;
    impl->rawSteering = 0.0f;
    impl->handBrakeActive = false;
    impl->controller->SetDriverInput(0.0f, 0.0f, 0.0f, 0.0f);
    impl->crashTimer = 0.0f;
    impl->pendingCrashSoundGain = 0.0f;
    impl->flipTimer = 0.0f;
    impl->airborneTimer = 0.0f;
    impl->hasBodyContact = false;
    impl->previousPosition = glm::vec3(uprightPosition.GetX(), uprightPosition.GetY(), uprightPosition.GetZ());
    impl->previousOrientation = glm::quat(uprightRotation.GetW(), uprightRotation.GetX(), uprightRotation.GetY(), uprightRotation.GetZ());
    updateFromPhysics(0.0f, 1.0f);
    std::cout << "Vehicle flipped upright.\n";
}

void Car::reset(const Terrain& terrain)
{
    JPH::RVec3 spawnPosition;
    JPH::Quat spawnRotation;
    roadSpawn(terrain, spawnPosition, spawnRotation);

    JPH::BodyInterface& bodyInterface = impl->physicsWorld->bodyInterface();
    bodyInterface.SetPositionAndRotation(impl->bodyID, spawnPosition, spawnRotation, JPH::EActivation::Activate);
    bodyInterface.SetLinearVelocity(impl->bodyID, JPH::Vec3::sZero());
    bodyInterface.SetAngularVelocity(impl->bodyID, JPH::Vec3::sZero());

    for (JPH::Wheel* wheel : impl->vehicle->GetWheels())
    {
        wheel->SetAngularVelocity(0.0f);
        wheel->SetRotationAngle(0.0f);
        wheel->SetSteerAngle(0.0f);
    }

    impl->smoothedSteering = 0.0f;
    impl->rawSteering = 0.0f;
    impl->handBrakeActive = false;
    impl->controller->SetDriverInput(0.0f, 0.0f, 0.0f, 0.0f);
    impl->controller->GetEngine().SetCurrentRPM(1000.0f);
    impl->crashTimer = 0.0f;
    impl->pendingCrashSoundGain = 0.0f;
    impl->flipTimer = 0.0f;
    impl->airborneTimer = 0.0f;
    impl->hasBodyContact = false;
    impl->previousPosition = glm::vec3(spawnPosition.GetX(), spawnPosition.GetY(), spawnPosition.GetZ());
    impl->previousOrientation = glm::quat(spawnRotation.GetW(), spawnRotation.GetX(), spawnRotation.GetY(), spawnRotation.GetZ());
    updateFromPhysics(0.0f, 1.0f);
    const glm::vec3 forward = getForward();
    impl->lastUprightYaw = std::atan2(-forward.x, -forward.z);
}

glm::mat4 Car::modelTransform() const
{
    glm::mat4 transform = glm::translate(glm::mat4(1.0f), position);
    transform *= glm::mat4_cast(orientation);
    transform = glm::translate(transform, glm::vec3(0.0f, modelVerticalOffset, 0.0f));
    transform = glm::rotate(transform, modelHeadingOffset, glm::vec3(0.0f, 1.0f, 0.0f));
    return transform;
}

void Car::draw(const Shader& shader) const
{
    model.draw(shader, modelTransform());
}

void Car::drawShadow(const Shader& shader) const
{
    model.drawShadow(shader, modelTransform());
}

const glm::vec3& Car::getPosition() const
{
    return position;
}

glm::vec3 Car::getForward() const
{
    glm::vec3 forward = orientation * glm::vec3(0.0f, 0.0f, -1.0f);
    forward.y = 0.0f;
    if (glm::dot(forward, forward) < 0.0001f)
        return glm::vec3(0.0f, 0.0f, -1.0f);
    return glm::normalize(forward);
}

float Car::getSpeed() const
{
    return speed;
}

float Car::getEngineRPM() const
{
    return impl->controller->GetEngine().GetCurrentRPM();
}

float Car::getSkidAmount() const
{
    float skidAmount = 0.0f;
    int contactingWheels = 0;
    for (const JPH::Wheel* wheel : impl->vehicle->GetWheels())
    {
        if (!wheel->HasContact())
            continue;

        const auto* wheelWV = static_cast<const JPH::WheelWV*>(wheel);
        const float longitudinalSkid = std::clamp(std::abs(wheelWV->mLongitudinalSlip) / 6.0f, 0.0f, 1.0f);
        const float lateralSkid = std::clamp((std::abs(wheelWV->mLateralSlip) - 0.08f) / 0.42f, 0.0f, 1.0f);
        skidAmount += std::max(longitudinalSkid, lateralSkid);
        ++contactingWheels;
    }

    if (contactingWheels == 0)
        return 0.0f;

    const float minimumSpeedBlend = std::clamp((speed - 6.0f) / 8.0f, 0.0f, 1.0f);
    return (skidAmount / contactingWheels) * minimumSpeedBlend;
}

float Car::consumeCrashSoundGain()
{
    const float gain = impl->pendingCrashSoundGain;
    impl->pendingCrashSoundGain = 0.0f;
    return gain;
}
