#pragma once
// Checked asset file resolution, stock pack byte reads, and catalog bootstrap loader.
#include "catalog.h"

namespace special::catalog {
using Bytes = std::vector<uint8_t>;

inline std::wstring physicalFile(const i18n::Catalog& cat, const i18n::FileRecord* file) {
    const auto r = i18n::checkedFile(cat, file, i18n::Operation::PackCheck);
    return r.action == i18n::Action::Override ? r.file->physical : std::wstring{};
}

inline std::wstring physical(std::string_view path, const i18n::Snapshot& snap) {
    if (!relative(path)) {
        return {};
    }
    if (snap && snap->catalog) {
        return physicalFile(*snap->catalog, snap->catalog->listed(path));
    }
    if (directory.empty()) {
        return {};
    }
    auto full = directory + wide(path);
    const DWORD attr = GetFileAttributesW(full.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)
               ? std::move(full)
               : std::wstring{};
}

using mbaa::readExact;

inline bool bytes(std::string_view source, Bytes& result) {
    const unsigned n = pack(source);
    if (n) {
        return stockpac::read(n, source.substr(13), result);
    }
    result.clear();
    return source.substr(0, 8) == "release:" &&
           readExact(physical(source.substr(8), i18n::current()), result, 64u * 1024 * 1024);
}

inline std::string_view str(const Bytes& b) noexcept {
    return b.empty() ? std::string_view{}
                     : std::string_view(reinterpret_cast<const char*>(b.data()), b.size());
}

inline Json document(std::string_view name, bool optional = false) {
    const auto path = "common/special/" + std::string(name) + ".json";
    require(relative(path), "Missing Special catalog");
    auto snap = i18n::current();
    std::wstring resolved;
    if (snap && snap->catalog) {
        const auto* rec = snap->catalog->listed(path);
        if (!rec) {
            if (optional) {
                return nullptr;
            }
        } else {
            resolved = physicalFile(*snap->catalog, rec);
        }
    } else if (directory.empty()) {
        if (optional) {
            return nullptr;
        }
    } else {
        auto full = directory + wide(path);
        const DWORD attr = GetFileAttributesW(full.c_str());
        if (attr == INVALID_FILE_ATTRIBUTES) {
            const DWORD err = GetLastError();
            if (optional && (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND)) {
                return nullptr;
            }
        } else if (!(attr & FILE_ATTRIBUTE_DIRECTORY)) {
            resolved = std::move(full);
        }
    }
    Bytes data;
    require(readExact(resolved, data, 16u * 1024 * 1024), "Missing Special catalog");
    return parse(str(data));
}

inline bool load(const wchar_t* modDir) noexcept {
    try {
        if (!modDir || !*modDir) {
            return false;
        }
        directory = modDir;
        if (directory.back() != L'\\' && directory.back() != L'/') {
            directory += L'\\';
        }
        Library next;
        next.movies = movies(document("movie_catalog"));
        next.albums = music(document("music_catalog"));
        gallery(document("gallery_catalog"), next);
        auto bindings = document("scenario_bindings", true);
        next.editions =
            scenarios(document("scenario_catalog"), bindings.is_null() ? nullptr : &bindings);
        library = std::move(next);
        return true;
    } catch (const std::exception& e) {
        i18n::report(e.what());
    } catch (...) {
        i18n::report("Special catalogs unavailable");
    }
    return false;
}
} // namespace special::catalog
