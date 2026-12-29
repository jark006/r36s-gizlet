#include "platform_web.hpp"

#include <emscripten.h>

#include <vector>

EM_JS(int, energy_island_storage_ready, (), {
    return globalThis.energyIslandReady && !!globalThis.gizletInput ? 1 : 0;
});
EM_JS(int, energy_island_player_active, (), {
    return globalThis.gizletInput?.active() ? 1 : 0;
});
EM_JS(int, energy_island_storage_length, (const char *key, int limit), {
    globalThis.energyIslandReadCache = null;
    if (!globalThis.energyIslandReady || !globalThis.gizletInput?.storage) return -2;
    try {
        const name = UTF8ToString(key);
        const text = globalThis.gizletInput.storage.getItem(name);
        if (text === null) return -1;
        if (typeof text !== "string") return -2;
        const length = lengthBytesUTF8(text);
        if (length <= limit) globalThis.energyIslandReadCache = {name, text};
        return length;
    } catch { return -2; }
});
EM_JS(int, energy_island_storage_copy, (const char *key, char *data, int capacity), {
    try {
        const name = UTF8ToString(key);
        const cache = globalThis.energyIslandReadCache;
        const current = globalThis.gizletInput.storage.getItem(name);
        if (!cache || cache.name !== name || current !== cache.text ||
            typeof current !== "string" || lengthBytesUTF8(current) !== capacity - 1) return 0;
        stringToUTF8(current, data, capacity);
        return 1;
    } catch { return 0; }
    finally { globalThis.energyIslandReadCache = null; }
});
EM_JS(int, energy_island_storage_submit, (const char *key, const char *text), {
    if (!globalThis.energyIslandReady) return 0;
    try {
        globalThis.gizletInput.storage.setItem(UTF8ToString(key), UTF8ToString(text));
        return 1;
    } catch { return 0; }
});

namespace energy_island {
namespace {
// 与原生读取边界一致；未知超大档优先保护，不能先回退到旧备份。
constexpr int kMaxSnapshotBytes = 256 * 1024;
bool last_load_failed{};
}

bool platform_web_ready()
{
    return energy_island_storage_ready() != 0;
}

bool platform_web_active()
{
    return energy_island_player_active() != 0;
}

std::optional<std::string> platform_web_load(std::string_view key)
{
    last_load_failed = false;
    const std::string owned_key{key};
    const int length = energy_island_storage_length(owned_key.c_str(), kMaxSnapshotBytes);
    if (length == -1) {
        return std::nullopt;
    }
    if (length < 0 || length > kMaxSnapshotBytes) {
        last_load_failed = true;
        return std::nullopt;
    }
    std::vector<char> buffer(static_cast<std::size_t>(length) + 1);
    if (energy_island_storage_copy(owned_key.c_str(), buffer.data(), length + 1) == 0) {
        last_load_failed = true;
        return std::nullopt;
    }
    return std::string{buffer.data(), static_cast<std::size_t>(length)};
}

bool platform_web_load_failed()
{
    return last_load_failed;
}

bool platform_web_save(std::string_view key, std::string_view snapshot)
{
    if (snapshot.size() > static_cast<std::size_t>(kMaxSnapshotBytes)) {
        return false;
    }
    const std::string owned_key{key};
    const std::string owned_text{snapshot};
    return energy_island_storage_submit(owned_key.c_str(), owned_text.c_str()) != 0;
}

} // namespace energy_island
