#include "Camera.h"

#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

Camera::Camera()
    : position(0.0f, 45.0f, 80.0f),
      front(0.0f, 0.0f, -1.0f),
      worldUp(0.0f, 1.0f, 0.0f),
      yaw(-90.0f),
      pitch(-22.0f),
      lastMouseX(0.0f),
      lastMouseY(0.0f),
      firstMouse(true),
      mouseEnabled(true)
{
    updateDirection();
}

glm::mat4 Camera::viewMatrix() const
{
    return glm::lookAt(position, position + front, worldUp);
}

const glm::vec3& Camera::getPosition() const
{
    return position;
}

void Camera::processKeyboard(GLFWwindow* window, float deltaTime)
{
    float speed = movementSpeed;
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS)
        speed *= boostMultiplier;

    glm::vec3 direction(0.0f);
    const glm::vec3 right = glm::normalize(glm::cross(front, worldUp));

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        direction += front;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        direction -= front;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        direction += right;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        direction -= right;
    if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
        direction += worldUp;
    if (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS)
        direction -= worldUp;

    if (glm::dot(direction, direction) > 0.0f)
        position += glm::normalize(direction) * speed * deltaTime;
}

void Camera::processMouseMovement(double xPosition, double yPosition)
{
    if (!mouseEnabled)
    {
        firstMouse = true;
        return;
    }

    if (firstMouse)
    {
        lastMouseX = static_cast<float>(xPosition);
        lastMouseY = static_cast<float>(yPosition);
        firstMouse = false;
    }

    const float xOffset = (static_cast<float>(xPosition) - lastMouseX) * mouseSensitivity;
    const float yOffset = (lastMouseY - static_cast<float>(yPosition)) * mouseSensitivity;
    lastMouseX = static_cast<float>(xPosition);
    lastMouseY = static_cast<float>(yPosition);

    yaw += xOffset;
    pitch = std::clamp(pitch + yOffset, -89.0f, 89.0f);
    updateDirection();
}

void Camera::setMouseEnabled(bool enabled)
{
    mouseEnabled = enabled;
    firstMouse = true;
}

void Camera::updateDirection()
{
    front.x = std::cos(glm::radians(yaw)) * std::cos(glm::radians(pitch));
    front.y = std::sin(glm::radians(pitch));
    front.z = std::sin(glm::radians(yaw)) * std::cos(glm::radians(pitch));
    front = glm::normalize(front);
}
