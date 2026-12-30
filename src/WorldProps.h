#pragma once

#include "Model.h"

#include <glm/glm.hpp>

#include <map>
#include <string>
#include <utility>
#include <vector>

class Shader;
class Terrain;

class WorldProps
{
public:
    explicit WorldProps(const std::string& assetDirectory);
    ~WorldProps();

    WorldProps(const WorldProps&) = delete;
    WorldProps& operator=(const WorldProps&) = delete;

    void update(const glm::vec3& centerPosition, const Terrain& terrain);
    void draw(const Shader& shader, const glm::mat4& viewProjection, const glm::vec3& cameraPosition);
    void drawShadow(const Shader& shader, const glm::vec3& cameraPosition, float maxDistance);

private:
    struct ChunkProps
    {
        std::vector<glm::mat4> elmTrees;
        std::vector<glm::mat4> rocks;
        std::vector<glm::mat4> stones;
        std::vector<glm::mat4> postBodies;
        std::vector<glm::mat4> postReflectors;
    };

    struct ProceduralBoxMesh
    {
        unsigned int vao = 0;
        unsigned int vbo = 0;
        unsigned int ebo = 0;
        unsigned int instanceVbo = 0;
        int instanceCapacity = 0;

        void create(const glm::vec3& halfExtents, const glm::vec3& offset);
        void destroy();
        void upload(const std::vector<glm::mat4>& transforms);
        void drawInstanced(int count) const;
    };

    ChunkProps generateChunk(int chunkX, int chunkZ, const Terrain& terrain) const;
    void rebuildPropLists();

    Model elmModel;
    Model rockModel;
    Model stoneModel;
    ProceduralBoxMesh postBodyMesh;
    ProceduralBoxMesh postReflectorMesh;

    std::map<std::pair<int, int>, ChunkProps> chunks;
    std::vector<glm::mat4> elmInstances;
    std::vector<glm::mat4> rockInstances;
    std::vector<glm::mat4> stoneInstances;
    std::vector<glm::mat4> postBodyInstances;
    std::vector<glm::mat4> postReflectorInstances;
    std::vector<glm::mat4> scratchVisible;

    int centerChunkX = 0;
    int centerChunkZ = 0;
    bool hasCenterChunk = false;

    static constexpr int viewDistanceX = 1;
    static constexpr int viewDistanceZ = 2;
};
