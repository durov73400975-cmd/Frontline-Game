#include "async_streaming.hpp"

#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include "raylib.h"

namespace lf::world {

AsyncChunkLoader::AsyncChunkLoader() = default;

AsyncChunkLoader::~AsyncChunkLoader() {
    Stop();
}

std::string AsyncChunkLoader::MakeKey(const std::string& mapId, int cx, int cz) {
    return mapId + ":" + std::to_string(cx) + ":" + std::to_string(cz);
}

std::string AsyncChunkLoader::MakePath(const std::string& root, const std::string& mapId, int cx, int cz) {
    return root + "/" + mapId + "/chunk_" + std::to_string(cx) + "_" + std::to_string(cz) + ".bin";
}

void AsyncChunkLoader::Start(const std::string& cacheRoot) {
    if (running_.load()) return;
    cacheRoot_ = cacheRoot;
    paused_.store(false);
    running_.store(true);
    worker_ = std::thread(&AsyncChunkLoader::WorkerLoop, this);
}

void AsyncChunkLoader::Stop() {
    if (!running_.load()) return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        paused_.store(false);
        running_.store(false);
    }
    cv_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
}

void AsyncChunkLoader::SetPaused(bool paused) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        paused_.store(paused);
    }
    cv_.notify_all();
}

void AsyncChunkLoader::RequestChunk(const std::string& mapId, int cx, int cz) {
    std::string key = MakeKey(mapId, cx, cz);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (requestedKeys_.count(key)) return;
        requestedKeys_.insert(key);
        pending_.push(Request{mapId, cx, cz});
    }
    cv_.notify_one();
}

void AsyncChunkLoader::ForgetChunk(const std::string& mapId, int cx, int cz) {
    std::lock_guard<std::mutex> lock(mutex_);
    requestedKeys_.erase(MakeKey(mapId, cx, cz));
}

void AsyncChunkLoader::ClearRequested() {
    std::lock_guard<std::mutex> lock(mutex_);
    requestedKeys_.clear();
    std::queue<Request> empty;
    pending_.swap(empty);
    ready_.clear();
}

std::vector<LoadedChunkData> AsyncChunkLoader::ConsumeReadyChunks(size_t maxCount) {
    std::vector<LoadedChunkData> out;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (ready_.empty()) return out;
        if (maxCount == 0 || ready_.size() <= maxCount) {
            out.swap(ready_);
        } else {
            out.reserve(maxCount);
            for (size_t i = 0; i < maxCount; ++i) {
                out.push_back(std::move(ready_[i]));
            }
            ready_.erase(ready_.begin(), ready_.begin() + static_cast<std::ptrdiff_t>(maxCount));
        }
    }
    return out;
}

int AsyncChunkLoader::GetPendingCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<int>(pending_.size());
}

int AsyncChunkLoader::GetReadyCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<int>(ready_.size());
}

bool AsyncChunkLoader::WriteChunkFile(const std::string& cacheRoot,
                                      const std::string& mapId,
                                      int cx, int cz, float baseHeight,
                                      const std::vector<AsyncChunkProp>& props) {
    std::filesystem::path dir = std::filesystem::path(cacheRoot) / mapId;
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec) return false;

    std::string path = MakePath(cacheRoot, mapId, cx, cz);
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;

    AsyncChunkHeader hdr{};
    hdr.cx = cx;
    hdr.cz = cz;
    hdr.propCount = static_cast<uint32_t>(props.size());
    hdr.baseHeight = baseHeight;
    ofs.write(reinterpret_cast<const char*>(&hdr), sizeof(hdr));
    if (!props.empty()) {
        ofs.write(reinterpret_cast<const char*>(props.data()),
                  static_cast<std::streamsize>(props.size() * sizeof(AsyncChunkProp)));
    }
    return ofs.good();
}

void AsyncChunkLoader::WorkerLoop() {
    while (true) {
        Request req{};
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this]() {
                return !running_.load() || (!paused_.load() && !pending_.empty());
            });
            if (!running_.load() && pending_.empty()) break;
            if (paused_.load() || pending_.empty()) continue;
            req = std::move(pending_.front());
            pending_.pop();
        }

        const auto t0 = std::chrono::steady_clock::now();
        LoadedChunkData data{};
        data.mapId = req.mapId;
        data.cx = req.cx;
        data.cz = req.cz;
        uint64_t bytesRead = 0;

        std::string path = MakePath(cacheRoot_, req.mapId, req.cx, req.cz);
#if defined(PLATFORM_ANDROID)
        // On Android, assets/ live inside the APK zip and cannot be opened via std::ifstream.
        int fileBytes = 0;
        unsigned char* raw = LoadFileData(path.c_str(), &fileBytes);
        if (raw != nullptr && fileBytes >= static_cast<int>(sizeof(AsyncChunkHeader))) {
            bytesRead = static_cast<uint64_t>(fileBytes);
            AsyncChunkHeader hdr{};
            std::memcpy(&hdr, raw, sizeof(AsyncChunkHeader));
            if (hdr.magic == 0x4B4E4843 && hdr.version == 1) {
                data.baseHeight = hdr.baseHeight;
                const size_t propsBytes = static_cast<size_t>(hdr.propCount) * sizeof(AsyncChunkProp);
                if (hdr.propCount > 0 && hdr.propCount < 4096 &&
                    static_cast<size_t>(fileBytes) >= sizeof(AsyncChunkHeader) + propsBytes) {
                    data.props.resize(hdr.propCount);
                    std::memcpy(data.props.data(), raw + sizeof(AsyncChunkHeader), propsBytes);
                    data.loadedFromDisk = true;
                } else if (hdr.propCount == 0) {
                    data.loadedFromDisk = true;
                }
            }
        }
        if (raw != nullptr) UnloadFileData(raw);
#else
        std::ifstream ifs(path, std::ios::binary);
        if (ifs.is_open()) {
            AsyncChunkHeader hdr{};
            if (ifs.read(reinterpret_cast<char*>(&hdr), sizeof(hdr)) &&
                hdr.magic == 0x4B4E4843 && hdr.version == 1) {
                bytesRead = sizeof(AsyncChunkHeader);
                data.baseHeight = hdr.baseHeight;
                if (hdr.propCount > 0 && hdr.propCount < 4096) {
                    data.props.resize(hdr.propCount);
                    const auto propsBytes = static_cast<std::streamsize>(hdr.propCount * sizeof(AsyncChunkProp));
                    if (ifs.read(reinterpret_cast<char*>(data.props.data()), propsBytes)) {
                        bytesRead += static_cast<uint64_t>(propsBytes);
                        data.loadedFromDisk = true;
                    } else {
                        data.props.clear();
                    }
                } else if (hdr.propCount == 0) {
                    data.loadedFromDisk = true;
                }
            }
        }
#endif

        const auto t1 = std::chrono::steady_clock::now();
        const float ms = std::chrono::duration<float, std::milli>(t1 - t0).count();
        lastLoadMs_.store(ms);
        if (bytesRead > 0) bytesLoaded_.fetch_add(bytesRead);
        loadedTotal_.fetch_add(1);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            ready_.push_back(std::move(data));
        }
    }
}

} // namespace lf::world
