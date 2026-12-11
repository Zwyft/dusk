#include "res_texture_provider.hpp"

#ifdef AURORA_ENABLE_RMLUI

#include "runtime_image.hpp"

#include <RmlUi/Core.h>
#include <aurora/rmlui.hpp>
#include <borealis/log.hpp>
#include <dusk/utilities.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace dusk::ui {
namespace {

constexpr borealis::Log Log{"dusk::ui::resTexture"};
constexpr std::string_view kScheme = "res";
constexpr std::string_view kSourcePrefix = "res://";
constexpr size_t kMaxCachedImages = 256;
constexpr size_t kMaxCachedImageBytes = 32 * 1024 * 1024;
constexpr size_t kMaxImageFileSize = 16 * 1024 * 1024;

struct CachedImage {
    DecodedImage image;
    std::chrono::steady_clock::time_point lastLoaded;
};

std::unordered_map<std::string, CachedImage>& image_cache() {
    static std::unordered_map<std::string, CachedImage> cache;
    return cache;
}

std::string_view strip_query(std::string_view path) noexcept {
    const auto queryPos = path.find_first_of("?#");
    if (queryPos != std::string_view::npos) {
        path = path.substr(0, queryPos);
    }
    return path;
}

std::optional<DecodedImage> load_res_image(std::string_view path, std::string_view source) {
    if (!utils::is_safe_resource_path(path)) {
        Log.warn("Unsafe path in res image source '{}'", source);
        return std::nullopt;
    }

    Rml::FileInterface* fileInterface = Rml::GetFileInterface();
    if (fileInterface == nullptr) {
        return std::nullopt;
    }

    const std::string fullPath = "res/" + std::string{path};
    Rml::FileHandle handle = fileInterface->Open(fullPath);
    if (handle == 0) {
        Log.warn("Failed to open res image '{}'", source);
        return std::nullopt;
    }

    std::vector<std::uint8_t> data;
    const size_t size = fileInterface->Length(handle);
    if (size == 0 || size > kMaxImageFileSize) {
        Log.warn("Res image '{}' has invalid size {}", source, size);
        fileInterface->Close(handle);
        return std::nullopt;
    }
    data.resize(size);
    const size_t read = fileInterface->Read(data.data(), size, handle);
    fileInterface->Close(handle);
    if (read != size) {
        Log.warn("Failed to read res image '{}'", source);
        return std::nullopt;
    }

    return decode_png(std::span{data.data(), data.size()}, source);
}

void make_cache_room(size_t incomingBytes) {
    auto& cache = image_cache();
    size_t cachedBytes = 0;
    for (const auto& [key, cached] : cache) {
        cachedBytes += cached.image.pixels.size();
    }
    const auto overLimit = [&] {
        return cache.size() >= kMaxCachedImages || cachedBytes + incomingBytes > kMaxCachedImageBytes;
    };
    while (!cache.empty() && overLimit()) {
        const auto victim = std::ranges::min_element(
            cache, {}, [](const auto& entry) { return entry.second.lastLoaded; });
        cachedBytes -= victim->second.image.pixels.size();
        Rml::ReleaseTexture(victim->first);
        cache.erase(victim);
    }
}

std::optional<aurora::rmlui::RuntimeTexture> res_texture_provider(std::string_view source) {
    if (!source.starts_with(kSourcePrefix)) {
        return std::nullopt;
    }

    auto& cache = image_cache();
    const std::string key{source};
    auto it = cache.find(key);
    if (it == cache.end()) {
        auto image = load_res_image(strip_query(source.substr(kSourcePrefix.size())), source);
        if (!image) {
            return std::nullopt;
        }
        if (image->pixels.size() > kMaxCachedImageBytes) {
            return std::nullopt;
        }
        Log.info("Loaded res image '{}' ({}x{})", source, image->width, image->height);
        make_cache_room(image->pixels.size());
        it = cache.emplace(key, CachedImage{.image = std::move(*image)}).first;
    }
    it->second.lastLoaded = std::chrono::steady_clock::now();

    const auto& image = it->second.image;
    return aurora::rmlui::RuntimeTexture{
        .width = image.width,
        .height = image.height,
        .rgba8 =
            std::span{reinterpret_cast<const std::byte*>(image.pixels.data()), image.pixels.size()},
        .premultipliedAlpha = true,
        .generateMipmaps = true,
    };
}

}  // namespace

void register_res_texture_provider() noexcept {
    aurora::rmlui::register_texture_provider(std::string{kScheme}, res_texture_provider);
}

void unregister_res_texture_provider() noexcept {
    aurora::rmlui::unregister_texture_provider(kScheme);
    for (const auto& [key, cached] : image_cache()) {
        Rml::ReleaseTexture(key);
    }
    image_cache().clear();
}

}  // namespace dusk::ui

#else

namespace dusk::ui {

void register_res_texture_provider() noexcept {}
void unregister_res_texture_provider() noexcept {}

}  // namespace dusk::ui

#endif
