#pragma once

#include <glm/glm.hpp>

struct GLFWwindow;

class Camera
{
public:
    Camera();

    glm::mat4 viewMatrix() const;
    const glm::vec3& getPosition() const;
    void setPosition(const glm::vec3& newPosition);

    void updateFollow(const glm::vec3& targetPosition, const glm::vec3& targetForward, float deltaTime, float targetSpeed);
    void toggleMode();
    bool isFreeMode() const;

    void processKeyboard(GLFWwindow* window, float deltaTime);
    void processMouseMovement(double xPosition, double yPosition);
    void setMouseEnabled(bool enabled);

private:
    enum class Mode
    {
        Follow,
        Free
    };

    void updateDirection();

    Mode mode = Mode::Follow;
    glm::vec3 position;
    glm::vec3 front;
    glm::vec3 worldUp;
    glm::vec3 followTarget = glm::vec3(0.0f);

    float yaw;
    float pitch;
    float followYaw = 0.0f;
    float followPitch = 30.0f;
    float trackedCarYaw = 0.0f;
    float currentFollowDistance = followDistance;
    float lastMouseX;
    float lastMouseY;
    bool firstMouse;
    bool mouseEnabled;
    bool followInitialized = false;

    static constexpr float movementSpeed = 54.0f;
    static constexpr float boostMultiplier = 3.0f;
    static constexpr float mouseSensitivity = 0.12f;
    static constexpr float followDistance = 5.5f;
    static constexpr float followHeight = 0.8f;
    static constexpr float followHeightSmoothing = 14.0f;
    static constexpr float followDistanceSmoothing = 4.0f;
    static constexpr float followRotationSmoothing = 5.5f;
};
