#pragma once
// Randomized opening movie selection across stock MBAA_OP and catalog OP movies.
#include "../session.h"

inline namespace mbaacc {
namespace expansion::openings {
constexpr char stock[] = ".\\Movie\\MBAA_OP.mpeg";
constexpr char alias[] = ".\\Movie\\mbaacc_selected.mpeg";
constexpr wchar_t stockRelative[] = L"Movie\\MBAA_OP.mpeg";

bool usable(const std::wstring& path, uint64_t expected, size_t capacity) {
    if (path.empty() || path.size() >= capacity) {
        return false;
    }
    i18n::FileHandle file{CreateFileW(path.c_str(), GENERIC_READ,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                      nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    LARGE_INTEGER size{};
    return file.value != INVALID_HANDLE_VALUE && GetFileType(file.value) == FILE_TYPE_DISK &&
           GetFileSizeEx(file.value, &size) && size.QuadPart > 0 &&
           (!expected || uint64_t(size.QuadPart) == expected);
}

std::vector<std::wstring> pool(const i18n::Catalog& catalog, const std::wstring& game,
                               size_t capacity) {
    const auto path = game + stockRelative;
    std::vector<std::wstring> choices;
    choices.reserve(catalog.opMovies().size() + 1);
    if (usable(path, 0, capacity)) {
        choices.push_back(path);
    }
    for (const auto* record : catalog.opMovies()) {
        if (record->bytes && usable(record->physical, record->bytes, capacity)) {
            choices.push_back(record->physical);
        }
    }
    return choices;
}

size_t pick(size_t count) noexcept {
    if (count <= 1) {
        return 0;
    }
    // Equal-width buckets use the high bits of the LCG. Reject the short
    // last bucket so every available opening has the same draw probability.
    const uint64_t width = (uint64_t(1) << 32) / count;
    uint64_t index;
    do {
        index = nextRandom() / width;
    } while (index >= count);
    return size_t(index);
}
} // namespace expansion::openings

const wchar_t* opMovieAlias(const char* path) noexcept {
    return path && !strcmp(path, expansion::openings::alias) && g_opMoviePath[0] ? g_opMoviePath
                                                                                 : nullptr;
}

const char* __stdcall selectRandomOpMovie() noexcept {
    namespace op = expansion::openings;
    constexpr auto capacity = std::size(g_opMoviePath);
    if (auto selected = special::movie::selected(op::stock, op::alias, g_opMoviePath, capacity)) {
        return selected;
    }
    g_opMoviePath[0] = 0;
    try {
        const auto snapshot = i18n::current();
        if (!snapshot || !snapshot->catalog) {
            return op::stock;
        }
        const auto& catalog = *snapshot->catalog;
        const auto choices = op::pool(catalog, catalog.gameDirectory, capacity);
        if (!choices.empty() &&
            !wcscpy_s(g_opMoviePath, choices[op::pick(choices.size())].c_str())) {
            return op::alias;
        }
    } catch (...) {
        i18n::report("Using stock OP");
    }
    return op::stock;
}
} // namespace mbaacc
