#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "raylib.h"
#include "terrain.hpp"
#include "world_assets.hpp"

namespace lf::world {

struct ChunkCoord {
    int cx = 0;
    int cz = 0;

    bool operator==(const ChunkCoord& o) const {
        return cx == o.cx && cz == o.cz;
    }
};

struct ChunkCoordHash {
    size_t operator()(const ChunkCoord& c) const noexcept {
        uint64_t a = static_cast<uint32_t>(c.cx);
        uint64_t b = static_cast<uint32_t>(c.cz);
        return static_cast<size_t>((a << 32) ^ b);
    }
};

struct WorldChunk {
    ChunkCoord coord{};
    Vector3 center{};
    std::vector<size_t> boxIndices;
    std::vector<size_t> modelIndices;
    bool active = false;
    unsigned char lodTier = 2; // 0 = near full, 1 = mid, 2 = far silhouette
};

struct StreamingStats {
    int totalChunks = 0;
    int activeChunks = 0;
    int culledChunks = 0;
    int visibleBoxes = 0;
    int visibleModels = 0;
};

// Spatial grid chunk streaming with hysteresis and multi-tier LOD.
class WorldStreamer {
public:
    explicit WorldStreamer(float chunkSize = 64.0f);

    void Rebuild(const std::vector<WorldBox>& boxes,
                 const std::vector<WorldModelInstance>& models);

    void Update(Vector3 playerPos, float viewDistance);

    const std::vector<WorldChunk>& GetChunks() const { return chunks_; }
    const StreamingStats& GetStats() const { return stats_; }
    float GetChunkSize() const { return chunkSize_; }
    bool IsBuilt() const { return built_; }

    void ResetStats() {
        stats_.visibleBoxes = 0;
        stats_.visibleModels = 0;
    }
    void RecordVisibleBox() { stats_.visibleBoxes++; }
    void RecordVisibleModel() { stats_.visibleModels++; }

private:
    ChunkCoord ToCoord(float x, float z) const;

    float chunkSize_ = 64.0f;
    std::vector<WorldChunk> chunks_;
    std::unordered_map<ChunkCoord, size_t, ChunkCoordHash> lookup_;
    StreamingStats stats_{};
    bool built_ = false;
};

} // namespace lf::world
