#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>

namespace lf::world {

// On-disk binary chunk descriptor serialized per (mapId, cx, cz).
struct AsyncChunkHeader {
    uint32_t magic = 0x4B4E4843; // 'CHNK'
    uint32_t version = 1;
    int32_t cx = 0;
    int32_t cz = 0;
    uint32_t propCount = 0;
    float baseHeight = 0.0f;
};

struct AsyncChunkProp {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float yawDeg = 0.0f;
    uint16_t modelType = 0;
    uint16_t flags = 0;
};

struct LoadedChunkData {
    std::string mapId;
    int cx = 0;
    int cz = 0;
    float baseHeight = 0.0f;
    std::vector<AsyncChunkProp> props;
    bool loadedFromDisk = false;
};

// Real C++20 background worker thread that reads/caches world chunk geometry
// from disk (assets/world_chunks/<mapId>/chunk_<cx>_<cz>.bin) without blocking FPS.
class AsyncChunkLoader {
public:
    AsyncChunkLoader();
    ~AsyncChunkLoader();

    AsyncChunkLoader(const AsyncChunkLoader&) = delete;
    AsyncChunkLoader& operator=(const AsyncChunkLoader&) = delete;

    void Start(const std::string& cacheRoot = "assets/world_chunks");
    void Stop();
    void SetPaused(bool paused);

    void RequestChunk(const std::string& mapId, int cx, int cz);
    void ForgetChunk(const std::string& mapId, int cx, int cz);
    void ClearRequested();
    // Consume up to maxCount ready chunks (0 = all) for frame-paced smooth loading.
    std::vector<LoadedChunkData> ConsumeReadyChunks(size_t maxCount = 0);

    static bool WriteChunkFile(const std::string& cacheRoot,
                               const std::string& mapId,
                               int cx, int cz, float baseHeight,
                               const std::vector<AsyncChunkProp>& props);

    int GetPendingCount() const;
    int GetReadyCount() const;
    int GetLoadedTotal() const { return loadedTotal_.load(); }
    uint64_t GetBytesLoaded() const { return bytesLoaded_.load(); }
    float GetLastLoadMs() const { return lastLoadMs_.load(); }
    bool IsRunning() const { return running_.load(); }

private:
    struct Request {
        std::string mapId;
        int cx = 0;
        int cz = 0;
    };

    void WorkerLoop();
    static std::string MakeKey(const std::string& mapId, int cx, int cz);
    static std::string MakePath(const std::string& root, const std::string& mapId, int cx, int cz);

    std::string cacheRoot_ = "assets/world_chunks";
    std::thread worker_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::queue<Request> pending_;
    std::unordered_set<std::string> requestedKeys_;
    std::vector<LoadedChunkData> ready_;
    std::atomic<bool> running_{false};
    std::atomic<bool> paused_{false};
    std::atomic<int> loadedTotal_{0};
    std::atomic<uint64_t> bytesLoaded_{0};
    std::atomic<float> lastLoadMs_{0.0f};
};

} // namespace lf::world
