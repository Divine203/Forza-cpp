#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Camera.h"
#include "Car.h"
#include "PhysicsWorld.h"
#include "PostProcessor.h"
#include "Shader.h"
#include "ShadowMap.h"
#include "Skybox.h"
#include "Terrain.h"

#include <algorithm>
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

std::string assetPath(const std::string& fileName)
{
    return std::string(OPENROAD_ASSET_DIR) + "/" + fileName;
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
    Shader modelShader(shaderPath("model.vert"), shaderPath("model.frag"));
    PostProcessor postProcessor(OPENROAD_SHADER_DIR);
    ShadowMap shadowMap(OPENROAD_SHADER_DIR);
    PhysicsWorld physics;
    Terrain terrain(physics);
    Car car(assetPath("black-lambo.glb"), terrain, physics);
    Skybox skybox(sunDirection, OPENROAD_SHADER_DIR);

    bool escapeWasPressed = false;
    bool mouseButtonWasPressed = false;
    bool cameraKeyWasPressed = false;
    bool resetKeyWasPressed = false;
    bool mouseCaptured = true;
    bool broadPhaseOptimized = false;
    double previousTime = glfwGetTime();

    std::cout << "Driving controls:\n"
              << "  W/S           Accelerate / brake and reverse\n"
              << "  A/D           Steer\n"
              << "  Space         Handbrake / drift\n"
              << "  Mouse         Orbit the follow camera\n"
              << "  R             Reset the car\n"
              << "  C             Toggle follow / free camera\n"
              << "  Esc           Release mouse\n"
              << "  Left click    Capture mouse again\n"
              << "Free camera: WASD, Space/Ctrl, Shift for speed\n";

    while (!glfwWindowShouldClose(window))
    {
        const double currentTime = glfwGetTime();
        const float deltaTime = static_cast<float>(std::min(currentTime - previousTime, 0.35));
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

        if (keyPressedOnce(window, GLFW_KEY_C, cameraKeyWasPressed))
            camera.toggleMode();

        if (keyPressedOnce(window, GLFW_KEY_R, resetKeyWasPressed))
            car.reset(terrain);

        if (camera.isFreeMode())
        {
            car.clearInput();
            camera.processKeyboard(window, deltaTime);
            terrain.update(camera.getPosition());
        }
        else
        {
            car.processInput(window, deltaTime);
            terrain.update(car.getPosition());
        }

        if (!broadPhaseOptimized)
        {
            physics.optimizeBroadPhase();
            broadPhaseOptimized = true;
        }
        physics.update(deltaTime);
        car.updateFromPhysics(deltaTime, physics.interpolationAlpha());

        if (camera.isFreeMode())
            terrain.update(camera.getPosition());
        else
        {
            terrain.update(car.getPosition());
            camera.updateFollow(car.getPosition(), car.getForward(), deltaTime, car.getSpeed());
        }

        glfwGetFramebufferSize(window, &width, &height);
        if (width > 0 && height > 0)
        {
            const float aspectRatio = static_cast<float>(width) / static_cast<float>(height);
            constexpr float fovRadians = glm::radians(60.0f);
            const glm::mat4 projection = glm::perspective(fovRadians, aspectRatio, 0.1f, 3000.0f);
            const glm::mat4 view = camera.viewMatrix();

            shadowMap.update(view, fovRadians, aspectRatio, sunDirection);
            for (int cascade = 0; cascade < ShadowMap::cascadeCount; ++cascade)
            {
                shadowMap.beginCascade(cascade);
                terrain.drawShadow(shadowMap.depthShader());
                car.drawShadow(shadowMap.depthShader());
            }
            shadowMap.end();

            postProcessor.beginScene(width, height);

            const glm::vec3 clearColor = glm::pow(fogColor, glm::vec3(2.2f));
            glClearColor(clearColor.r, clearColor.g, clearColor.b, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            glActiveTexture(GL_TEXTURE5);
            glBindTexture(GL_TEXTURE_CUBE_MAP, skybox.irradianceTexture());
            glActiveTexture(GL_TEXTURE6);
            glBindTexture(GL_TEXTURE_CUBE_MAP, skybox.prefilterTexture());
            glActiveTexture(GL_TEXTURE7);
            glBindTexture(GL_TEXTURE_2D, skybox.brdfLutTexture());
            glActiveTexture(GL_TEXTURE8);
            glBindTexture(GL_TEXTURE_2D_ARRAY, shadowMap.textureArray());

            const auto& lightMatrices = shadowMap.lightSpaceMatrices();
            const glm::vec3 cascadeSplits = shadowMap.cascadeSplits();
            const glm::vec3 cascadeTexelSizes = shadowMap.cascadeTexelSizes();
            const auto bindEnvironmentUniforms = [&](const Shader& shader) {
                shader.setInt("uIrradianceMap", 5);
                shader.setInt("uPrefilterMap", 6);
                shader.setInt("uBrdfLut", 7);
                shader.setInt("uShadowMap", 8);
                shader.setMat4("uLightSpaceMatrices[0]", lightMatrices[0]);
                shader.setMat4("uLightSpaceMatrices[1]", lightMatrices[1]);
                shader.setMat4("uLightSpaceMatrices[2]", lightMatrices[2]);
                shader.setVec3("uCascadeSplits", cascadeSplits);
                shader.setVec3("uCascadeTexelSizes", cascadeTexelSizes);
            };

            terrainShader.use();
            terrainShader.setMat4("uView", view);
            terrainShader.setMat4("uProjection", projection);
            terrainShader.setVec3("uSunDirection", sunDirection);
            terrainShader.setVec3("uCameraPosition", camera.getPosition());
            terrainShader.setVec3("uFogColor", fogColor);
            terrainShader.setVec3("uCarPosition", car.getPosition());
            terrainShader.setVec3("uCarForward", car.getForward());
            bindEnvironmentUniforms(terrainShader);
            terrain.draw(terrainShader);

            modelShader.use();
            modelShader.setMat4("uView", view);
            modelShader.setMat4("uProjection", projection);
            modelShader.setVec3("uSunDirection", sunDirection);
            modelShader.setVec3("uCameraPosition", camera.getPosition());
            modelShader.setVec3("uFogColor", fogColor);
            bindEnvironmentUniforms(modelShader);
            car.draw(modelShader);

            skyboxShader.use();
            const glm::mat4 skyboxView = glm::mat4(glm::mat3(view));
            skyboxShader.setMat4("uView", skyboxView);
            skyboxShader.setMat4("uProjection", projection);
            skyboxShader.setInt("uSkybox", 0);
            skybox.draw();

            postProcessor.endSceneAndPresent(width, height);
        }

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
        "OpenRoad - Vehicle Physics",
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
