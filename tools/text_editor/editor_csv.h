#pragma once

// UTF-8 BOM CSV serializer and parser for localization proofreader exports and imports.

#include "editor_utf8.h"

#include <string>
#include <string_view>
#include <vector>

namespace loctool {

struct CsvRow {
    std::string mode;
    std::string file;
    std::string key;
    std::string meta;
    std::string refText;
    std::string targetText;
    std::string warning;
};

// --- CSV serialization ---

inline void appendCsvEscaped(std::string& out, std::string_view s) {
    if (s.find_first_of(",\"\n\r") == std::string_view::npos) {
        out.append(s);
        return;
    }
    out.push_back('"');
    size_t pos = 0;
    while (pos < s.size()) {
        size_t q = s.find('"', pos);
        if (q == std::string_view::npos) {
            out.append(s.substr(pos));
            break;
        }
        out.append(s.substr(pos, q - pos));
        out.append("\"\"", 2);
        pos = q + 1;
    }
    out.push_back('"');
}

inline std::string writeCsvUtf8Bom(const std::vector<CsvRow>& rows) {
    std::string out;
    out.reserve(rows.size() * 128 + 128);
    // UTF-8 BOM so Excel / WPS opens CJK, Cyrillic, French, Spanish without mojibake
    out.append("\xEF\xBB\xBF", 3);
    out += "mode,file,key,meta,source_ref,target_text,warning\r\n";
    for (const auto& r : rows) {
        appendCsvEscaped(out, r.mode); out.push_back(',');
        appendCsvEscaped(out, r.file); out.push_back(',');
        appendCsvEscaped(out, r.key); out.push_back(',');
        appendCsvEscaped(out, r.meta); out.push_back(',');
        appendCsvEscaped(out, r.refText); out.push_back(',');
        appendCsvEscaped(out, r.targetText); out.push_back(',');
        appendCsvEscaped(out, r.warning); out += "\r\n";
    }
    return out;
}

// --- CSV parsing ---

inline bool parseCsvTable(std::string_view raw, std::vector<std::vector<std::string>>& outRows, std::string& err) {
    outRows.clear();
    std::string_view content = stripUtf8BomView(raw);
    std::vector<std::string> row;
    std::string field;
    bool inQuote = false;
    size_t i = 0;
    const size_t n = content.size();

    while (i < n) {
        char c = content[i];
        if (inQuote) {
            if (c == '"') {
                if (i + 1 < n && content[i + 1] == '"') {
                    field.push_back('"');
                    i += 2;
                } else {
                    inQuote = false;
                    ++i;
                }
            } else {
                field.push_back(c);
                ++i;
            }
        } else {
            if (c == '"' && field.empty()) {
                inQuote = true;
                ++i;
            } else if (c == ',') {
                row.push_back(normalizeLf(field));
                field.clear();
                ++i;
            } else if (c == '\r' || c == '\n') {
                if (c == '\r' && i + 1 < n && content[i + 1] == '\n') ++i;
                ++i;
                row.push_back(normalizeLf(field));
                field.clear();
                if (!(row.size() == 1 && row[0].empty())) {
                    outRows.push_back(std::move(row));
                }
                row.clear();
            } else {
                field.push_back(c);
                ++i;
            }
        }
    }
    if (inQuote) {
        err = "CSV 存在未闭合的双引号";
        return false;
    }
    if (!field.empty() || !row.empty()) {
        row.push_back(normalizeLf(field));
        if (!(row.size() == 1 && row[0].empty())) {
            outRows.push_back(std::move(row));
        }
    }
    return true;
}

inline bool readCsvRows(const fs::path& path, std::vector<CsvRow>& out, std::string& err) {
    std::string raw;
    if (!readAllBytes(path, raw, err)) return false;
    std::vector<std::vector<std::string>> table;
    if (!parseCsvTable(raw, table, err)) return false;
    if (table.empty()) {
        err = "CSV 文件为空";
        return false;
    }

    // Flexible header mapping (supports standard 7-col export or minimal key + target_text)
    int colMode = -1, colFile = -1, colKey = -1, colMeta = -1, colRef = -1, colTarget = -1, colWarn = -1;
    const auto& hdr = table[0];
    for (int c = 0; c < static_cast<int>(hdr.size()); ++c) {
        std::string_view hv = hdr[c];
        while (!hv.empty() && (hv.front() == ' ' || hv.front() == '\t')) hv.remove_prefix(1);
        while (!hv.empty() && (hv.back() == ' ' || hv.back() == '\t')) hv.remove_suffix(1);
        std::string h = toLowerAscii(hv);
        if (h == "mode") colMode = c;
        else if (h == "file") colFile = c;
        else if (h == "key" || h == "id") colKey = c;
        else if (h == "meta") colMeta = c;
        else if (h == "source_ref" || h == "jpn" || h == "source" || h == "ref") colRef = c;
        else if (h == "target_text" || h == "target" || h == "translation" || h == "text") colTarget = c;
        else if (h == "warning" || h == "status") colWarn = c;
    }
    if (colKey < 0 || colTarget < 0) {
        err = "CSV 缺少必需表头列 (需要 key 与 target_text 列)";
        return false;
    }

    out.clear();
    out.reserve(table.size() - 1);
    for (size_t r = 1; r < table.size(); ++r) {
        auto& cols = table[r];
        if (static_cast<size_t>(colKey) >= cols.size() || cols[static_cast<size_t>(colKey)].empty()) {
            continue;
        }
        auto take = [&](int idx) -> std::string {
            return (idx >= 0 && static_cast<size_t>(idx) < cols.size())
                ? std::move(cols[static_cast<size_t>(idx)])
                : std::string();
        };
        CsvRow row;
        row.mode = take(colMode);
        row.file = take(colFile);
        row.key = take(colKey);
        row.meta = take(colMeta);
        row.refText = take(colRef);
        row.targetText = take(colTarget);
        row.warning = take(colWarn);
        out.push_back(std::move(row));
    }
    return true;
}

} // namespace loctool
