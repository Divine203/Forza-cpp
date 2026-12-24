#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "AudioManager.h"
#include "Camera.h"
#include "Car.h"
#include "PhysicsWorld.h"
#include "PostProcessor.h"
#include "Shader.h"
#include "ShadowMap.h"
#include "Skybox.h"
#include "Terrain.h"
#include "WorldProps.h"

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

    const std::array<Atmosphere, 4> atmospherePresets = {{
        {
            glm::normalize(glm::vec3(-0.68f, 0.42f, -0.60f)),
            glm::vec3(3.2f, 2.75f, 2.25f),
            glm::pow(glm::vec3(0.13f, 0.36f, 0.76f), glm::vec3(2.2f)),
            glm::pow(glm::vec3(0.68f, 0.81f, 0.94f), glm::vec3(2.2f)),
            glm::pow(glm::vec3(0.98f, 0.78f, 0.56f), glm::vec3(2.2f)) * 1.35f
        },
        {
            glm::normalize(glm::vec3(-0.78f, 0.20f, -0.59f)),
            glm::vec3(3.8f, 2.15f, 1.15f),
            glm::pow(glm::vec3(0.12f, 0.25f, 0.56f), glm::vec3(2.2f)),
            glm::pow(glm::vec3(0.62f, 0.66f, 0.80f), glm::vec3(2.2f)),
            glm::pow(glm::vec3(1.00f, 0.56f, 0.26f), glm::vec3(2.2f)) * 1.60f
        },
        {
            glm::normalize(glm::vec3(-0.45f, 0.80f, 0.35f)),
            glm::vec3(2.9f, 2.80f, 2.65f),
            glm::pow(glm::vec3(0.16f, 0.42f, 0.78f), glm::vec3(2.2f)),
            glm::pow(glm::vec3(0.72f, 0.86f, 0.96f), glm::vec3(2.2f)),
            glm::pow(glm::vec3(0.92f, 0.90f, 0.84f), glm::vec3(2.2f)) * 1.15f
        },
        {
            glm::normalize(glm::vec3(-0.25f, -0.35f, -0.60f)),
            glm::vec3(0.08f, 0.12f, 0.18f),
            glm::pow(glm::vec3(0.015f, 0.035f, 0.10f), glm::vec3(2.2f)),
            glm::pow(glm::vec3(0.025f, 0.055f, 0.12f), glm::vec3(2.2f)),
            glm::pow(glm::vec3(0.08f, 0.10f, 0.16f), glm::vec3(2.2f)) * 0.35f
        }
    }};
    const std::array<const char*, 4> atmosphereNames = {"Late Afternoon", "Golden Hour", "High Noon", "Night"};
    size_t atmosphereIndex = 0;

    Shader terrainShader(shaderPath("terrain.vert"), shaderPath("terrain.frag"));
    Shader skyboxShader(shaderPath("skybox.vert"), shaderPath("skybox.frag"));
    Shader modelShader(shaderPath("model.vert"), shaderPath("model.frag"));
    PostProcessor postProcessor(OPENROAD_SHADER_DIR);
    ShadowMap shadowMap(OPENROAD_SHADER_DIR);
    PhysicsWorld physics;
    Terrain terrain(physics);
    Car car(assetPath("black-lambo.glb"), terrain, physics);
    AudioManager audio(assetPath("audio"));
    WorldProps worldProps(OPENROAD_ASSET_DIR);
    Skybox skybox(atmospherePresets[atmosphereIndex], OPENROAD_SHADER_DIR);

    bool escapeWasPressed = false;
    bool mouseButtonWasPressed = false;
    bool cameraKeyWasPressed = false;
    bool resetKeyWasPressed = false;
    bool timeKeyWasPressed = false;
    bool nightKeyWasPressed = false;
    bool mouseCaptured = true;
    bool terrainChanged = false;
    float smoothedSpeedFactor = 0.0f;
    double previousTime = glfwGetTime();

    std::cout << "Driving controls:\n"
              << "  W/S           Accelerate / brake and reverse\n"
              << "  A/D           Steer\n"
              << "  Space         Handbrake / drift\n"
              << "  Mouse         Orbit the follow camera\n"
              << "  R             Reset the car\n"
              << "  C             Toggle follow / free camera\n"
              << "  T             Cycle time of day\n"
              << "  1             Night\n"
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

        if (keyPressedOnce(window, GLFW_KEY_1, nightKeyWasPressed))
        {
            atmosphereIndex = 3;
            skybox.updateAtmosphere(atmospherePresets[atmosphereIndex]);
            std::cout << "Atmosphere: " << atmosphereNames[atmosphereIndex] << '\n';
        }

        if (keyPressedOnce(window, GLFW_KEY_T, timeKeyWasPressed))
        {
            atmosphereIndex = (atmosphereIndex + 1) % atmospherePresets.size();
            skybox.updateAtmosphere(atmospherePresets[atmosphereIndex]);
            std::cout << "Atmosphere: " << atmosphereNames[atmosphereIndex] << '\n';
        }

        if (camera.isFreeMode())
        {
            car.clearInput();
            camera.processKeyboard(window, deltaTime);
            terrainChanged |= terrain.update(camera.getPosition());
        }
        else
        {
            car.processInput(window, deltaTime);
            terrainChanged |= terrain.update(car.getPosition());
        }

        if (terrainChanged)
        {
            physics.optimizeBroadPhase();
            terrainChanged = false;
        }
        physics.update(deltaTime);
        car.updateFromPhysics(deltaTime, physics.interpolationAlpha());

        if (camera.isFreeMode())
        {
            terrainChanged |= terrain.update(camera.getPosition());
            worldProps.update(camera.getPosition(), terrain);
        }
        else
        {
            terrainChanged |= terrain.update(car.getPosition());
            worldProps.update(car.getPosition(), terrain);
            camera.updateFollow(car.getPosition(), car.getForward(), deltaTime, car.getSpeed());
        }
        audio.update(car, camera, deltaTime);

        const float targetSpeedFactor = camera.isFreeMode()
            ? 0.0f
            : std::clamp((car.getSpeed() - 30.0f) / 85.0f, 0.0f, 1.0f);
        const float speedBlend = 1.0f - std::exp(-6.0f * std::min(deltaTime, 0.05f));
        smoothedSpeedFactor = glm::mix(smoothedSpeedFactor, targetSpeedFactor, speedBlend);

        glfwGetFramebufferSize(window, &width, &height);
        if (width > 0 && height > 0)
        {
            const Atmosphere& atmosphere = atmospherePresets[atmosphereIndex];
            const float aspectRatio = static_cast<float>(width) / static_cast<float>(height);
            const float fovRadians = glm::radians(60.0f + smoothedSpeedFactor * 13.0f);
            const glm::mat4 projection = glm::perspective(fovRadians, aspectRatio, 0.1f, 3000.0f);
            const glm::mat4 view = camera.viewMatrix();
            const glm::mat4 viewProjection = projection * view;

            shadowMap.update(view, fovRadians, aspectRatio, atmosphere.sunDirection);
            for (int cascade = 0; cascade < ShadowMap::cascadeCount; ++cascade)
            {
                shadowMap.beginCascade(cascade);
                terrain.drawShadow(shadowMap.depthShader());
                car.drawShadow(shadowMap.depthShader());
                if (cascade == 0)
                    worldProps.drawShadow(shadowMap.depthShader(), camera.getPosition(), 40.0f);
                else if (cascade == 1)
                    worldProps.drawShadow(shadowMap.depthShader(), camera.getPosition(), 115.0f);
            }
            shadowMap.end();

            postProcessor.beginScene(width, height);

            glClearColor(atmosphere.horizonColor.r, atmosphere.horizonColor.g, atmosphere.horizonColor.b, 1.0f);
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
                const glm::vec3 carForward = car.getForward();
                const glm::vec3 carRight = glm::normalize(glm::cross(carForward, glm::vec3(0.0f, 1.0f, 0.0f)));
                const glm::vec3 headlightBase = car.getPosition() + carForward * 1.7f + glm::vec3(0.0f, -0.15f, 0.0f);
                shader.setVec3("uSunDirection", atmosphere.sunDirection);
                shader.setVec3("uSunRadiance", atmosphere.sunRadiance);
                shader.setVec3("uHorizonColor", atmosphere.horizonColor);
                shader.setVec3("uSunHazeColor", atmosphere.sunHazeColor);
                shader.setVec3("uCameraPosition", camera.getPosition());
                shader.setVec3("uHeadlightPositions[0]", headlightBase - carRight * 0.62f);
                shader.setVec3("uHeadlightPositions[1]", headlightBase + carRight * 0.62f);
                shader.setVec3("uHeadlightDirection", glm::normalize(carForward + glm::vec3(0.0f, -0.06f, 0.0f)));
                shader.setInt("uHeadlightsEnabled", atmosphereIndex == 3 ? 1 : 0);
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
            terrainShader.setVec3("uCarPosition", car.getPosition());
            terrainShader.setVec3("uCarForward", car.getForward());
            bindEnvironmentUniforms(terrainShader);
            terrain.draw(terrainShader, viewProjection);

            modelShader.use();
            modelShader.setMat4("uView", view);
            modelShader.setMat4("uProjection", projection);
            bindEnvironmentUniforms(modelShader);
            car.draw(modelShader);
            worldProps.draw(modelShader, viewProjection, camera.getPosition());

            skyboxShader.use();
            const glm::mat4 skyboxView = glm::mat4(glm::mat3(view));
            skyboxShader.setMat4("uView", skyboxView);
            skyboxShader.setMat4("uProjection", projection);
            skyboxShader.setVec3("uSunDirection", atmosphere.sunDirection);
            skyboxShader.setVec3("uSunRadiance", atmosphere.sunRadiance);
            skyboxShader.setVec3("uZenithColor", atmosphere.zenithColor);
            skyboxShader.setVec3("uHorizonColor", atmosphere.horizonColor);
            skyboxShader.setVec3("uSunHazeColor", atmosphere.sunHazeColor);
            skyboxShader.setFloat("uTime", static_cast<float>(currentTime));
            skyboxShader.setInt("uSkybox", 0);
            skybox.draw();

            postProcessor.endSceneAndPresent(width, height, smoothedSpeedFactor);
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
