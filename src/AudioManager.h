#pragma once

#include <memory>
#include <string>

class Camera;
class Car;

class AudioManager
{
public:
    explicit AudioManager(const std::string& audioDirectory);
    ~AudioManager();

    AudioManager(const AudioManager&) = delete;
    AudioManager& operator=(const AudioManager&) = delete;

    void update(Car& car, const Camera& camera, float deltaTime);

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
