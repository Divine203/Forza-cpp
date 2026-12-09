#pragma once

#include "Model.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include <memory>
#include <string>

struct GLFWwindow;
class PhysicsWorld;
class Shader;
class Terrain;

class Car
{
public:
    Car(const std::string& modelPath, const Terrain& terrain, PhysicsWorld& physicsWorld);
    ~Car();

    Car(const Car&) = delete;
    Car& operator=(const Car&) = delete;

    void processInput(GLFWwindow* window, float deltaTime);
    void clearInput();
    void updateFromPhysics(float deltaTime, float interpolationAlpha = 1.0f);
    void reset(const Terrain& terrain);
    void draw(const Shader& shader) const;
    void drawShadow(const Shader& shader) const;

    const glm::vec3& getPosition() const;
    glm::vec3 getForward() const;
    float getSpeed() const;
    float getEngineRPM() const;
    float getSkidAmount() const;
    float consumeCrashSoundGain();

private:
    glm::mat4 modelTransform() const;
    void flipUpright();

    struct Impl;

    Model model;
    std::unique_ptr<Impl> impl;
    glm::vec3 position = glm::vec3(0.0f);
    glm::quat orientation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    float speed = 0.0f;

    static constexpr float modelHeadingOffset = glm::pi<float>();
    static constexpr float modelVerticalOffset = -0.85f;
};
