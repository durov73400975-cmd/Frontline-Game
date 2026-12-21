#include "world_streaming.hpp"

#include <cmath>

namespace lf::world {

WorldStreamer::WorldStreamer(float chunkSize) : chunkSize_(chunkSize > 8.0f ? chunkSize : 64.0f) {}

ChunkCoord WorldStreamer::ToCoord(float x, float z) const {
    return ChunkCoord{
        static_cast<int>(std::floor(x / chunkSize_)),
        static_cast<int>(std::floor(z / chunkSize_))
    };
}

void WorldStreamer::Rebuild(const std::vector<WorldBox>& boxes,
                            const std::vector<WorldModelInstance>& models) {
    chunks_.clear();
    lookup_.clear();
    stats_ = StreamingStats{};

    auto getOrCreate = [&](ChunkCoord cc) -> size_t {
        auto it = lookup_.find(cc);
        if (it != lookup_.end()) return it->second;
        size_t idx = chunks_.size();
        WorldChunk c{};
        c.coord = cc;
        c.center = {
            (static_cast<float>(cc.cx) + 0.5f) * chunkSize_,
            0.0f,
            (static_cast<float>(cc.cz) + 0.5f) * chunkSize_
        };
        chunks_.push_back(std::move(c));
        lookup_.emplace(cc, idx);
        return idx;
    };

    for (size_t i = 0; i < boxes.size(); ++i) {
        if (boxes[i].destroyed) continue;
        size_t ci = getOrCreate(ToCoord(boxes[i].center.x, boxes[i].center.z));
        chunks_[ci].boxIndices.push_back(i);
    }

    for (size_t i = 0; i < models.size(); ++i) {
        size_t ci = getOrCreate(ToCoord(models[i].pos.x, models[i].pos.z));
        chunks_[ci].modelIndices.push_back(i);
    }

    stats_.totalChunks = static_cast<int>(chunks_.size());
    built_ = true;
}

void WorldStreamer::Update(Vector3 playerPos, float viewDistance) {
    if (!built_) return;

    const float loadRadius = viewDistance + chunkSize_ * 0.75f;
    const float unloadRadius = loadRadius + chunkSize_ * 0.65f; // hysteresis avoids thrashing
    const float lod0Radius = viewDistance * 0.42f;
    const float lod1Radius = viewDistance * 0.78f;

    int active = 0;
    int culled = 0;
    for (auto& c : chunks_) {
        float dx = c.center.x - playerPos.x;
        float dz = c.center.z - playerPos.z;
        float dist = std::sqrt(dx * dx + dz * dz);

        if (!c.active && dist <= loadRadius) c.active = true;
        else if (c.active && dist > unloadRadius) c.active = false;

        if (c.active) {
            if (dist <= lod0Radius) c.lodTier = 0;
            else if (dist <= lod1Radius) c.lodTier = 1;
            else c.lodTier = 2;
            active++;
        } else {
            c.lodTier = 2;
            culled++;
        }
    }

    stats_.activeChunks = active;
    stats_.culledChunks = culled;
}

} // namespace lf::world
