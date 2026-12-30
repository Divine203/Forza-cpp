#include "Camera.h"

#include <GLFW/glfw3.h>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

Camera::Camera()
    : position(0.0f, 45.0f, 80.0f),
      front(0.0f, 0.0f, -1.0f),
      worldUp(0.0f, 1.0f, 0.0f),
      yaw(-74.0f),
      pitch(-45.0f),
      lastMouseX(0.0f),
      lastMouseY(0.0f),
      firstMouse(true),
      mouseEnabled(true)
{
    updateDirection();
}

glm::mat4 Camera::viewMatrix() const
{
    if (mode == Mode::Follow)
        return glm::lookAt(position, followTarget, worldUp);

    return glm::lookAt(position, position + front, worldUp);
}

const glm::vec3& Camera::getPosition() const
{
    return position;
}

void Camera::setPosition(const glm::vec3& newPosition)
{
    position = newPosition;
}

void Camera::updateFollow(
    const glm::vec3& targetPosition,
    const glm::vec3& targetForward,
    float deltaTime,
    float targetSpeed)
{
    if (mode != Mode::Follow)
        return;

    deltaTime = std::min(deltaTime, 0.05f);
    const float speedFactor = std::clamp(targetSpeed / 100.0f, 0.0f, 1.0f);
    const glm::vec3 desiredTarget = targetPosition + glm::vec3(0.0f, followHeight, 0.0f);
    const float carYaw = std::atan2(targetForward.x, -targetForward.z);
    const float desiredDistance = followDistance + speedFactor * 1.1f;

    if (!followInitialized)
    {
        followTarget = desiredTarget;
        trackedCarYaw = carYaw;
        currentFollowDistance = desiredDistance;
        followInitialized = true;
    }
    else
    {
        followTarget.x = desiredTarget.x;
        followTarget.z = desiredTarget.z;
        const float heightBlend = 1.0f - std::exp(-followHeightSmoothing * deltaTime);
        followTarget.y = glm::mix(followTarget.y, desiredTarget.y, heightBlend);

        const float yawDifference = std::remainder(carYaw - trackedCarYaw, glm::two_pi<float>());
        const float rotationRate = followRotationSmoothing + speedFactor * 3.5f;
        const float rotationBlend = 1.0f - std::exp(-rotationRate * deltaTime);
        trackedCarYaw += yawDifference * rotationBlend;

        const float distanceBlend = 1.0f - std::exp(-followDistanceSmoothing * deltaTime);
        currentFollowDistance = glm::mix(currentFollowDistance, desiredDistance, distanceBlend);
    }

    const float orbitYaw = trackedCarYaw + glm::radians(followYaw);
    const float orbitPitch = glm::radians(followPitch);
    const glm::vec3 forward(std::sin(orbitYaw), 0.0f, -std::cos(orbitYaw));

    const float horizontalDistance = currentFollowDistance * std::cos(orbitPitch);
    position =
        followTarget - forward * horizontalDistance + worldUp * (currentFollowDistance * std::sin(orbitPitch));
}

void Camera::toggleMode()
{
    if (mode == Mode::Follow)
    {
        mode = Mode::Free;
        const glm::vec3 direction = followTarget - position;
        if (glm::dot(direction, direction) > 0.0f)
        {
            front = glm::normalize(direction);
            yaw = glm::degrees(std::atan2(front.z, front.x));
            pitch = glm::degrees(std::asin(std::clamp(front.y, -1.0f, 1.0f)));
        }
    }
    else
    {
        mode = Mode::Follow;
        followInitialized = false;
    }
}

bool Camera::isFreeMode() const
{
    return mode == Mode::Free;
}

void Camera::processKeyboard(GLFWwindow* window, float deltaTime)
{
    if (mode != Mode::Free)
        return;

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

    if (mode == Mode::Follow)
    {
        followYaw = std::clamp(followYaw + xOffset, -120.0f, 120.0f);
        followPitch = std::clamp(followPitch + yOffset, 10.0f, 75.0f);
    }
    else
    {
        yaw += xOffset;
        pitch = std::clamp(pitch + yOffset, -89.0f, 89.0f);
        updateDirection();
    }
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
