#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Camera.h"
#include "Shader.h"
#include "Skybox.h"
#include "Terrain.h"

#include <algorithm>
#include <array>
#include <exception>
#include <iostream>
#include <string>

namespace
{
constexpr int initialWindowWidth = 1280;
constexpr int initialWindowHeight = 720;

std::string shaderPath(const std::string& fileName)
{
    return std::string(OPENROAD_SHADER_DIR) + "/" + fileName;
}

void framebufferSizeChanged(GLFWwindow*, int width, int height)
{
    glViewport(0, 0, width, height);
}

void mouseMoved(GLFWwindow* window, double xPosition, double yPosition)
{
    auto* camera = static_cast<Camera*>(glfwGetWindowUserPointer(window));
    if (camera)
        camera->processMouseMovement(xPosition, yPosition);
}

bool keyPressedOnce(GLFWwindow* window, int key, bool& wasPressed)
{
    const bool isPressed = glfwGetKey(window, key) == GLFW_PRESS;
    const bool pressedNow = isPressed && !wasPressed;
    wasPressed = isPressed;
    return pressedNow;
}

bool mouseButtonPressedOnce(GLFWwindow* window, int button, bool& wasPressed)
{
    const bool isPressed = glfwGetMouseButton(window, button) == GLFW_PRESS;
    const bool pressedNow = isPressed && !wasPressed;
    wasPressed = isPressed;
    return pressedNow;
}

void setMouseCapture(GLFWwindow* window, Camera& camera, bool captured)
{
    const int cursorMode = captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL;
    glfwSetInputMode(window, GLFW_CURSOR, cursorMode);
    camera.setMouseEnabled(captured);
}

void run(GLFWwindow* window)
{
    Camera camera;
    glfwSetWindowUserPointer(window, &camera);
    glfwSetCursorPosCallback(window, mouseMoved);
    glfwSetFramebufferSizeCallback(window, framebufferSizeChanged);
    setMouseCapture(window, camera, true);

    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    glViewport(0, 0, width, height);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glEnable(GL_MULTISAMPLE);

    const glm::vec3 sunDirection = glm::normalize(glm::vec3(-0.45f, 0.80f, 0.35f));
    const glm::vec3 fogColor(0.72f, 0.86f, 0.96f);

    Shader terrainShader(shaderPath("terrain.vert"), shaderPath("terrain.frag"));
    Shader skyboxShader(shaderPath("skybox.vert"), shaderPath("skybox.frag"));
    Terrain terrain;
    Skybox skybox(sunDirection);

    bool escapeWasPressed = false;
    bool mouseButtonWasPressed = false;
    bool mouseCaptured = true;
    std::array<bool, 4> terrainModeKeysWerePressed{};
    const std::array<int, 4> terrainModeKeys = {
        GLFW_KEY_1, GLFW_KEY_2, GLFW_KEY_3, GLFW_KEY_4
    };
    const std::array<Terrain::DisplayMode, 4> terrainModes = {
        Terrain::DisplayMode::FlatGrid,
        Terrain::DisplayMode::HeightProjection,
        Terrain::DisplayMode::TriangleConnections,
        Terrain::DisplayMode::Colors
    };
    const std::array<const char*, 4> terrainModeNames = {
        "Simple flat grid",
        "Height projections",
        "Triangle connections",
        "Full colors"
    };
    float previousTime = static_cast<float>(glfwGetTime());

    std::cout << "Controls:\n"
              << "  WASD          Move\n"
              << "  Mouse         Look around\n"
              << "  Space/Ctrl    Move up/down\n"
              << "  Shift         Move faster\n"
              << "  Esc           Release mouse\n"
              << "  Left click    Capture mouse again\n"
              << "  1             Simple flat grid\n"
              << "  2             Height projections\n"
              << "  3             Triangle connections\n"
              << "  4             Full colors\n";

    while (!glfwWindowShouldClose(window))
    {
        const float currentTime = static_cast<float>(glfwGetTime());
        const float deltaTime = std::min(currentTime - previousTime, 0.35f);
        previousTime = currentTime;

        glfwPollEvents();

        if (keyPressedOnce(window, GLFW_KEY_ESCAPE, escapeWasPressed))
        {
            mouseCaptured = false;
            setMouseCapture(window, camera, false);
        }

        if (mouseButtonPressedOnce(window, GLFW_MOUSE_BUTTON_LEFT, mouseButtonWasPressed) && !mouseCaptured)
        {
            mouseCaptured = true;
            setMouseCapture(window, camera, true);
        }

        for (std::size_t mode = 0; mode < terrainModeKeys.size(); ++mode)
        {
            if (keyPressedOnce(window, terrainModeKeys[mode], terrainModeKeysWerePressed[mode]))
            {
                terrain.setDisplayMode(terrainModes[mode]);
                std::cout << "Terrain mode: " << terrainModeNames[mode] << '\n';
            }
        }

        camera.processKeyboard(window, deltaTime);

        glClearColor(fogColor.r, fogColor.g, fogColor.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glfwGetFramebufferSize(window, &width, &height);
        const float aspectRatio = static_cast<float>(width) / std::max(height, 1);
        const glm::mat4 projection = glm::perspective(glm::radians(60.0f), aspectRatio, 0.1f, 1500.0f);
        const glm::mat4 view = camera.viewMatrix();

        terrainShader.use();
        terrainShader.setMat4("uView", view);
        terrainShader.setMat4("uProjection", projection);
        terrainShader.setVec3("uSunDirection", sunDirection);
        terrainShader.setVec3("uCameraPosition", camera.getPosition());
        terrainShader.setVec3("uFogColor", fogColor);
        terrainShader.setInt("uRenderMode", static_cast<int>(terrain.getDisplayMode()));
        terrain.draw();

        skyboxShader.use();
        const glm::mat4 skyboxView = glm::mat4(glm::mat3(view));
        skyboxShader.setMat4("uView", skyboxView);
        skyboxShader.setMat4("uProjection", projection);
        skyboxShader.setInt("uSkybox", 0);
        skybox.draw();

        glfwSwapBuffers(window);
    }
}
}

int main()
{
    if (!glfwInit())
    {
        std::cerr << "Could not initialize GLFW.\n";
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* window = glfwCreateWindow(
        initialWindowWidth,
        initialWindowHeight,
        "OpenRoad - Base Environment",
        nullptr,
        nullptr);

    if (!window)
    {
        std::cerr << "Could not create the application window.\n";
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK)
    {
        std::cerr << "Could not initialize GLEW.\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    try
    {
        run(window);
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
