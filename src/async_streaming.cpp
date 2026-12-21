#include "async_streaming.hpp"

#include <filesystem>
#include <fstream>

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
    running_.store(true);
    worker_ = std::thread(&AsyncChunkLoader::WorkerLoop, this);
}

void AsyncChunkLoader::Stop() {
    if (!running_.load()) return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        running_.store(false);
    }
    cv_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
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

std::vector<LoadedChunkData> AsyncChunkLoader::ConsumeReadyChunks() {
    std::vector<LoadedChunkData> out;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        out.swap(ready_);
    }
    return out;
}

int AsyncChunkLoader::GetPendingCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<int>(pending_.size());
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
            cv_.wait(lock, [this]() { return !pending_.empty() || !running_.load(); });
            if (!running_.load() && pending_.empty()) break;
            req = std::move(pending_.front());
            pending_.pop();
        }

        LoadedChunkData data{};
        data.mapId = req.mapId;
        data.cx = req.cx;
        data.cz = req.cz;

        std::string path = MakePath(cacheRoot_, req.mapId, req.cx, req.cz);
        std::ifstream ifs(path, std::ios::binary);
        if (ifs.is_open()) {
            AsyncChunkHeader hdr{};
            if (ifs.read(reinterpret_cast<char*>(&hdr), sizeof(hdr)) &&
                hdr.magic == 0x4B4E4843 && hdr.version == 1) {
                data.baseHeight = hdr.baseHeight;
                if (hdr.propCount > 0 && hdr.propCount < 4096) {
                    data.props.resize(hdr.propCount);
                    if (ifs.read(reinterpret_cast<char*>(data.props.data()),
                                 static_cast<std::streamsize>(hdr.propCount * sizeof(AsyncChunkProp)))) {
                        data.loadedFromDisk = true;
                    } else {
                        data.props.clear();
                    }
                } else {
                    data.loadedFromDisk = true;
                }
            }
        }

        loadedTotal_.fetch_add(1);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            ready_.push_back(std::move(data));
        }
    }
}

} // namespace lf::world
