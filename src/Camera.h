#pragma once

#include <glm/glm.hpp>

struct GLFWwindow;

class Camera
{
public:
    Camera();

    glm::mat4 viewMatrix() const;
    const glm::vec3& getPosition() const;
    void processKeyboard(GLFWwindow* window, float deltaTime);
    void processMouseMovement(double xPosition, double yPosition);
    void setMouseEnabled(bool enabled);

private:
    void updateDirection();

    glm::vec3 position;
    glm::vec3 front;
    glm::vec3 worldUp;

    float yaw;
    float pitch;
    float lastMouseX;
    float lastMouseY;
    bool firstMouse;
    bool mouseEnabled;

    static constexpr float movementSpeed = 54.0f;
    static constexpr float boostMultiplier = 3.0f;
    static constexpr float mouseSensitivity = 0.12f;
};
