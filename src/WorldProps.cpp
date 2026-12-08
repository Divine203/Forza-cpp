#include "WorldProps.h"

#include "RoadPath.h"
#include "Shader.h"
#include "Terrain.h"
#include "TerrainChunk.h"

#include <GL/glew.h>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace
{
float hashToUnit(int x, int z, int index, uint32_t salt)
{
    uint32_t h = static_cast<uint32_t>(x) * 374761393u +
                 static_cast<uint32_t>(z) * 668265263u +
                 static_cast<uint32_t>(index) * 1442695041u +
                 salt * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

float smoothValueNoise(float x, float z)
{
    const int ix = static_cast<int>(std::floor(x));
    const int iz = static_cast<int>(std::floor(z));
    const float fx = x - static_cast<float>(ix);
    const float fz = z - static_cast<float>(iz);
    const float ux = fx * fx * (3.0f - 2.0f * fx);
    const float uz = fz * fz * (3.0f - 2.0f * fz);

    const float a = hashToUnit(ix, iz, 0, 91u);
    const float b = hashToUnit(ix + 1, iz, 0, 91u);
    const float c = hashToUnit(ix, iz + 1, 0, 91u);
    const float d = hashToUnit(ix + 1, iz + 1, 0, 91u);

    return glm::mix(glm::mix(a, b, ux), glm::mix(c, d, ux), uz);
}

float terrainSlope(const Terrain& terrain, float x, float z)
{
    const float hL = terrain.heightAt(x - 1.5f, z);
    const float hR = terrain.heightAt(x + 1.5f, z);
    const float hD = terrain.heightAt(x, z - 1.5f);
    const float hU = terrain.heightAt(x, z + 1.5f);
    const glm::vec3 normal = glm::normalize(glm::vec3(hL - hR, 3.0f, hD - hU));
    return 1.0f - std::clamp(normal.y, 0.0f, 1.0f);
}

glm::mat4 composeTransform(
    const glm::vec3& position,
    float yaw,
    float tiltX,
    float tiltZ,
    const glm::vec3& scale)
{
    glm::mat4 transform = glm::translate(glm::mat4(1.0f), position);
    transform = glm::rotate(transform, yaw, glm::vec3(0.0f, 1.0f, 0.0f));
    transform = glm::rotate(transform, tiltX, glm::vec3(1.0f, 0.0f, 0.0f));
    transform = glm::rotate(transform, tiltZ, glm::vec3(0.0f, 0.0f, 1.0f));
    transform = glm::scale(transform, scale);
    return transform;
}

std::array<glm::vec4, 6> extractFrustumPlanes(const glm::mat4& vp)
{
    std::array<glm::vec4, 6> planes{};
    const glm::vec4 row0(vp[0][0], vp[1][0], vp[2][0], vp[3][0]);
    const glm::vec4 row1(vp[0][1], vp[1][1], vp[2][1], vp[3][1]);
    const glm::vec4 row2(vp[0][2], vp[1][2], vp[2][2], vp[3][2]);
    const glm::vec4 row3(vp[0][3], vp[1][3], vp[2][3], vp[3][3]);

    planes[0] = row3 + row0; // Left
    planes[1] = row3 - row0; // Right
    planes[2] = row3 + row1; // Bottom
    planes[3] = row3 - row1; // Top
    planes[4] = row3 + row2; // Near
    planes[5] = row3 - row2; // Far

    for (glm::vec4& plane : planes)
    {
        const float len = glm::length(glm::vec3(plane));
        if (len > 1e-6f)
            plane /= len;
    }
    return planes;
}

void filterFrustumAndDistance(
    const std::vector<glm::mat4>& source,
    const std::array<glm::vec4, 6>& planes,
    const glm::vec3& cameraPos,
    float maxDistance,
    float boundRadius,
    std::vector<glm::mat4>& outVisible)
{
    outVisible.clear();
    const float maxDistSq = maxDistance * maxDistance;
    for (const glm::mat4& m : source)
    {
        const glm::vec3 pos(m[3]);
        const glm::vec3 delta = pos - cameraPos;
        if (glm::dot(delta, delta) > maxDistSq)
            continue;

        bool inside = true;
        for (const glm::vec4& plane : planes)
        {
            if (plane.x * pos.x + plane.y * pos.y + plane.z * pos.z + plane.w < -boundRadius)
            {
                inside = false;
                break;
            }
        }
        if (inside)
            outVisible.push_back(m);
    }
}

void filterDistanceOnly(
    const std::vector<glm::mat4>& source,
    const glm::vec3& cameraPos,
    float maxDistance,
    std::vector<glm::mat4>& outVisible)
{
    outVisible.clear();
    const float maxDistSq = maxDistance * maxDistance;
    for (const glm::mat4& m : source)
    {
        const glm::vec3 delta = glm::vec3(m[3]) - cameraPos;
        if (glm::dot(delta, delta) <= maxDistSq)
            outVisible.push_back(m);
    }
}
}

void WorldProps::ProceduralBoxMesh::create(const glm::vec3& halfExtents, const glm::vec3& offset)
{
    struct BoxVertex
    {
        glm::vec3 pos;
        glm::vec3 normal;
        glm::vec2 uv;
        glm::vec4 tangent;
    };

    const float x = halfExtents.x;
    const float y = halfExtents.y;
    const float z = halfExtents.z;

    const std::vector<BoxVertex> vertices = {
        // +Z
        {offset + glm::vec3(-x, -y,  z), {0, 0, 1}, {0, 0}, {1, 0, 0, 1}},
        {offset + glm::vec3( x, -y,  z), {0, 0, 1}, {1, 0}, {1, 0, 0, 1}},
        {offset + glm::vec3( x,  y,  z), {0, 0, 1}, {1, 1}, {1, 0, 0, 1}},
        {offset + glm::vec3(-x,  y,  z), {0, 0, 1}, {0, 1}, {1, 0, 0, 1}},
        // -Z
        {offset + glm::vec3( x, -y, -z), {0, 0, -1}, {0, 0}, {-1, 0, 0, 1}},
        {offset + glm::vec3(-x, -y, -z), {0, 0, -1}, {1, 0}, {-1, 0, 0, 1}},
        {offset + glm::vec3(-x,  y, -z), {0, 0, -1}, {1, 1}, {-1, 0, 0, 1}},
        {offset + glm::vec3( x,  y, -z), {0, 0, -1}, {0, 1}, {-1, 0, 0, 1}},
        // +X
        {offset + glm::vec3( x, -y,  z), {1, 0, 0}, {0, 0}, {0, 0, -1, 1}},
        {offset + glm::vec3( x, -y, -z), {1, 0, 0}, {1, 0}, {0, 0, -1, 1}},
        {offset + glm::vec3( x,  y, -z), {1, 0, 0}, {1, 1}, {0, 0, -1, 1}},
        {offset + glm::vec3( x,  y,  z), {1, 0, 0}, {0, 1}, {0, 0, -1, 1}},
        // -X
        {offset + glm::vec3(-x, -y, -z), {-1, 0, 0}, {0, 0}, {0, 0, 1, 1}},
        {offset + glm::vec3(-x, -y,  z), {-1, 0, 0}, {1, 0}, {0, 0, 1, 1}},
        {offset + glm::vec3(-x,  y,  z), {-1, 0, 0}, {1, 1}, {0, 0, 1, 1}},
        {offset + glm::vec3(-x,  y, -z), {-1, 0, 0}, {0, 1}, {0, 0, 1, 1}},
        // +Y
        {offset + glm::vec3(-x,  y,  z), {0, 1, 0}, {0, 0}, {1, 0, 0, 1}},
        {offset + glm::vec3( x,  y,  z), {0, 1, 0}, {1, 0}, {1, 0, 0, 1}},
        {offset + glm::vec3( x,  y, -z), {0, 1, 0}, {1, 1}, {1, 0, 0, 1}},
        {offset + glm::vec3(-x,  y, -z), {0, 1, 0}, {0, 1}, {1, 0, 0, 1}},
        // -Y
        {offset + glm::vec3(-x, -y, -z), {0, -1, 0}, {0, 0}, {1, 0, 0, 1}},
        {offset + glm::vec3( x, -y, -z), {0, -1, 0}, {1, 0}, {1, 0, 0, 1}},
        {offset + glm::vec3( x, -y,  z), {0, -1, 0}, {1, 1}, {1, 0, 0, 1}},
        {offset + glm::vec3(-x, -y,  z), {0, -1, 0}, {0, 1}, {1, 0, 0, 1}}
    };

    std::vector<unsigned int> indices;
    indices.reserve(36);
    for (unsigned int face = 0; face < 6; ++face)
    {
        const unsigned int base = face * 4;
        indices.insert(indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);
    glGenBuffers(1, &instanceVbo);

    glBindVertexArray(vao);

    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(BoxVertex), vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(BoxVertex), reinterpret_cast<void*>(offsetof(BoxVertex, pos)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(BoxVertex), reinterpret_cast<void*>(offsetof(BoxVertex, normal)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(BoxVertex), reinterpret_cast<void*>(offsetof(BoxVertex, uv)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(BoxVertex), reinterpret_cast<void*>(offsetof(BoxVertex, tangent)));
    glEnableVertexAttribArray(3);

    glBindBuffer(GL_ARRAY_BUFFER, instanceVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(glm::mat4), nullptr, GL_DYNAMIC_DRAW);
    for (int col = 0; col < 4; ++col)
    {
        const unsigned int loc = 4 + col;
        glEnableVertexAttribArray(loc);
        glVertexAttribPointer(loc, 4, GL_FLOAT, GL_FALSE, sizeof(glm::mat4), reinterpret_cast<void*>(static_cast<size_t>(col) * sizeof(glm::vec4)));
        glVertexAttribDivisor(loc, 1);
    }

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

void WorldProps::ProceduralBoxMesh::destroy()
{
    if (vao != 0)
        glDeleteVertexArrays(1, &vao);
    if (vbo != 0)
        glDeleteBuffers(1, &vbo);
    if (ebo != 0)
        glDeleteBuffers(1, &ebo);
    if (instanceVbo != 0)
        glDeleteBuffers(1, &instanceVbo);
    vao = vbo = ebo = instanceVbo = 0;
}

void WorldProps::ProceduralBoxMesh::upload(const std::vector<glm::mat4>& transforms)
{
    if (instanceVbo == 0 || transforms.empty())
        return;

    glBindBuffer(GL_ARRAY_BUFFER, instanceVbo);
    const int count = static_cast<int>(transforms.size());
    if (count > instanceCapacity)
    {
        glBufferData(GL_ARRAY_BUFFER, count * sizeof(glm::mat4), transforms.data(), GL_DYNAMIC_DRAW);
        instanceCapacity = count;
    }
    else
    {
        glBufferSubData(GL_ARRAY_BUFFER, 0, count * sizeof(glm::mat4), transforms.data());
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void WorldProps::ProceduralBoxMesh::drawInstanced(int count) const
{
    if (count <= 0 || vao == 0)
        return;

    glBindVertexArray(vao);
    glDrawElementsInstanced(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr, count);
    glBindVertexArray(0);
}

WorldProps::WorldProps(const std::string& assetDirectory)
    : elmModel(assetDirectory + "/tree_elm.glb", Model::Normalization::Prop, 1.0f),
      rockModel(assetDirectory + "/rock.glb", Model::Normalization::Prop, 1.0f),
      stoneModel(assetDirectory + "/stone.glb", Model::Normalization::Prop, 1.0f)
{
    postBodyMesh.create(glm::vec3(0.055f, 0.48f, 0.035f), glm::vec3(0.0f, 0.48f, 0.0f));
    postReflectorMesh.create(glm::vec3(0.06f, 0.06f, 0.04f), glm::vec3(0.0f, 0.84f, 0.0f));
}

WorldProps::~WorldProps()
{
    postBodyMesh.destroy();
    postReflectorMesh.destroy();
}

void WorldProps::update(const glm::vec3& centerPosition, const Terrain& terrain)
{
    const int chunkX = static_cast<int>(std::floor(centerPosition.x / TerrainChunk::size));
    const int chunkZ = static_cast<int>(std::floor(centerPosition.z / TerrainChunk::size));
    const bool initialLoad = !hasCenterChunk;
    bool modified = false;

    if (initialLoad || chunkX != centerChunkX || chunkZ != centerChunkZ)
    {
        centerChunkX = chunkX;
        centerChunkZ = chunkZ;
        hasCenterChunk = true;

        for (auto it = chunks.begin(); it != chunks.end();)
        {
            const auto& [x, z] = it->first;
            const bool outside =
                x < centerChunkX - viewDistanceX || x > centerChunkX + viewDistanceX ||
                z < centerChunkZ - viewDistanceZ || z > centerChunkZ + viewDistanceZ;
            if (outside)
            {
                it = chunks.erase(it);
                modified = true;
            }
            else
            {
                ++it;
            }
        }
    }

    struct PendingChunk
    {
        int x;
        int z;
        int distSq;
    };

    std::vector<PendingChunk> pending;
    for (int z = centerChunkZ - viewDistanceZ; z <= centerChunkZ + viewDistanceZ; ++z)
    {
        for (int x = centerChunkX - viewDistanceX; x <= centerChunkX + viewDistanceX; ++x)
        {
            const auto key = std::make_pair(x, z);
            if (chunks.find(key) == chunks.end())
            {
                const int dx = x - centerChunkX;
                const int dz = z - centerChunkZ;
                pending.push_back({x, z, dx * dx + dz * dz});
            }
        }
    }

    if (!pending.empty())
    {
        std::sort(pending.begin(), pending.end(), [](const PendingChunk& a, const PendingChunk& b) {
            return a.distSq < b.distSq;
        });

        const int limit = initialLoad ? static_cast<int>(pending.size()) : 2;
        for (int i = 0; i < limit && i < static_cast<int>(pending.size()); ++i)
        {
            const PendingChunk& item = pending[i];
            chunks.emplace(std::make_pair(item.x, item.z), generateChunk(item.x, item.z, terrain));
            modified = true;
        }
    }

    if (modified)
        rebuildPropLists();
}

WorldProps::ChunkProps WorldProps::generateChunk(int chunkX, int chunkZ, const Terrain& terrain) const
{
    ChunkProps props;
    const float startX = chunkX * TerrainChunk::size;
    const float startZ = chunkZ * TerrainChunk::size;
    constexpr float twoPi = glm::two_pi<float>();

    // Trees (elm only)
    for (int i = 0; i < 10; ++i)
    {
        const float rx = hashToUnit(chunkX, chunkZ, i, 1u);
        const float rz = hashToUnit(chunkX, chunkZ, i, 2u);
        const float x = startX + rx * TerrainChunk::size;
        const float z = startZ + rz * TerrainChunk::size;

        const float grove = smoothValueNoise(x * 0.014f, z * 0.014f);
        if (hashToUnit(chunkX, chunkZ, i, 3u) > 0.25f + grove * 0.70f)
            continue;

        const float distFromRoad = std::abs(x - RoadPath::centerX(z));
        if (distFromRoad < RoadPath::width * 0.5f + 5.5f)
            continue;

        const float y = terrain.heightAt(x, z);
        if (y > 34.0f)
            continue;

        const float slope = terrainSlope(terrain, x, z);
        if (slope > 0.30f)
            continue;

        const float yaw = hashToUnit(chunkX, chunkZ, i, 4u) * twoPi;
        const float tiltX = (hashToUnit(chunkX, chunkZ, i, 5u) - 0.5f) * 0.08f;
        const float tiltZ = (hashToUnit(chunkX, chunkZ, i, 6u) - 0.5f) * 0.08f;
        const float sizeChoice = hashToUnit(chunkX, chunkZ, i, 8u);
        const float h = 10.5f + sizeChoice * 5.5f;
        props.elmTrees.push_back(composeTransform(glm::vec3(x, y - 0.25f, z), yaw, tiltX, tiltZ, glm::vec3(h)));
    }

    // Rocks and stones
    for (int i = 0; i < 8; ++i)
    {
        const float rx = hashToUnit(chunkX, chunkZ, i, 21u);
        const float rz = hashToUnit(chunkX, chunkZ, i, 22u);
        const float x = startX + rx * TerrainChunk::size;
        const float z = startZ + rz * TerrainChunk::size;

        const float distFromRoad = std::abs(x - RoadPath::centerX(z));
        if (distFromRoad < RoadPath::width * 0.5f + 2.8f)
            continue;

        const float slope = terrainSlope(terrain, x, z);
        const bool nearShoulder = distFromRoad < 24.0f;
        if (!nearShoulder && slope < 0.14f)
            continue;
        if (slope > 0.68f)
            continue;

        const float y = terrain.heightAt(x, z);
        const float yaw = hashToUnit(chunkX, chunkZ, i, 23u) * twoPi;
        const float tiltX = (hashToUnit(chunkX, chunkZ, i, 24u) - 0.5f) * 0.28f;
        const float tiltZ = (hashToUnit(chunkX, chunkZ, i, 25u) - 0.5f) * 0.28f;
        const float kind = hashToUnit(chunkX, chunkZ, i, 26u);
        const float sizeRand = hashToUnit(chunkX, chunkZ, i, 27u);

        if (kind < 0.35f)
        {
            const float h = 1.6f + sizeRand * 2.4f;
            props.rocks.push_back(composeTransform(glm::vec3(x, y - h * 0.28f, z), yaw, tiltX, tiltZ, glm::vec3(h)));
        }
        else
        {
            const float h = 0.9f + sizeRand * 1.6f;
            props.stones.push_back(composeTransform(glm::vec3(x, y - h * 0.28f, z), yaw, tiltX, tiltZ, glm::vec3(h)));
        }
    }

    // Roadside reflector posts spaced every 28m along road
    constexpr float postSpacing = 28.0f;
    const int firstStep = static_cast<int>(std::ceil(startZ / postSpacing));
    const int lastStep = static_cast<int>(std::floor((startZ + TerrainChunk::size - 0.01f) / postSpacing));
    for (int step = firstStep; step <= lastStep; ++step)
    {
        const float z = step * postSpacing;
        const float centerX = RoadPath::centerX(z);
        const int roadChunkX = static_cast<int>(std::floor(centerX / TerrainChunk::size));
        if (roadChunkX != chunkX)
            continue;

        const float dx = RoadPath::centerX(z - 0.5f) - RoadPath::centerX(z + 0.5f);
        const glm::vec3 forward = glm::normalize(glm::vec3(dx, 0.0f, -1.0f));
        const glm::vec3 right = glm::vec3(-forward.z, 0.0f, forward.x);
        const float yaw = std::atan2(forward.x, forward.z);
        const float edgeOffset = RoadPath::width * 0.5f + 0.65f;

        for (float side : {-1.0f, 1.0f})
        {
            const float px = centerX + right.x * edgeOffset * side;
            const float pz = z + right.z * edgeOffset * side;
            const float py = terrain.heightAt(px, pz);
            const glm::mat4 m = composeTransform(glm::vec3(px, py - 0.05f, pz), yaw, 0.0f, 0.0f, glm::vec3(1.0f));
            props.postBodies.push_back(m);
            props.postReflectors.push_back(m);
        }
    }

    return props;
}

void WorldProps::rebuildPropLists()
{
    elmInstances.clear();
    rockInstances.clear();
    stoneInstances.clear();
    postBodyInstances.clear();
    postReflectorInstances.clear();

    for (const auto& [coords, chunk] : chunks)
    {
        elmInstances.insert(elmInstances.end(), chunk.elmTrees.begin(), chunk.elmTrees.end());
        rockInstances.insert(rockInstances.end(), chunk.rocks.begin(), chunk.rocks.end());
        stoneInstances.insert(stoneInstances.end(), chunk.stones.begin(), chunk.stones.end());
        postBodyInstances.insert(postBodyInstances.end(), chunk.postBodies.begin(), chunk.postBodies.end());
        postReflectorInstances.insert(postReflectorInstances.end(), chunk.postReflectors.begin(), chunk.postReflectors.end());
    }
}

void WorldProps::draw(const Shader& shader, const glm::mat4& viewProjection, const glm::vec3& cameraPosition)
{
    const auto planes = extractFrustumPlanes(viewProjection);

    filterFrustumAndDistance(elmInstances, planes, cameraPosition, 190.0f, 17.0f, scratchVisible);
    if (!scratchVisible.empty())
    {
        elmModel.uploadInstances(scratchVisible);
        elmModel.drawInstanced(shader, static_cast<int>(scratchVisible.size()));
    }

    filterFrustumAndDistance(rockInstances, planes, cameraPosition, 140.0f, 5.0f, scratchVisible);
    if (!scratchVisible.empty())
    {
        rockModel.uploadInstances(scratchVisible);
        rockModel.drawInstanced(shader, static_cast<int>(scratchVisible.size()));
    }

    filterFrustumAndDistance(stoneInstances, planes, cameraPosition, 120.0f, 3.5f, scratchVisible);
    if (!scratchVisible.empty())
    {
        stoneModel.uploadInstances(scratchVisible);
        stoneModel.drawInstanced(shader, static_cast<int>(scratchVisible.size()));
    }

    filterFrustumAndDistance(postBodyInstances, planes, cameraPosition, 200.0f, 1.5f, scratchVisible);
    if (!scratchVisible.empty())
    {
        const int count = static_cast<int>(scratchVisible.size());
        glEnable(GL_CULL_FACE);
        shader.setInt("uUseInstancing", 1);
        shader.setInt("uIsBlended", 0);
        shader.setInt("uAlphaCutout", 0);
        shader.setInt("uHasBaseColorTexture", 0);
        shader.setInt("uHasMetallicRoughnessTexture", 0);
        shader.setInt("uHasNormalTexture", 0);
        shader.setInt("uHasOcclusionTexture", 0);
        shader.setInt("uHasEmissiveTexture", 0);
        shader.setFloat("uClearcoatFactor", 0.0f);
        shader.setFloat("uClearcoatRoughnessFactor", 0.0f);

        postBodyMesh.upload(scratchVisible);
        shader.setVec4("uBaseColorFactor", glm::vec4(0.18f, 0.19f, 0.21f, 1.0f));
        shader.setVec3("uEmissiveFactor", glm::vec3(0.0f));
        shader.setFloat("uMetallicFactor", 0.80f);
        shader.setFloat("uRoughnessFactor", 0.40f);
        postBodyMesh.drawInstanced(count);

        postReflectorMesh.upload(scratchVisible);
        shader.setVec4("uBaseColorFactor", glm::vec4(0.95f, 0.55f, 0.10f, 1.0f));
        shader.setVec3("uEmissiveFactor", glm::vec3(1.6f, 0.65f, 0.08f));
        shader.setFloat("uMetallicFactor", 0.0f);
        shader.setFloat("uRoughnessFactor", 0.15f);
        postReflectorMesh.drawInstanced(count);
    }
}

void WorldProps::drawShadow(const Shader& shader, const glm::vec3& cameraPosition, float maxDistance)
{
    filterDistanceOnly(elmInstances, cameraPosition, maxDistance, scratchVisible);
    if (!scratchVisible.empty())
    {
        elmModel.uploadInstances(scratchVisible);
        elmModel.drawShadowInstanced(shader, static_cast<int>(scratchVisible.size()));
    }

    filterDistanceOnly(rockInstances, cameraPosition, maxDistance, scratchVisible);
    if (!scratchVisible.empty())
    {
        rockModel.uploadInstances(scratchVisible);
        rockModel.drawShadowInstanced(shader, static_cast<int>(scratchVisible.size()));
    }

    filterDistanceOnly(stoneInstances, cameraPosition, std::min(maxDistance, 80.0f), scratchVisible);
    if (!scratchVisible.empty())
    {
        stoneModel.uploadInstances(scratchVisible);
        stoneModel.drawShadowInstanced(shader, static_cast<int>(scratchVisible.size()));
    }
}
