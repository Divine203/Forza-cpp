#include "AudioManager.h"

#include "Camera.h"
#include "Car.h"

#include <AL/al.h>
#include <AL/alc.h>
#include <glm/gtc/matrix_inverse.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
struct MonoWav
{
    ALsizei sampleRate = 0;
    std::vector<std::int16_t> samples;
};

std::uint16_t readU16(const std::vector<std::uint8_t>& bytes, std::size_t offset)
{
    return static_cast<std::uint16_t>(bytes[offset])
        | static_cast<std::uint16_t>(bytes[offset + 1] << 8);
}

std::uint32_t readU32(const std::vector<std::uint8_t>& bytes, std::size_t offset)
{
    return static_cast<std::uint32_t>(bytes[offset])
        | (static_cast<std::uint32_t>(bytes[offset + 1]) << 8)
        | (static_cast<std::uint32_t>(bytes[offset + 2]) << 16)
        | (static_cast<std::uint32_t>(bytes[offset + 3]) << 24);
}

bool hasFourCC(const std::vector<std::uint8_t>& bytes, std::size_t offset, const char* value)
{
    return bytes[offset] == static_cast<std::uint8_t>(value[0])
        && bytes[offset + 1] == static_cast<std::uint8_t>(value[1])
        && bytes[offset + 2] == static_cast<std::uint8_t>(value[2])
        && bytes[offset + 3] == static_cast<std::uint8_t>(value[3]);
}

std::int32_t decodePcmSample(const std::uint8_t* sample, std::uint16_t bitsPerSample)
{
    switch (bitsPerSample)
    {
    case 8:
        return (static_cast<std::int32_t>(sample[0]) - 128) * 256;
    case 16:
    {
        const std::int32_t value = static_cast<std::int32_t>(sample[0])
            | (static_cast<std::int32_t>(sample[1]) << 8);
        return value >= 0x8000 ? value - 0x10000 : value;
    }
    case 24:
    {
        std::int32_t value = static_cast<std::int32_t>(sample[0])
            | (static_cast<std::int32_t>(sample[1]) << 8)
            | (static_cast<std::int32_t>(sample[2]) << 16);
        if ((value & 0x00800000) != 0)
            value -= 0x01000000;
        return value / 256;
    }
    case 32:
    {
        const std::int64_t value = static_cast<std::int64_t>(sample[0])
            | (static_cast<std::int64_t>(sample[1]) << 8)
            | (static_cast<std::int64_t>(sample[2]) << 16)
            | (static_cast<std::int64_t>(sample[3]) << 24);
        const std::int64_t signedValue = value >= 0x80000000LL
            ? value - 0x100000000LL
            : value;
        return static_cast<std::int32_t>(signedValue / 65536);
    }
    default:
        throw std::runtime_error("Unsupported PCM WAV bit depth.");
    }
}

MonoWav loadMonoWav(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
        throw std::runtime_error("Could not open audio file: " + path);

    std::vector<std::uint8_t> bytes;
    bytes.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    if (bytes.size() < 12 || !hasFourCC(bytes, 0, "RIFF") || !hasFourCC(bytes, 8, "WAVE"))
        throw std::runtime_error("Invalid WAV file: " + path);

    std::uint16_t format = 0;
    std::uint16_t channelCount = 0;
    std::uint16_t blockAlign = 0;
    std::uint16_t bitsPerSample = 0;
    std::uint32_t sampleRate = 0;
    std::size_t dataOffset = 0;
    std::size_t dataSize = 0;

    std::size_t offset = 12;
    while (offset + 8 <= bytes.size())
    {
        const std::uint32_t chunkSize = readU32(bytes, offset + 4);
        const std::size_t chunkOffset = offset + 8;
        if (chunkSize > bytes.size() - chunkOffset)
            throw std::runtime_error("Truncated WAV chunk in: " + path);

        if (hasFourCC(bytes, offset, "fmt "))
        {
            if (chunkSize < 16)
                throw std::runtime_error("Invalid WAV format chunk in: " + path);
            format = readU16(bytes, chunkOffset);
            if (format == 0xfffe)
            {
                constexpr std::array<std::uint8_t, 12> pcmGuidTail = {{
                    0x00, 0x00, 0x10, 0x00, 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71
                }};
                const bool pcmSubtype = chunkSize >= 40
                    && readU16(bytes, chunkOffset + 16) >= 22
                    && readU32(bytes, chunkOffset + 24) == 1
                    && std::equal(
                        pcmGuidTail.begin(),
                        pcmGuidTail.end(),
                        bytes.begin() + static_cast<std::ptrdiff_t>(chunkOffset + 28));
                if (!pcmSubtype)
                    throw std::runtime_error("Unsupported extensible WAV subtype: " + path);
                format = 1;
            }
            channelCount = readU16(bytes, chunkOffset + 2);
            sampleRate = readU32(bytes, chunkOffset + 4);
            blockAlign = readU16(bytes, chunkOffset + 12);
            bitsPerSample = readU16(bytes, chunkOffset + 14);
        }
        else if (hasFourCC(bytes, offset, "data"))
        {
            dataOffset = chunkOffset;
            dataSize = chunkSize;
        }

        offset = chunkOffset + chunkSize + (chunkSize & 1);
    }

    if (format != 1 || channelCount == 0 || channelCount > 8 || sampleRate == 0
        || sampleRate > static_cast<std::uint32_t>(std::numeric_limits<ALsizei>::max())
        || (bitsPerSample != 8 && bitsPerSample != 16 && bitsPerSample != 24 && bitsPerSample != 32)
        || blockAlign != channelCount * (bitsPerSample / 8)
        || dataSize == 0 || dataSize % blockAlign != 0
        || dataOffset > bytes.size() || dataSize > bytes.size() - dataOffset)
        throw std::runtime_error("Unsupported or malformed PCM WAV file: " + path);

    const std::size_t frameCount = dataSize / blockAlign;
    MonoWav wav;
    wav.sampleRate = static_cast<ALsizei>(sampleRate);
    wav.samples.reserve(frameCount);
    const std::size_t bytesPerSample = bitsPerSample / 8;
    for (std::size_t frame = 0; frame < frameCount; ++frame)
    {
        std::int64_t sum = 0;
        for (std::uint16_t channel = 0; channel < channelCount; ++channel)
        {
            const std::size_t sampleOffset = dataOffset + frame * blockAlign + channel * bytesPerSample;
            sum += decodePcmSample(bytes.data() + sampleOffset, bitsPerSample);
        }
        const std::int64_t monoSample = sum / channelCount;
        wav.samples.push_back(static_cast<std::int16_t>(std::clamp<std::int64_t>(
            monoSample, -32768, 32767)));
    }
    return wav;
}

void checkAlError(const char* operation)
{
    const ALenum error = alGetError();
    if (error != AL_NO_ERROR)
        throw std::runtime_error(std::string("OpenAL error during ") + operation + ": " + std::to_string(error));
}

float smoothstep(float edge0, float edge1, float value)
{
    const float t = std::clamp((value - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

void configureLoopingSource(ALuint source, ALuint buffer, float referenceDistance, float maxDistance)
{
    alSourcei(source, AL_BUFFER, static_cast<ALint>(buffer));
    alSourcei(source, AL_LOOPING, AL_TRUE);
    alSourcef(source, AL_REFERENCE_DISTANCE, referenceDistance);
    alSourcef(source, AL_MAX_DISTANCE, maxDistance);
    alSourcef(source, AL_ROLLOFF_FACTOR, 1.0f);
    alSourcePlay(source);
}
}

struct AudioManager::Impl
{
    enum BufferIndex
    {
        EngineIdle,
        EngineMid,
        EngineHigh,
        TireSkid,
        Wind,
        Crash,
        BufferCount
    };

    enum SourceIndex
    {
        IdleSource,
        MidSource,
        HighSource,
        SkidSource,
        WindSource,
        CrashSource,
        SourceCount
    };

    explicit Impl(const std::string& audioDirectory)
    {
        try
        {
            device = alcOpenDevice(nullptr);
            if (!device)
                throw std::runtime_error("Could not open the default OpenAL audio device.");

            context = alcCreateContext(device, nullptr);
            if (!context || alcMakeContextCurrent(context) == ALC_FALSE)
                throw std::runtime_error("Could not create or activate the OpenAL context.");

            alDistanceModel(AL_INVERSE_DISTANCE_CLAMPED);
            const std::array<const char*, BufferCount> fileNames = {{
                "engine_idle.wav",
                "engine_mid.wav",
                "engine_high.wav",
                "tire_skid.wav",
                "wind.wav",
                "crash.wav"
            }};

            alGenBuffers(BufferCount, buffers.data());
            checkAlError("creating audio buffers");
            for (std::size_t index = 0; index < fileNames.size(); ++index)
            {
                MonoWav wav = loadMonoWav(audioDirectory + "/" + fileNames[index]);
                const std::size_t byteSize = wav.samples.size() * sizeof(std::int16_t);
                if (byteSize > static_cast<std::size_t>(std::numeric_limits<ALsizei>::max()))
                    throw std::runtime_error(std::string("Audio file is too large: ") + fileNames[index]);

                alBufferData(
                    buffers[index],
                    AL_FORMAT_MONO16,
                    wav.samples.data(),
                    static_cast<ALsizei>(byteSize),
                    wav.sampleRate);
                checkAlError(fileNames[index]);
            }

            alGenSources(SourceCount, sources.data());
            checkAlError("creating audio sources");
            configureLoopingSource(sources[IdleSource], buffers[EngineIdle], 6.0f, 180.0f);
            configureLoopingSource(sources[MidSource], buffers[EngineMid], 6.0f, 180.0f);
            configureLoopingSource(sources[HighSource], buffers[EngineHigh], 6.0f, 180.0f);
            configureLoopingSource(sources[SkidSource], buffers[TireSkid], 5.0f, 140.0f);
            alSourcef(sources[MidSource], AL_GAIN, 0.0f);
            alSourcef(sources[HighSource], AL_GAIN, 0.0f);
            alSourcef(sources[SkidSource], AL_GAIN, 0.0f);
            alSourcei(sources[WindSource], AL_BUFFER, static_cast<ALint>(buffers[Wind]));
            alSourcei(sources[WindSource], AL_LOOPING, AL_TRUE);
            alSourcei(sources[WindSource], AL_SOURCE_RELATIVE, AL_TRUE);
            alSource3f(sources[WindSource], AL_POSITION, 0.0f, 0.0f, 0.0f);
            alSourcef(sources[WindSource], AL_ROLLOFF_FACTOR, 0.0f);
            alSourcef(sources[WindSource], AL_GAIN, 0.0f);
            alSourcePlay(sources[WindSource]);
            alSourcei(sources[CrashSource], AL_BUFFER, static_cast<ALint>(buffers[Crash]));
            alSourcef(sources[CrashSource], AL_REFERENCE_DISTANCE, 5.0f);
            alSourcef(sources[CrashSource], AL_MAX_DISTANCE, 120.0f);
            alSourcef(sources[CrashSource], AL_ROLLOFF_FACTOR, 1.0f);
            checkAlError("configuring audio sources");
        }
        catch (...)
        {
            shutdown();
            throw;
        }
    }

    ~Impl()
    {
        shutdown();
    }

    void shutdown()
    {
        if (context)
        {
            alcMakeContextCurrent(context);
            for (ALuint source : sources)
            {
                if (source != 0)
                    alDeleteSources(1, &source);
            }
            for (ALuint buffer : buffers)
            {
                if (buffer != 0)
                    alDeleteBuffers(1, &buffer);
            }
            alcMakeContextCurrent(nullptr);
            alcDestroyContext(context);
            context = nullptr;
        }
        if (device)
        {
            alcCloseDevice(device);
            device = nullptr;
        }
    }

    ALCdevice* device = nullptr;
    ALCcontext* context = nullptr;
    std::array<ALuint, BufferCount> buffers = {};
    std::array<ALuint, SourceCount> sources = {};
    float smoothedEngineRPM = 1000.0f;
    float smoothedSkid = 0.0f;
};

AudioManager::AudioManager(const std::string& audioDirectory)
    : impl(std::make_unique<Impl>(audioDirectory))
{
}

AudioManager::~AudioManager() = default;

void AudioManager::update(Car& car, const Camera& camera, float deltaTime)
{
    using SourceIndex = Impl::SourceIndex;
    constexpr SourceIndex IdleSource = Impl::IdleSource;
    constexpr SourceIndex MidSource = Impl::MidSource;
    constexpr SourceIndex HighSource = Impl::HighSource;
    constexpr SourceIndex SkidSource = Impl::SkidSource;
    constexpr SourceIndex WindSource = Impl::WindSource;
    constexpr SourceIndex CrashSource = Impl::CrashSource;

    const glm::mat4 worldFromView = glm::inverse(camera.viewMatrix());
    const glm::vec3 listenerPosition = camera.getPosition();
    const glm::vec3 listenerForward = glm::normalize(-glm::vec3(worldFromView[2]));
    const glm::vec3 listenerUp = glm::normalize(glm::vec3(worldFromView[1]));
    const std::array<ALfloat, 6> orientation = {{
        listenerForward.x, listenerForward.y, listenerForward.z,
        listenerUp.x, listenerUp.y, listenerUp.z
    }};
    alListener3f(AL_POSITION, listenerPosition.x, listenerPosition.y, listenerPosition.z);
    alListenerfv(AL_ORIENTATION, orientation.data());

    const glm::vec3 carPosition = car.getPosition();
    for (SourceIndex source : {IdleSource, MidSource, HighSource, SkidSource})
        alSource3f(impl->sources[source], AL_POSITION, carPosition.x, carPosition.y, carPosition.z);

    const float rpm = std::clamp(car.getEngineRPM(), 1000.0f, 11000.0f);
    const float rpmResponse = rpm > impl->smoothedEngineRPM ? 0.9f : 3.0f;
    const float rpmBlend = 1.0f - std::exp(-rpmResponse * std::min(deltaTime, 0.1f));
    impl->smoothedEngineRPM += (rpm - impl->smoothedEngineRPM) * rpmBlend;
    const float audioRPM = impl->smoothedEngineRPM;
    const float idleWeight = 1.0f - smoothstep(2200.0f, 4100.0f, audioRPM);
    const float midWeight = smoothstep(1800.0f, 4300.0f, audioRPM)
        * (1.0f - smoothstep(6500.0f, 8500.0f, audioRPM));
    const float highWeight = smoothstep(6200.0f, 9500.0f, audioRPM);
    alSourcef(impl->sources[IdleSource], AL_GAIN, idleWeight * 0.8f);
    alSourcef(impl->sources[MidSource], AL_GAIN, midWeight * 0.65f);
    alSourcef(impl->sources[HighSource], AL_GAIN, highWeight * 0.55f);
    alSourcef(impl->sources[IdleSource], AL_PITCH, std::clamp(audioRPM / 1800.0f, 0.75f, 1.45f));
    alSourcef(impl->sources[MidSource], AL_PITCH, std::clamp(audioRPM / 5000.0f, 0.7f, 1.5f));
    alSourcef(impl->sources[HighSource], AL_PITCH, std::clamp(audioRPM / 8200.0f, 0.7f, 1.35f));

    const float blend = 1.0f - std::exp(-8.0f * std::min(deltaTime, 0.1f));
    impl->smoothedSkid += (car.getSkidAmount() - impl->smoothedSkid) * blend;
    alSourcef(impl->sources[SkidSource], AL_GAIN, impl->smoothedSkid * 0.8f);

    const float speed = car.getSpeed();
    const float windAmount = smoothstep(8.0f, 55.0f, speed);
    alSourcef(impl->sources[WindSource], AL_GAIN, windAmount * 0.4f);
    alSourcef(impl->sources[WindSource], AL_PITCH, std::clamp(0.75f + speed * 0.008f, 0.75f, 1.3f));

    const float crashGain = car.consumeCrashSoundGain();
    if (crashGain > 0.0f)
    {
        alSourceStop(impl->sources[CrashSource]);
        alSourcef(impl->sources[CrashSource], AL_GAIN, crashGain);
        alSource3f(impl->sources[CrashSource], AL_POSITION, carPosition.x, carPosition.y, carPosition.z);
        alSourcePlay(impl->sources[CrashSource]);
    }
    checkAlError("updating audio playback");
}
