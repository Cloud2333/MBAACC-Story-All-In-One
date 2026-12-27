#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <climits>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <deque>
#include <filesystem>
#include <type_traits>
#include <fstream>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "../../vn_ingame/runtime/player_common.h"
#include "../../vn_ingame/third_party/json.hpp"
#include "heroine12_audio.h"

namespace heroine12 {

inline std::wstring utf8ToWide(std::string_view s) {
    return player_common::utf8ToWide(s);
}

// The script VM indexes UTF-16 code units. Windows replaces a surrogate split
// by substr with U+FFFD when encoding to UTF-8 without WC_ERR_INVALID_CHARS.
inline std::string jsSubstr(const std::wstring& text, double start, double length) {
    const double size = static_cast<double>(text.size());
    start = std::isnan(start) ? 0.0 : std::trunc(start);
    if (start < 0) start = (std::max)(0.0, size + start);
    if (start >= size || std::isnan(length) || length < 1) return {};
    const int count = static_cast<int>((std::min)(length, size - start));
    const auto* first = text.data() + static_cast<size_t>(start);
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, first, count, nullptr, 0, nullptr, nullptr);
    if (bytes <= 0) return {};
    std::string result(static_cast<size_t>(bytes), '\0');
    if (!WideCharToMultiByte(CP_UTF8, 0, first, count, result.data(), bytes, nullptr, nullptr)) return {};
    return result;
}

inline double scriptNumber(const std::string& text, double fallback) {
    char* end = nullptr;
    const double value = std::strtod(text.c_str(), &end);
    if (end == text.c_str() || !std::isfinite(value) || value < INT_MIN || value > INT_MAX) return fallback;
    while (std::isspace(static_cast<unsigned char>(*end))) ++end;
    return end == text.c_str() + text.size() ? value : fallback;
}

inline std::string toLowerAscii(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

// Exact RFC 1321 MD5 matching engine/hash.js _hexhash()
inline std::string md5Hex(const std::string& input) {
    static constexpr uint32_t kTable[64] = {
        0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,
        0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,
        0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,
        0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
        0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,
        0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
        0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,
        0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391
    };
    static constexpr uint32_t kShift[64] = {
        7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,
        5, 9,14,20,5, 9,14,20,5, 9,14,20,5, 9,14,20,
        4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,
        6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21
    };
    std::vector<uint8_t> msg(input.begin(), input.end());
    const uint64_t bitLen = static_cast<uint64_t>(msg.size()) * 8u;
    msg.push_back(0x80);
    while ((msg.size() % 64) != 56) msg.push_back(0);
    for (int i = 0; i < 8; ++i) msg.push_back(static_cast<uint8_t>((bitLen >> (8 * i)) & 0xFF));

    uint32_t a0 = 0x67452301, b0 = 0xefcdab89, c0 = 0x98badcfe, d0 = 0x10325476;
    for (size_t off = 0; off < msg.size(); off += 64) {
        uint32_t M[16]{};
        for (int i = 0; i < 16; ++i) {
            M[i] = static_cast<uint32_t>(msg[off + i * 4]) |
                   (static_cast<uint32_t>(msg[off + i * 4 + 1]) << 8) |
                   (static_cast<uint32_t>(msg[off + i * 4 + 2]) << 16) |
                   (static_cast<uint32_t>(msg[off + i * 4 + 3]) << 24);
        }
        uint32_t A = a0, B = b0, C = c0, D = d0;
        for (int i = 0; i < 64; ++i) {
            uint32_t F = 0, g = 0;
            if (i < 16) { F = (B & C) | ((~B) & D); g = i; }
            else if (i < 32) { F = (D & B) | ((~D) & C); g = (5 * i + 1) % 16; }
            else if (i < 48) { F = B ^ C ^ D; g = (3 * i + 5) % 16; }
            else { F = C ^ (B | (~D)); g = (7 * i) % 16; }
            const uint32_t sum = F + A + kTable[i] + M[g];
            A = D;
            D = C;
            C = B;
            const uint32_t s = kShift[i];
            B = B + ((sum << s) | (sum >> (32 - s)));
        }
        a0 += A; b0 += B; c0 += C; d0 += D;
    }
    const uint32_t digest[4] = {a0, b0, c0, d0};
    static constexpr char hex[] = "0123456789abcdef";
    std::string out;
    out.reserve(32);
    for (uint32_t w : digest) {
        for (int b = 0; b < 4; ++b) {
            const uint8_t byte = static_cast<uint8_t>((w >> (8 * b)) & 0xFF);
            out.push_back(hex[(byte >> 4) & 0xF]);
            out.push_back(hex[byte & 0xF]);
        }
    }
    return out;
}

// ============================================================================
// Compact JS-subset Value + Recursive Descent Evaluator for AdSphere Scripts
// ============================================================================
struct JsVal {
    enum class Type { Undefined, Null, Bool, Number, String, Array, Object };
    Type type = Type::Undefined;
    bool b = false;
    double n = 0.0;
    std::string s;
    std::shared_ptr<std::vector<JsVal>> arr;
    std::shared_ptr<std::unordered_map<std::string, JsVal>> obj;

    static JsVal undef() { return {}; }
    static JsVal makeNull() { JsVal v; v.type = Type::Null; return v; }
    static JsVal makeBool(bool x) { JsVal v; v.type = Type::Bool; v.b = x; return v; }
    static JsVal makeNum(double x) { JsVal v; v.type = Type::Number; v.n = x; return v; }
    static JsVal makeStr(std::string x) { JsVal v; v.type = Type::String; v.s = std::move(x); return v; }
    static JsVal makeArr() { JsVal v; v.type = Type::Array; v.arr = std::make_shared<std::vector<JsVal>>(); return v; }
    static JsVal makeObj() { JsVal v; v.type = Type::Object; v.obj = std::make_shared<std::unordered_map<std::string, JsVal>>(); return v; }

    bool isUndef() const { return type == Type::Undefined; }

    bool toBool() const {
        switch (type) {
        case Type::Undefined:
        case Type::Null: return false;
        case Type::Bool: return b;
        case Type::Number: return n != 0.0 && !std::isnan(n);
        case Type::String: return !s.empty();
        case Type::Array:
        case Type::Object: return true;
        }
        return false;
    }

    double toNumber() const {
        switch (type) {
        case Type::Undefined: return std::nan("");
        case Type::Null: return 0.0;
        case Type::Bool: return b ? 1.0 : 0.0;
        case Type::Number: return n;
        case Type::String: {
            size_t first = 0, last = s.size();
            while (first < last && std::isspace(static_cast<unsigned char>(s[first]))) ++first;
            while (last > first && std::isspace(static_cast<unsigned char>(s[last - 1]))) --last;
            if (first == last) return 0.0;
            const auto t = s.substr(first, last - first);
            char* end = nullptr;
            const double val = std::strtod(t.c_str(), &end);
            return end == t.c_str() + t.size() ? val : std::nan("");
        }
        default: return std::nan("");
        }
    }

    std::string toString() const {
        switch (type) {
        case Type::Undefined: return "undefined";
        case Type::Null: return "null";
        case Type::Bool: return b ? "true" : "false";
        case Type::Number: {
            if (std::isnan(n)) return "NaN";
            if (std::floor(n) == n && std::fabs(n) < 1e15) {
                return std::to_string(static_cast<long long>(n));
            }
            std::ostringstream oss;
            oss << n;
            return oss.str();
        }
        case Type::String: return s;
        case Type::Array: return "[Array]";
        case Type::Object: return "[Object]";
        }
        return {};
    }

    std::string typeOfStr() const {
        switch (type) {
        case Type::Undefined: return "undefined";
        case Type::Null: return "object";
        case Type::Bool: return "boolean";
        case Type::Number: return "number";
        case Type::String: return "string";
        case Type::Array:
        case Type::Object: return "object";
        }
        return "undefined";
    }

    static bool looseEqual(const JsVal& a, const JsVal& b) {
        if (a.type == b.type) {
            switch (a.type) {
            case Type::Undefined:
            case Type::Null: return true;
            case Type::Bool: return a.b == b.b;
            case Type::Number: return a.n == b.n;
            case Type::String: return a.s == b.s;
            case Type::Array: return a.arr == b.arr;
            case Type::Object: return a.obj == b.obj;
            }
        }
        if ((a.type == Type::Undefined && b.type == Type::Null) ||
            (a.type == Type::Null && b.type == Type::Undefined)) return true;
        if (a.type == Type::Undefined || b.type == Type::Undefined ||
            a.type == Type::Null || b.type == Type::Null) return false;
        if (a.type == Type::Number || b.type == Type::Number ||
            a.type == Type::Bool || b.type == Type::Bool) {
            return a.toNumber() == b.toNumber();
        }
        return a.toString() == b.toString();
    }
};

struct JsEnv {
    JsVal tf = JsVal::makeObj();
    JsVal mp = JsVal::makeObj();
    JsVal f = JsVal::makeObj();
    JsVal sf = JsVal::makeObj();
    JsVal browser = [] {
        auto o = JsVal::makeObj();
        (*o.obj)["isIOs"] = JsVal::makeBool(false);
        (*o.obj)["isAndroid"] = JsVal::makeBool(false);
        return o;
    }();
};

class JsParser {
public:
    JsParser(const std::string& src, JsEnv& env) : src_(src), env_(env) {}

    JsVal evalProgram(bool* ok = nullptr) try {
        JsVal last = JsVal::undef();
        skipWs();
        while (pos_ < src_.size() && !error_) {
            if (peek() == ';') { ++pos_; skipWs(); continue; }
            last = parseStatement();
            skipWs();
            if (pos_ < src_.size() && peek() == ';') { ++pos_; skipWs(); }
        }
        if (ok) *ok = !error_;
        return last;
    } catch (DepthExceeded) {
        tooDeep_ = true;
        fail("script nesting limit");
        if (ok) *ok = false;
        return JsVal::undef();
    }

    bool tooDeep() const { return tooDeep_; }
    const std::string& errorMessage() const { return errorMsg_; }

private:
    // Cover all recursion cycles, including skipped if statements and unary chains.
    struct DepthExceeded {};
    struct DepthGuard {
        unsigned& depth;
        explicit DepthGuard(unsigned& value) : depth(value) {
            if (depth >= 64) throw DepthExceeded{};
            ++depth;
        }
        ~DepthGuard() { --depth; }
    };
    unsigned depth_ = 0;
    bool tooDeep_ = false;

    struct LValue {
        std::function<JsVal()> get;
        std::function<void(const JsVal&)> set;
        bool assignable = false;
    };

    char peek(size_t offset = 0) const {
        return (pos_ + offset < src_.size()) ? src_[pos_ + offset] : '\0';
    }

    void skipWs() {
        while (pos_ < src_.size()) {
            const unsigned char c = static_cast<unsigned char>(src_[pos_]);
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') ++pos_;
            else break;
        }
    }

    bool match(const char* lit) {
        skipWs();
        const size_t len = std::strlen(lit);
        if (pos_ + len <= src_.size() && src_.compare(pos_, len, lit) == 0) {
            pos_ += len;
            return true;
        }
        return false;
    }

    bool matchKeyword(const char* kw) {
        skipWs();
        const size_t len = std::strlen(kw);
        if (pos_ + len <= src_.size() && src_.compare(pos_, len, kw) == 0) {
            const unsigned char next = pos_ + len < src_.size() ? static_cast<unsigned char>(src_[pos_ + len]) : 0;
            if (!isIdentCont(next)) {
                pos_ += len;
                return true;
            }
        }
        return false;
    }

    static bool isIdentStart(unsigned char c) {
        return std::isalpha(c) || c == '_' || c == '$' || c >= 0x80;
    }
    static bool isIdentCont(unsigned char c) {
        return std::isalnum(c) || c == '_' || c == '$' || c >= 0x80;
    }

    void fail(const std::string& msg) {
        if (!error_) { error_ = true; errorMsg_ = msg + " at pos " + std::to_string(pos_) + " in: " + src_; }
    }

    std::string parseIdent() {
        skipWs();
        const size_t start = pos_;
        if (pos_ < src_.size() && isIdentStart(static_cast<unsigned char>(src_[pos_]))) {
            ++pos_;
            while (pos_ < src_.size() && isIdentCont(static_cast<unsigned char>(src_[pos_]))) ++pos_;
        }
        return src_.substr(start, pos_ - start);
    }

    JsVal parseStatement() {
        DepthGuard guard(depth_);
        skipWs();
        if (matchKeyword("if")) {
            if (!match("(")) { fail("expected '(' after if"); return JsVal::undef(); }
            const JsVal cond = parseComma();
            if (!match(")")) { fail("expected ')' after if cond"); return JsVal::undef(); }
            JsVal res = JsVal::undef();
            if (cond.toBool()) {
                res = parseBlockOrStmt(true);
                skipWs();
                if (matchKeyword("else")) parseBlockOrStmt(false);
            } else {
                parseBlockOrStmt(false);
                skipWs();
                if (matchKeyword("else")) res = parseBlockOrStmt(true);
            }
            return res;
        }
        if (peek() == '{') return parseBlockOrStmt(true);
        if (peek() == ';') return JsVal::undef();
        return parseComma();
    }

    JsVal parseBlockOrStmt(bool execute) {
        skipWs();
        if (!execute) {
            skipStmtSyntax();
            return JsVal::undef();
        }
        if (match("{")) {
            JsVal last = JsVal::undef();
            skipWs();
            while (pos_ < src_.size() && peek() != '}' && !error_) {
                if (peek() == ';') { ++pos_; skipWs(); continue; }
                last = parseStatement();
                skipWs();
                if (peek() == ';') { ++pos_; skipWs(); }
            }
            if (!match("}")) fail("expected '}'");
            return last;
        }
        JsVal res = parseStatement();
        skipWs();
        if (peek() == ';') ++pos_;
        return res;
    }

    void skipStmtSyntax() {
        DepthGuard guard(depth_);
        skipWs();
        if (matchKeyword("if")) {
            skipWs();
            if (peek() == '(') {
                int paren = 0;
                while (pos_ < src_.size()) {
                    const char c = src_[pos_++];
                    if (c == '\'' || c == '"') skipStringBody(c);
                    else if (c == '(') ++paren;
                    else if (c == ')' && --paren == 0) break;
                }
            }
            skipStmtSyntax();
            skipWs();
            if (matchKeyword("else")) skipStmtSyntax();
            return;
        }
        if (peek() == '{') {
            int depth = 0;
            while (pos_ < src_.size()) {
                const char c = src_[pos_++];
                if (c == '\'' || c == '"') skipStringBody(c);
                else if (c == '{') ++depth;
                else if (c == '}' && --depth == 0) break;
            }
            return;
        }
        int paren = 0, brack = 0, brace = 0;
        while (pos_ < src_.size()) {
            const char c = src_[pos_];
            if (c == '\'' || c == '"') { ++pos_; skipStringBody(c); continue; }
            if (c == '(') ++paren;
            else if (c == ')') { if (paren > 0) --paren; else break; }
            else if (c == '[') ++brack;
            else if (c == ']') { if (brack > 0) --brack; else break; }
            else if (c == '{') ++brace;
            else if (c == '}') { if (brace > 0) --brace; else if (paren == 0 && brack == 0) break; }
            else if (paren == 0 && brack == 0 && brace == 0 && c == ';') { ++pos_; break; }
            ++pos_;
        }
    }

    void skipStringBody(char quote) {
        while (pos_ < src_.size()) {
            const char c = src_[pos_++];
            if (c == '\\' && pos_ < src_.size()) { ++pos_; continue; }
            if (c == quote) break;
        }
    }

    JsVal parseComma() {
        JsVal v = parseAssign();
        while (!error_) {
            skipWs();
            if (peek() == ',') {
                ++pos_;
                v = parseAssign();
            } else break;
        }
        return v;
    }

    bool hasAssignAfterLhs() const {
        size_t p = pos_;
        auto skipW = [&]() {
            while (p < src_.size()) {
                const unsigned char c = static_cast<unsigned char>(src_[p]);
                if (c == ' ' || c == '\t' || c == '\r' || c == '\n') ++p;
                else break;
            }
        };
        skipW();
        if (p >= src_.size() || !isIdentStart(static_cast<unsigned char>(src_[p]))) return false;
        const size_t idStart = p;
        ++p;
        while (p < src_.size() && isIdentCont(static_cast<unsigned char>(src_[p]))) ++p;
        const std::string firstId = src_.substr(idStart, p - idStart);
        if (firstId == "typeof" || firstId == "void" || firstId == "true" || firstId == "false" ||
            firstId == "null" || firstId == "undefined" || firstId == "if" || firstId == "else") {
            return false;
        }
        while (p < src_.size()) {
            skipW();
            if (p < src_.size() && src_[p] == '.') {
                ++p;
                skipW();
                if (p >= src_.size() || !isIdentStart(static_cast<unsigned char>(src_[p]))) return false;
                ++p;
                while (p < src_.size() && isIdentCont(static_cast<unsigned char>(src_[p]))) ++p;
            } else if (p < src_.size() && src_[p] == '[') {
                int depth = 0;
                while (p < src_.size()) {
                    const char c = src_[p++];
                    if (c == '\'' || c == '"') {
                        while (p < src_.size()) {
                            const char sc = src_[p++];
                            if (sc == '\\' && p < src_.size()) { ++p; continue; }
                            if (sc == c) break;
                        }
                    } else if (c == '[') ++depth;
                    else if (c == ']' && --depth == 0) break;
                }
                if (depth != 0) return false;
            } else break;
        }
        skipW();
        if (p >= src_.size()) return false;
        const char c0 = src_[p];
        const char c1 = (p + 1 < src_.size()) ? src_[p + 1] : '\0';
        if (c0 == '=' && c1 != '=') return true;
        if ((c0 == '+' || c0 == '-' || c0 == '*' || c0 == '/') && c1 == '=') return true;
        return false;
    }

    JsVal parseAssign() {
        DepthGuard guard(depth_);
        if (hasAssignAfterLhs()) {
            LValue lhs = parsePostfixLVal();
            skipWs();
            if (!lhs.assignable) {
                fail("invalid assignment target");
                return JsVal::undef();
            }
            if (pos_ < src_.size()) {
                if (peek() == '=' && peek(1) != '=') {
                    ++pos_;
                    JsVal rhs = parseAssign();
                    lhs.set(rhs);
                    return rhs;
                }
                if (peek() == '+' && peek(1) == '=') {
                    pos_ += 2;
                    JsVal rhs = parseAssign();
                    JsVal cur = lhs.get();
                    JsVal res = (cur.type == JsVal::Type::String || rhs.type == JsVal::Type::String)
                        ? JsVal::makeStr(cur.toString() + rhs.toString())
                        : JsVal::makeNum(cur.toNumber() + rhs.toNumber());
                    lhs.set(res);
                    return res;
                }
                if (peek() == '-' && peek(1) == '=') {
                    pos_ += 2;
                    JsVal rhs = parseAssign();
                    JsVal cur = lhs.get();
                    JsVal res = JsVal::makeNum(cur.toNumber() - rhs.toNumber());
                    lhs.set(res);
                    return res;
                }
                if (peek() == '*' && peek(1) == '=') {
                    pos_ += 2;
                    JsVal rhs = parseAssign();
                    JsVal cur = lhs.get();
                    JsVal res = JsVal::makeNum(cur.toNumber() * rhs.toNumber());
                    lhs.set(res);
                    return res;
                }
                if (peek() == '/' && peek(1) == '=') {
                    pos_ += 2;
                    JsVal rhs = parseAssign();
                    JsVal cur = lhs.get();
                    const double r = rhs.toNumber();
                    JsVal res = JsVal::makeNum(r != 0.0 ? cur.toNumber() / r : 0.0);
                    lhs.set(res);
                    return res;
                }
            }
            return lhs.get ? lhs.get() : JsVal::undef();
        }
        return parseTernary();
    }

    JsVal parseTernary() {
        JsVal cond = parseOr();
        skipWs();
        if (peek() == '?') {
            ++pos_;
            if (cond.toBool()) {
                JsVal t = parseAssign();
                if (!match(":")) { fail("expected ':' in ternary"); return JsVal::undef(); }
                skipTernaryBranch();
                return t;
            } else {
                skipTernaryBranch();
                if (!match(":")) { fail("expected ':' in ternary"); return JsVal::undef(); }
                return parseAssign();
            }
        }
        return cond;
    }

    void skipTernaryBranch() {
        int paren = 0, brack = 0, brace = 0, qDepth = 0;
        while (pos_ < src_.size()) {
            const char c = src_[pos_];
            if (c == '\'' || c == '"') { ++pos_; skipStringBody(c); continue; }
            if (c == '(') ++paren;
            else if (c == ')') { if (paren > 0) --paren; else break; }
            else if (c == '[') ++brack;
            else if (c == ']') { if (brack > 0) --brack; else break; }
            else if (c == '{') ++brace;
            else if (c == '}') { if (brace > 0) --brace; else break; }
            else if (paren == 0 && brack == 0 && brace == 0) {
                if (c == '?') ++qDepth;
                else if (c == ':') {
                    if (qDepth > 0) --qDepth;
                    else break;
                } else if (c == ';' || c == ',') break;
            }
            ++pos_;
        }
    }

    JsVal parseOr() {
        JsVal left = parseAnd();
        while (!error_) {
            skipWs();
            if (peek() == '|' && peek(1) == '|') {
                pos_ += 2;
                if (left.toBool()) { skipLogicalRhs(true); }
                else { left = parseAnd(); }
            } else break;
        }
        return left;
    }

    JsVal parseAnd() {
        JsVal left = parseEquality();
        while (!error_) {
            skipWs();
            if (peek() == '&' && peek(1) == '&') {
                pos_ += 2;
                if (!left.toBool()) { skipLogicalRhs(false); }
                else { left = parseEquality(); }
            } else break;
        }
        return left;
    }

    void skipLogicalRhs(bool isOr) {
        int paren = 0, brack = 0, brace = 0;
        while (pos_ < src_.size()) {
            const char c = src_[pos_];
            if (c == '\'' || c == '"') { ++pos_; skipStringBody(c); continue; }
            if (c == '(') ++paren;
            else if (c == ')') { if (paren > 0) --paren; else break; }
            else if (c == '[') ++brack;
            else if (c == ']') { if (brack > 0) --brack; else break; }
            else if (c == '{') ++brace;
            else if (c == '}') { if (brace > 0) --brace; else break; }
            else if (paren == 0 && brack == 0 && brace == 0) {
                if (c == ';' || c == ',' || c == '?' || c == ':') break;
                if (c == '|' && peek(1) == '|') break;
                if (!isOr && c == '&' && peek(1) == '&') break;
            }
            ++pos_;
        }
    }

    JsVal parseEquality() {
        JsVal left = parseRelational();
        while (!error_) {
            skipWs();
            if (peek() == '=' && peek(1) == '=' && peek(2) == '=') {
                pos_ += 3;
                JsVal right = parseRelational();
                left = JsVal::makeBool(left.type == right.type && JsVal::looseEqual(left, right));
            } else if (peek() == '!' && peek(1) == '=' && peek(2) == '=') {
                pos_ += 3;
                JsVal right = parseRelational();
                left = JsVal::makeBool(!(left.type == right.type && JsVal::looseEqual(left, right)));
            } else if (peek() == '=' && peek(1) == '=') {
                pos_ += 2;
                JsVal right = parseRelational();
                left = JsVal::makeBool(JsVal::looseEqual(left, right));
            } else if (peek() == '!' && peek(1) == '=') {
                pos_ += 2;
                JsVal right = parseRelational();
                left = JsVal::makeBool(!JsVal::looseEqual(left, right));
            } else break;
        }
        return left;
    }

    static std::optional<size_t> arrayIndex(const JsVal& key) {
        constexpr size_t maxElements = 65536;
        const double index = key.toNumber();
        if (!std::isfinite(index) || index < 0 || index >= maxElements || std::trunc(index) != index)
            return std::nullopt;
        return static_cast<size_t>(index);
    }

    JsVal parseRelational() {
        JsVal left = parseAdditive();
        while (!error_) {
            skipWs();
            if (peek() == '<' && peek(1) == '=') {
                pos_ += 2;
                left = JsVal::makeBool(left.toNumber() <= parseAdditive().toNumber());
            } else if (peek() == '>' && peek(1) == '=') {
                pos_ += 2;
                left = JsVal::makeBool(left.toNumber() >= parseAdditive().toNumber());
            } else if (peek() == '<') {
                ++pos_;
                left = JsVal::makeBool(left.toNumber() < parseAdditive().toNumber());
            } else if (peek() == '>') {
                ++pos_;
                left = JsVal::makeBool(left.toNumber() > parseAdditive().toNumber());
            } else if (matchKeyword("in")) {
                JsVal right = parseAdditive();
                const std::string key = left.toString();
                bool found = false;
                if (right.type == JsVal::Type::Object && right.obj) {
                    found = right.obj->find(key) != right.obj->end();
                } else if (right.type == JsVal::Type::Array && right.arr) {
                    const auto idx = arrayIndex(left);
                    found = idx && *idx < right.arr->size();
                }
                left = JsVal::makeBool(found);
            } else break;
        }
        return left;
    }

    JsVal parseAdditive() {
        JsVal left = parseMultiplicative();
        while (!error_) {
            skipWs();
            if (peek() == '+' && peek(1) != '+' && peek(1) != '=') {
                ++pos_;
                JsVal right = parseMultiplicative();
                if (left.type == JsVal::Type::String || right.type == JsVal::Type::String) {
                    left = JsVal::makeStr(left.toString() + right.toString());
                } else {
                    left = JsVal::makeNum(left.toNumber() + right.toNumber());
                }
            } else if (peek() == '-' && peek(1) != '-' && peek(1) != '=') {
                ++pos_;
                JsVal right = parseMultiplicative();
                left = JsVal::makeNum(left.toNumber() - right.toNumber());
            } else break;
        }
        return left;
    }

    JsVal parseMultiplicative() {
        JsVal left = parseUnary();
        while (!error_) {
            skipWs();
            if (peek() == '*') {
                ++pos_;
                left = JsVal::makeNum(left.toNumber() * parseUnary().toNumber());
            } else if (peek() == '/') {
                ++pos_;
                const double r = parseUnary().toNumber();
                left = JsVal::makeNum(r != 0.0 ? left.toNumber() / r : 0.0);
            } else if (peek() == '%') {
                ++pos_;
                const double r = parseUnary().toNumber();
                left = JsVal::makeNum(r != 0.0 ? std::fmod(left.toNumber(), r) : 0.0);
            } else break;
        }
        return left;
    }

    JsVal parseUnary() {
        DepthGuard guard(depth_);
        skipWs();
        if (peek() == '!' && peek(1) != '=') {
            ++pos_;
            return JsVal::makeBool(!parseUnary().toBool());
        }
        if (peek() == '+' && peek(1) == '+') {
            pos_ += 2;
            LValue lv = parsePostfixLVal();
            const double nv = (lv.get ? lv.get().toNumber() : 0.0) + 1.0;
            if (lv.assignable) lv.set(JsVal::makeNum(nv));
            return JsVal::makeNum(nv);
        }
        if (peek() == '-' && peek(1) == '-') {
            pos_ += 2;
            LValue lv = parsePostfixLVal();
            const double nv = (lv.get ? lv.get().toNumber() : 0.0) - 1.0;
            if (lv.assignable) lv.set(JsVal::makeNum(nv));
            return JsVal::makeNum(nv);
        }
        if (peek() == '-' && peek(1) != '-') {
            ++pos_;
            return JsVal::makeNum(-parseUnary().toNumber());
        }
        if (peek() == '+' && peek(1) != '+') {
            ++pos_;
            return JsVal::makeNum(parseUnary().toNumber());
        }
        if (matchKeyword("typeof")) {
            return JsVal::makeStr(parseUnary().typeOfStr());
        }
        if (matchKeyword("void")) {
            (void)parseUnary();
            return JsVal::undef();
        }
        LValue lv = parsePostfixLVal();
        return lv.get ? lv.get() : JsVal::undef();
    }

    LValue parsePostfixLVal() {
        LValue lv = parsePrimaryLVal();
        while (!error_) {
            skipWs();
            if (peek() == '.') {
                ++pos_;
                std::string prop = parseIdent();
                JsVal base = lv.get ? lv.get() : JsVal::undef();
                if (prop == "substr" || prop == "floor") {
                    skipWs();
                    if (match("(")) {
                        std::vector<JsVal> args;
                        skipWs();
                        while (pos_ < src_.size() && peek() != ')' && !error_) {
                            args.push_back(parseAssign());
                            skipWs();
                            if (peek() == ',') { ++pos_; skipWs(); }
                        }
                        if (!match(")")) fail("expected ')' in method call");
                        JsVal res = JsVal::undef();
                        if (prop == "substr") {
                            const auto s = utf8ToWide(base.toString());
                            const double start = args.empty() ? 0.0 : args[0].toNumber();
                            const double length = args.size() < 2 || args[1].type == JsVal::Type::Undefined
                                ? static_cast<double>(s.size()) : args[1].toNumber();
                            res = JsVal::makeStr(jsSubstr(s, start, length));
                        } else if (prop == "floor") {
                            res = JsVal::makeNum(args.empty() ? 0.0 : std::floor(args[0].toNumber()));
                        }
                        lv = {[res] { return res; }, {}, false};
                        continue;
                    }
                }
                if (prop == "length") {
                    JsVal res = JsVal::makeNum(0);
                    if (base.type == JsVal::Type::Array && base.arr) res = JsVal::makeNum(static_cast<double>(base.arr->size()));
                    else if (base.type == JsVal::Type::String) res = JsVal::makeNum(static_cast<double>(utf8ToWide(base.s).size()));
                    lv = {[res] { return res; }, {}, false};
                    continue;
                }
                if (base.type == JsVal::Type::Object && base.obj) {
                    auto objPtr = base.obj;
                    lv = {
                        [objPtr, prop] {
                            auto it = objPtr->find(prop);
                            return it != objPtr->end() ? it->second : JsVal::undef();
                        },
                        [objPtr, prop](const JsVal& v) { (*objPtr)[prop] = v; },
                        true
                    };
                } else {
                    lv = {[] { return JsVal::undef(); }, {}, false};
                }
            } else if (peek() == '[') {
                ++pos_;
                JsVal keyVal = parseComma();
                if (!match("]")) fail("expected ']'");
                JsVal base = lv.get ? lv.get() : JsVal::undef();
                if (base.type == JsVal::Type::Array && base.arr) {
                    auto arrPtr = base.arr;
                    const auto idx = arrayIndex(keyVal);
                    lv = {
                        [arrPtr, idx] {
                            return idx && *idx < arrPtr->size() ? (*arrPtr)[*idx] : JsVal::undef();
                        },
                        [arrPtr, idx](const JsVal& v) {
                            if (!idx) return;
                            if (*idx >= arrPtr->size()) arrPtr->resize(*idx + 1);
                            (*arrPtr)[*idx] = v;
                        },
                        true
                    };
                } else if (base.type == JsVal::Type::Object && base.obj) {
                    auto objPtr = base.obj;
                    const std::string key = keyVal.toString();
                    lv = {
                        [objPtr, key] {
                            auto it = objPtr->find(key);
                            return it != objPtr->end() ? it->second : JsVal::undef();
                        },
                        [objPtr, key](const JsVal& v) { (*objPtr)[key] = v; },
                        true
                    };
                } else {
                    lv = {[] { return JsVal::undef(); }, {}, false};
                }
            } else if (peek() == '+' && peek(1) == '+') {
                pos_ += 2;
                const double oldVal = lv.get ? lv.get().toNumber() : 0.0;
                if (lv.assignable) lv.set(JsVal::makeNum(oldVal + 1.0));
                lv = {[oldVal] { return JsVal::makeNum(oldVal); }, {}, false};
            } else if (peek() == '-' && peek(1) == '-') {
                pos_ += 2;
                const double oldVal = lv.get ? lv.get().toNumber() : 0.0;
                if (lv.assignable) lv.set(JsVal::makeNum(oldVal - 1.0));
                lv = {[oldVal] { return JsVal::makeNum(oldVal); }, {}, false};
            } else break;
        }
        return lv;
    }

    LValue parsePrimaryLVal() {
        skipWs();
        if (pos_ >= src_.size()) { fail("unexpected end of expression"); return {[] { return JsVal::undef(); }, {}, false}; }
        const char c = peek();
        if (c == '(') {
            ++pos_;
            JsVal v = parseComma();
            if (!match(")")) fail("expected ')'");
            return {[v] { return v; }, {}, false};
        }
        if (c == '\'' || c == '"') {
            ++pos_;
            std::string s;
            while (pos_ < src_.size()) {
                const char ch = src_[pos_++];
                if (ch == '\\' && pos_ < src_.size()) {
                    const char esc = src_[pos_++];
                    if (esc == 'n') s.push_back('\n');
                    else if (esc == 'r') s.push_back('\r');
                    else if (esc == 't') s.push_back('\t');
                    else s.push_back(esc);
                } else if (ch == c) break;
                else s.push_back(ch);
            }
            return {[s] { return JsVal::makeStr(s); }, {}, false};
        }
        if (std::isdigit(static_cast<unsigned char>(c)) || (c == '.' && std::isdigit(static_cast<unsigned char>(peek(1))))) {
            const size_t start = pos_;
            while (pos_ < src_.size() && (std::isdigit(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '.')) ++pos_;
            const double num = std::strtod(src_.substr(start, pos_ - start).c_str(), nullptr);
            return {[num] { return JsVal::makeNum(num); }, {}, false};
        }
        if (c == '[') {
            ++pos_;
            JsVal arr = JsVal::makeArr();
            skipWs();
            while (pos_ < src_.size() && peek() != ']' && !error_) {
                arr.arr->push_back(parseAssign());
                skipWs();
                if (peek() == ',') { ++pos_; skipWs(); }
            }
            if (!match("]")) fail("expected ']' in array literal");
            return {[arr] { return arr; }, {}, false};
        }
        if (c == '{') {
            ++pos_;
            JsVal obj = JsVal::makeObj();
            skipWs();
            while (pos_ < src_.size() && peek() != '}' && !error_) {
                std::string k;
                if (peek() == '\'' || peek() == '"') k = parsePrimaryLVal().get().toString();
                else k = parseIdent();
                if (!match(":")) { fail("expected ':' in object literal"); break; }
                (*obj.obj)[k] = parseAssign();
                skipWs();
                if (peek() == ',') { ++pos_; skipWs(); }
            }
            if (!match("}")) fail("expected '}' in object literal");
            return {[obj] { return obj; }, {}, false};
        }
        std::string id = parseIdent();
        if (id.empty()) { fail(std::string("unexpected char '") + c + "'"); return {[] { return JsVal::undef(); }, {}, false}; }
        if (id == "true") return {[] { return JsVal::makeBool(true); }, {}, false};
        if (id == "false") return {[] { return JsVal::makeBool(false); }, {}, false};
        if (id == "undefined") return {[] { return JsVal::undef(); }, {}, false};
        if (id == "null") return {[] { return JsVal::makeNull(); }, {}, false};
        if (id == "tf") return {[this] { return env_.tf; }, [this](const JsVal& v) { env_.tf = v; }, true};
        if (id == "mp") return {[this] { return env_.mp; }, [this](const JsVal& v) { env_.mp = v; }, true};
        if (id == "f") return {[this] { return env_.f; }, [this](const JsVal& v) { env_.f = v; }, true};
        if (id == "sf") return {[this] { return env_.sf; }, [this](const JsVal& v) { env_.sf = v; }, true};
        if (id == "browser") return {[this] { return env_.browser; }, {}, false};
        if (id == "Math") return {[] { return JsVal::makeObj(); }, {}, false};
        // Built-in functions: Number(x), _hexhash(x)
        skipWs();
        if (peek() == '(') {
            ++pos_;
            std::vector<JsVal> args;
            skipWs();
            while (pos_ < src_.size() && peek() != ')' && !error_) {
                args.push_back(parseAssign());
                skipWs();
                if (peek() == ',') { ++pos_; skipWs(); }
            }
            if (!match(")")) fail("expected ')' in function call");
            JsVal res = JsVal::undef();
            if (id == "Number") res = JsVal::makeNum(args.empty() ? 0.0 : args[0].toNumber());
            else if (id == "_hexhash") res = JsVal::makeStr(args.empty() ? "" : md5Hex(args[0].toString()));
            else fail("unknown function: " + id);
            return {[res] { return res; }, {}, false};
        }
        return {[] { return JsVal::undef(); }, {}, false};
    }

    const std::string& src_;
    JsEnv& env_;
    size_t pos_ = 0;
    bool error_ = false;
    std::string errorMsg_;
};

// ============================================================================
// AdSphere / SphereScript Virtual Machine (800x600 Canvas + 8 Img + 3 Msg)
// ============================================================================
struct KeySpline {
    double x1 = 0, y1 = 0, x2 = 1, y2 = 1;
    double get(double t) const {
        if (x1 == y1 && x2 == y2) return t;
        double u = t;
        for (int i = 0; i < 4; ++i) {
            const double slope = 3.0 * (1.0 - 3.0 * x2 + 3.0 * x1) * u * u +
                                 2.0 * (3.0 * x2 - 6.0 * x1) * u + 3.0 * x1;
            if (std::fabs(slope) < 1e-9) break;
            const double x = (((1.0 - 3.0 * x2 + 3.0 * x1) * u + (3.0 * x2 - 6.0 * x1)) * u + 3.0 * x1) * u - t;
            u -= x / slope;
        }
        return (((1.0 - 3.0 * y2 + 3.0 * y1) * u + (3.0 * y2 - 6.0 * y1)) * u + 3.0 * y1) * u;
    }
};

struct MoveWaypoint {
    double left = 0.0;
    double top = 0.0;
    double opacity = 1.0;
    bool hasZoom = false;
    double zoom = 1.0;
    bool hasRotate = false;
    double rotate = 0.0;
};

struct MoveAnim {
    bool active = false;
    bool stopGame = false;
    bool canSkip = false;
    double delayMs = 0.0;
    double elapsedMs = 0.0;
    double durationMs = 0.0; // segmentTime * waypoints.size()
    double accel = 0.0;
    bool spline = false;
    MoveWaypoint start{};
    std::vector<MoveWaypoint> points;
};

struct ImageLayerState {
    bool visible = false;
    std::string storage; // lowercase imagelist key
    uint32_t fillColor = 0xFF333333u;
    bool hasFill = false;
    double x = 0.0, y = 0.0;
    double opacity = 1.0;
    double zoom = 1.0;
    double rotate = 0.0; // note adSphere dor = -1 -> screen rotates by -rotate deg!
    double afx = 0.0, afy = 0.0;
    int imgW = 0;
    MoveAnim move;
};

inline constexpr int MaxFontPixels = 256;
inline int fontPixels(double size) {
    return static_cast<int>((std::clamp)(size, 1.0, double(MaxFontPixels)));
}

struct FontState {
    int size = 24;
    uint32_t color = 0xFFFFFFFFu;
    // Keep the current locale's bold face, including after [er].
    bool bold = true;
    bool italic = false;
    std::wstring face;
    int rubySize = 10;
    int rubyOffset = 0;
    bool shadow = true;
    uint32_t shadowColor = 0xFF000000u;
    int shadowX = 0, shadowY = 0, shadowBlur = 5;
    bool edge = false;
    uint32_t edgeColor = 0xFF000000u;
};

// Drawing and ink measurement share the same canvas-to-GDI+ origins.
inline float baseTop(const FontState& f) { return -0.36f * f.size; }
inline float rubyTop(const FontState& f) {
    return -0.18f * f.size - 1.18f * f.rubySize - f.rubyOffset - 2.0f;
}

struct StyleState {
    enum class Align { Left, Center, Right };
    Align align = Align::Left;
    int lineSpacing = 6;
    int pitch = 0;
    int lineSize = 0;
    bool autoReturn = true;
};

struct DrawnSegment {
#ifdef HEROINE12_VM_AUDIT
    bool autoWrapped = false;
#endif
    std::wstring text;
    std::wstring ruby;
    double x = 0.0;
    double y = 0.0;
    FontState font;
    double width = 0.0;
    double baseWidth = 0.0, rubyWidth = 0.0;
};

struct TextCell {
    std::wstring ch, ruby;
    double width = 0, baseWidth = 0, rubyWidth = 0;
    double x = 0;
    int fittedSize = 0;
    bool wrap = false;
    size_t revealed = 0;
};

struct TextRow {
    size_t begin, end;
    double width;
};

inline size_t nextCharacter(const std::wstring& s, size_t i) {
    if (i + 1 < s.size() && s[i] >= 0xD800 && s[i] <= 0xDBFF &&
        s[i + 1] >= 0xDC00 && s[i + 1] <= 0xDFFF) return i + 2;
    return i + 1;
}

inline bool hangulSyllable(wchar_t ch) {
    return ch >= 0xAC00 && ch <= 0xD7A3;
}

inline bool legalBreak(wchar_t left, wchar_t right) {
    if (!left || !right) return true;
    constexpr wchar_t opening[] = L"「『（〈【《［〔“«｛‘([{";
    constexpr wchar_t closing[] = L"。，、！？…」』）〉】》］〕”»｝’：；—,.!?:;)]}";
    if (std::wcschr(opening, left) || std::wcschr(closing, right)) return false;
    // Prefer separators between words and Korean eojeol. Keep punctuation,
    // numbers and combining accents with the surrounding word.
    const auto wordChar = [](wchar_t ch) {
        return (ch >= L'!' && ch <= L'~') || (ch >= 0x00C0 && ch <= 0x024F) ||
               (ch >= 0x0400 && ch <= 0x052F) || hangulSyllable(ch) || ch == L'«' || ch == L'»' ||
               (ch >= 0x0300 && ch <= 0x036F) || ch == L'’' || ch == L'‘' ||
               ch == L'“' || ch == L'”' || ch == L'…' || ch == L'‐';
    };
    if (right == L' ' || right == L'\t') return false;
    return left == L'-' || left == L'‐' || !wordChar(left) || !wordChar(right);
}

// adSphere.js:34-38 looks one character ahead. Keep entire runs such as
// 「……！」 together, including when the visible text is still being typed.
template<class Cells>
inline std::vector<TextRow> wrapRows(const Cells& cells, double width, double used, int pitch, bool wrap) {
    std::vector<TextRow> rows;
    size_t start = 0;
    for (;;) {
        size_t end = start, lastBreak = start, lastSyllableBreak = start;
        double w = 0, atBreak = 0, atSyllable = 0;
        while (end < cells.size() && cells[end].ch != L"\n") {
            const double next = w + (end == start ? 0 : pitch) + cells[end].width;
            // A trailing space may cross the measure. Keep it with the
            // preceding word instead of moving that word or indenting the next.
            if (wrap && next + used >= width && cells[end].ch != L" " && cells[end].ch != L"\t") {
                if (lastBreak > start) { end = lastBreak; w = atBreak; break; }
                if (used > 0) { end = start; w = 0; break; }
                // Only split a Korean run after retrying it on an empty line.
                // Saving the measured width also keeps closing quotes on that line.
                if (lastSyllableBreak > start && next > width) {
                    end = lastSyllableBreak;
                    w = atSyllable;
                    break;
                }
                // An indivisible group wider than an empty row must still
                // make progress. Do not strand its closing punctuation.
            }
            w = next;
            ++end;
            if (end < cells.size() && legalBreak(cells[end - 1].ch.back(), cells[end].ch.front())) {
                lastBreak = end;
                atBreak = w;
            } else if (end < cells.size() && hangulSyllable(cells[end - 1].ch.back()) &&
                       hangulSyllable(cells[end].ch.front())) {
                lastSyllableBreak = end;
                atSyllable = w;
            }
        }
        rows.push_back({start, end, w});
        if (end == cells.size()) break;
        start = end + (cells[end].ch == L"\n" ? 1 : 0);
        used = 0;
    }
    return rows;
}

struct ButtonItem {
    std::string graphic; // lowercase imagelist key (3-state strip)
    std::string target;
    std::string exUrl;
    bool call = false;
    double x = 0.0, y = 0.0;
    double w = 423.0, h = 77.0;
};

struct MsgLayerState {
    bool visible = false;
    double x = 16.0, y = 16.0;
    int width = 608, height = 448;
    bool frameImage = false;
    std::string frameStorage;
    uint32_t bgColor = 0xFF000000u;
    double opacity = 0.5;
    double textOpacity = 1.0;
    int marginL = 8, marginT = 8, marginR = 8, marginB = 8;
    FontState defaultFont;
    FontState nowFont;
    StyleState defaultStyle;
    StyleState nowStyle;
    double curX = 8.0, curY = 8.0;
    bool dialogueFrame = false;
    bool anchored = false;
    std::wstring pendingHistory; // Revealed glyphs only. Back pages are private until presented.
    std::wstring numericRuby;

    std::wstring revealedHistory() const {
        return numericRuby.empty() ? pendingHistory : pendingHistory + L"（" + numericRuby + L"）";
    }

    void finishNumericRuby() {
        if (numericRuby.empty()) return;
        pendingHistory += L"（" + numericRuby + L"）";
        numericRuby.clear();
    }
    double zoom = 1.0, rotate = 0.0, afx = 0.0, afy = 0.0;
    int fittedLineHeight = 0;
    int fittedLineSpacing = -1;
    std::vector<DrawnSegment> segments;
    std::vector<ButtonItem> buttons;
    MoveAnim move;

    void clearTextAndButtons() {
        segments.clear();
        buttons.clear();
        curX = marginL;
        curY = marginT;
        anchored = false;
        fittedLineHeight = 0;
        fittedLineSpacing = -1;
        pendingHistory.clear();
        numericRuby.clear();
    }

    int lineHeight() const { return (std::max)(nowFont.size, nowStyle.lineSize); }
    int activeLineHeight() const { return fittedLineHeight > 0 ? fittedLineHeight : lineHeight(); }
    int activeLineSpacing() const { return fittedLineSpacing >= 0 ? fittedLineSpacing : nowStyle.lineSpacing; }
    void breakLine() {
        if (segments.empty()) anchored = true; // Explicit leading [r], e.g. final ED caption
        curX = marginL;
        curY += activeLineHeight() + activeLineSpacing();
    }
};

struct TransState {
    bool active = false;
    bool stopGame = false;
    bool canSkip = true;
    uint64_t generation = 0;
    std::string method = "crossfade"; // crossfade, blinddown, slidein
    double elapsedMs = 0.0;
    double durationMs = 0.0;
    bool singleLayer = false;
    std::string layerName;
    // Snapshotted "from" visual state for faithful rendering
    ImageLayerState fromBase;
    std::array<ImageLayerState, 8> fromImages;
    std::array<MsgLayerState, 3> fromMsgs;
};

struct QuakeState {
    bool active = false;
    bool stopGame = false;
    bool canSkip = true;
    double elapsedMs = 0.0;
    double durationMs = 0.0;
    int hmax = 10, vmax = 10;
    double curX = 0.0, curY = 0.0;
    std::vector<std::pair<double, double>> keyframes;
};

struct ScriptArg {
    std::string val;
    std::string type = "normal"; // normal, entity, var
    bool hasDefault = false;
    std::string defaultVal;
};

struct ScriptNode {
    std::string name; // lowercase
    std::unordered_map<std::string, ScriptArg> vars;
};

struct ImageDimsProvider {
    std::function<std::pair<int, int>(const std::string& storageKey)> getImageSize;
    std::function<double(const std::wstring& text, const FontState& font)> measureText;
};

// The original single-root package predates the manifest UI table.
inline const std::unordered_map<std::string, std::wstring>& legacyPlayerLabels() {
    static const std::unordered_map<std::string, std::wstring> labels = {
        {"prologue", L"───────────────　正篇前传　───────────────"},
        {"close", L"× 关闭"},
        {"back", L"← 返回"},
        {"story", L"剧情背景"},
        {"characters", L"角色介绍"},
        {"battle", L"战斗  "},
        {"cleared", L"★ 已通关  "},
        {"fast_forward", L"快进 >>"},
        {"auto", L"自动播放"},
        {"history", L"对话履历"},
        {"history_help", L"↑↓ 或滚轮翻阅　取消关闭"},
        {"pause", L"暂停菜单 — 第 %d 话"},
        {"resume", L"继续游戏"},
        {"auto_on", L"自动播放：开"},
        {"auto_off", L"自动播放：关"},
        {"open_history", L"查看对话履历"},
        {"hide_text", L"隐藏对话框"},
        {"skip_wait", L"跳过当前等待"},
        {"return_clock", L"返回十二宫时钟"},
        {"return_story", L"返回故事菜单"},
        {"controls", L"局内快捷：←自动播放　↑履历　按住→/Ctrl快进"},
        {"confirm_clock", L"退出本话并返回十二宫时钟？"},
        {"confirm_story", L"退出本话并返回故事菜单？"},
        {"ok", L"确定"},
        {"cancel", L"取消"},
    };
    return labels;
}

class ScriptVM {
public:
    static constexpr int VirtualW = 800;
    static constexpr int VirtualH = 600;
    static constexpr int NumImages = 8;
    static constexpr int NumMsgs = 3;
    static constexpr size_t MaxStackDepth = 128;
    static constexpr int MaxQuakeMs = 60000;
    enum class Fault { None, ParserDepth, StackDepth, ExecutionBudget };
    Fault fault() const { return fault_; }

    struct YokokuCue {
        unsigned tMs = 0;
        std::wstring text;
    };

    void setLocale(const std::string& code) {
        japanese_ = code == "jpn";
        western_ = code == "eng" || code == "rus";
        korean_ = code == "kor";
        ++visualRev_;
    }
    void setProviders(ImageDimsProvider prov) { prov_ = std::move(prov); }
    void setAudio(AudioMixer* audio, std::filesystem::path soundDir) {
        audio_ = audio;
        soundDir_ = std::move(soundDir);
    }
    void setEmbDisplayMap(std::unordered_map<std::string, std::string> map) {
        embDisplayMap_ = std::move(map);
    }
    void setYokokuSubtitles(std::unordered_map<std::string, std::vector<YokokuCue>> map) {
        // A later row supersedes all earlier rows with an equal or later start time.
        for (auto& [key, cues] : map) {
            size_t count = 0;
            for (auto& cue : cues) {
                while (count && cues[count - 1].tMs >= cue.tMs) --count;
                if (&cues[count] != &cue) cues[count] = std::move(cue);
                ++count;
            }
            cues.resize(count);
        }
        yokokuSubs_ = std::move(map);
    }

    bool loadChapter(const std::filesystem::path& chapterJsonPath, int chapterId) {
        std::ifstream in(chapterJsonPath, std::ios::binary);
        return loadChapter(in, chapterId);
    }

    bool loadChapter(std::istream& in, int chapterId) try {
        reset();
        if (!in) return false;
        nlohmann::json root = nlohmann::json::parse(in, nullptr, false);
        if (root.is_discarded() || !root.is_object()) return false;
        struct ResetOnFail {
            ScriptVM* vm;
            ~ResetOnFail() { if (vm && !vm->loaded_) vm->reset(); }
        } resetGuard{this};

        // Preserve diagnostics when the player returns to the clock after a chapter.
        // Start new counters only when loading the next script.
        evalErrors_ = executedSteps_ = 0;
        lastEvalError_.clear();
        chapterId_ = chapterId;

        if (auto it = root.find("imagelist"); it != root.end() && it->is_object()) {
            for (auto entry = it->begin(); entry != it->end(); ++entry) {
                if (entry.value().is_string()) {
                    imagelist_[toLowerAscii(entry.key())] = entry.value().get<std::string>();
                }
            }
        }
        if (auto it = root.find("soundlist"); it != root.end() && it->is_object()) {
            for (auto entry = it->begin(); entry != it->end(); ++entry) {
                if (entry.value().is_string()) {
                    soundlist_[toLowerAscii(entry.key())] = entry.value().get<std::string>();
                }
            }
        }
        {
            const nlohmann::json defaults = nlohmann::json::object();
            const auto mkfIt = root.find("mkf");
            const auto& m = (mkfIt != root.end() && mkfIt->is_object()) ? *mkfIt : defaults;
            auto numOf = [&](const char* k, int def) {
                const auto it = m.find(k);
                if (it == m.end()) return def;
                if (it->is_number() || it->is_string())
                    return static_cast<int>(scriptNumber(it->is_string() ? it->get<std::string>() : it->dump(), def));
                return def;
            };
            posXLeft_ = numOf("scPositionX_left", 160);
            posXLeftCenter_ = numOf("scPositionX_left_center", 240);
            posXCenter_ = numOf("scPositionX_center", 320);
            posXRightCenter_ = numOf("scPositionX_right_center", 400);
            posXRight_ = numOf("scPositionX_right", 480);
            glyphLine_ = toLowerAscii(m.value("messageLayerDefaultGlyphLine", std::string("linebreak")));
            glyphPage_ = toLowerAscii(m.value("messageLayerDefaultGlyphPage", std::string("pagebreak")));
            glyphFix_ = m.value("messageLayerDefaultGlyphFixed", std::string("false")) == "true";
            glyphX_ = numOf("messageLayerDefaultGlyphX", 0);
            glyphY_ = numOf("messageLayerDefaultGlyphY", 0);
        }

        const auto scriptIt = root.find("script");
        if (scriptIt == root.end() || !scriptIt->is_array() || scriptIt->empty()) return false;
        const auto& arr = *scriptIt;
        script_.reserve(arr.size());
        std::vector<size_t> openIfs;
        for (size_t i = 0; i < arr.size(); ++i) {
            const auto& item = arr[i];
            ScriptNode node;
            node.name = toLowerAscii(item.value("name", std::string()));
            if (auto vit = item.find("vars"); vit != item.end() && vit->is_object()) {
                for (auto it = vit->begin(); it != vit->end(); ++it) {
                    const std::string key = toLowerAscii(it.key());
                    ScriptArg arg;
                    if (it.value().is_object()) {
                        const auto& vo = it.value();
                        if (auto valIt = vo.find("val"); valIt != vo.end()) {
                            if (valIt->is_string()) arg.val = valIt->get<std::string>();
                            else if (valIt->is_number()) arg.val = valIt->dump();
                            else if (valIt->is_boolean()) arg.val = valIt->get<bool>() ? "true" : "false";
                        }
                        if (auto typeIt = vo.find("type"); typeIt != vo.end() && typeIt->is_string())
                            arg.type = typeIt->get<std::string>();
                        if (auto defIt = vo.find("default"); defIt != vo.end() && !defIt->is_boolean()) {
                            arg.hasDefault = true;
                            arg.defaultVal = defIt->is_string() ? defIt->get<std::string>() : defIt->dump();
                        }
                    } else if (it.value().is_string()) {
                        arg.val = it.value().get<std::string>();
                    }
                    node.vars[key] = std::move(arg);
                }
            }
            // Index nested branches once. Expressions still run in the current JS environment.
            if (node.name == "if") {
                if (openIfs.size() >= MaxStackDepth) return false;
                openIfs.push_back(i);
                branches_[i].push_back({i, i});
            } else if (!openIfs.empty() && (node.name == "elsif" || node.name == "else" || node.name == "endif")) {
                auto& group = branches_.at(openIfs.back());
                group.back().end = i;
                if (node.name == "endif") openIfs.pop_back();
                else group.push_back({i, i});
            } else if (node.name == "label") {
                auto it = node.vars.find("name");
                if (it != node.vars.end()) {
                    // adSphere's jumpLabel and jumpButtonLabel both scan from the start.
                    labels_.emplace(toLowerAscii(it->second.val), i);
                }
            }
            script_.push_back(std::move(node));
        }
        if (!openIfs.empty()) return false;
        if (auto it = root.find("speech_breaks"); it != root.end())
            for (const auto& name : *it) speechBreaks_.insert(name.get<std::string>());
        // Old packages have one whole string per unit. New ones also identify
        // fragments that belong AFTER an intervening wait, move or macro call.
        // Keep all script indices intact, including labels and macro returns.
        if (auto cuesIt = root.find("text_cues"); cuesIt != root.end()) {
            if (!cuesIt->is_array()) return false;
            for (const auto& cue : *cuesIt) {
                const auto validIndex = [](const nlohmann::json& value) {
                    return value.is_number_unsigned() && value.get<uint64_t>() <= SIZE_MAX;
                };
                if (!validIndex(cue.at("pc"))) return false;
                const size_t pc = cue.at("pc").get<size_t>();
                if (pc >= script_.size() || script_[pc].name != "text") return false;
                auto textIt = script_[pc].vars.find("text");
                if (textIt == script_[pc].vars.end()) return false;
                auto& text = textIt->second.val;
                if (cue.at("append_r").get<bool>()) text += '\n';
                size_t prior = pc;
                const auto& cuts = cue.at("cuts");
                if (!cuts.is_array()) return false;
                for (const auto& cut : cuts) {
                    if (!cut.is_array() || cut.size()!=2 || !validIndex(cut[0]) || !validIndex(cut[1])) return false;
                    const size_t before = cut.at(0).get<size_t>();
                    if (before <= prior || before >= script_.size()) return false;
                    prior = before;
                }
                for (auto it = cuts.rbegin(); it != cuts.rend(); ++it) {
                    const size_t at = it->at(1).get<size_t>();
                    if (at > text.size() || (at < text.size() && (text[at] & 0xC0) == 0x80)) return false;
                    if (!textBefore_.emplace(it->at(0).get<size_t>(), text.substr(at)).second) return false;
                    text.resize(at);
                }
            }
        }

        // Initialize default layers matching mkf
        baseFore_.visible = baseBack_.visible = true;
        baseFore_.hasFill = baseBack_.hasFill = true;
        baseFore_.fillColor = baseBack_.fillColor = 0xFF333333u;
        for (int i = 0; i < NumMsgs; ++i) {
            msgFore_[i].visible = (i == 0);
            msgBack_[i].visible = false;
        }
        curMsgIdx_ = 0;
        curMsgBack_ = false;
        loaded_ = true;
        ++visualRev_;
        return true;
    } catch (const nlohmann::json::exception&) {
        return false;
    }

    void reset() {
        loaded_ = false;
        chapterId_ = 0;
        finished_ = false;
        fault_ = Fault::None;
        exhausted_ = 0;
        pc_ = 0;
        sStop_ = false;
        clickWait_ = ClickWait::None;
        waitGlyphMs_ = 0;
        consumedInput_ = false;
        textBefore_.clear();
        speechBreaks_.clear();
        prefixDone_ = false;
        clickSkip_ = true;
        nowait_ = false;
        msgSpeedMs_ = 10;
        waitActive_ = false;
        waitElapsedMs_ = 0.0;
        waitDurationMs_ = 0.0;
        waitCanSkip_ = true;
        audioWait_ = AudioWait::None;
        waitSeBuf_ = 0;
        audioWaitCanSkip_ = false;
        typingActive_ = false;
        typingQueue_.clear();
        autoWaitMs_ = 0.0;
        autoPlayUnits_ = 0.0;
        unpausedDialogue_ = false;
        typingAccumMs_ = 0.0;
        posXLeft_ = 160;
        posXLeftCenter_ = 240;
        posXCenter_ = 320;
        posXRightCenter_ = 400;
        posXRight_ = 480;
        glyphLine_ = "linebreak";
        glyphPage_ = "pagebreak";
        glyphFix_ = false;
        glyphX_ = 0;
        glyphY_ = 0;
        macroReading_.clear();
        macros_.clear();
        macroStack_.clear();
        callStack_.clear();
        ifStack_.clear();
        env_ = JsEnv{};
        script_.clear();
        branches_.clear();
        labels_.clear();
        imagelist_.clear();
        soundlist_.clear();
        baseFore_ = ImageLayerState{};
        baseBack_ = ImageLayerState{};
        imgFore_ = {};
        imgBack_ = {};
        msgFore_ = {};
        msgBack_ = {};
        baseSyncedFromFore_ = false;
        imgSyncedFromFore_.fill(false);
        msgSyncedFromFore_.fill(false);
        curMsgIdx_ = 0;
        curMsgBack_ = false;
        trans_ = TransState{};
        quake_ = QuakeState{};
        selectedButton_ = 0;
        historyOutput_ = true;
        history_.clear();
        activeYokokuKey_.clear();
        activeYokokuAudioStarted_ = false;
        activeYokokuElapsedMs_ = 0.0;
        rng_.seed(20130401u);
        ++visualRev_;
    }

    // Main simulation step (called every frame at dtMs, e.g. 16.67ms)
    void update(double dtMs, bool autoPlay = false, bool fastForward = false) {
        if (!loaded_ || fault_ != Fault::None || finished_ || !std::isfinite(dtMs) || dtMs < 0.0) return;
        // A manual input can run commands immediately up to the next blocker.
        // That blocker did not exist for the preceding frame's elapsed time.
        if (consumedInput_) {
            consumedInput_ = false;
            autoPlay = fastForward = false;
            dtMs = 0.0;
        }
        const bool skip = fastForward && clickSkip_;
        if (isWaitingClick()) waitGlyphMs_ = std::fmod(waitGlyphMs_ + dtMs, 1200.0);
        const double effDt = skip ? dtMs * 6.0 : dtMs;
        if (!activeYokokuKey_.empty()) activeYokokuElapsedMs_ += dtMs;

        // 1. Update animations
        forEachLayer([&](auto& layer) {
            // In particular the credit fades run alongside unskippable waits.
            const bool realtime = (waitActive_ && !(waitCanSkip_ && clickSkip_)) ||
                                  (layer.move.stopGame && !layer.move.canSkip);
            updateMove(layer, realtime ? dtMs : effDt);
        });
        if (trans_.active) {
            const double step = trans_.canSkip ? effDt : dtMs;
            trans_.elapsedMs += step;
            if (step > 0.0) ++visualRev_;
            if (trans_.elapsedMs >= trans_.durationMs) {
                finishTrans();
            }
        }
        if (quake_.active) {
            const double step = quake_.canSkip ? effDt : dtMs;
            quake_.elapsedMs += step;
            if (step > 0.0) ++visualRev_;
            if (quake_.elapsedMs >= quake_.durationMs || quake_.keyframes.size() < 2) {
                quake_.active = false;
                quake_.curX = quake_.curY = 0.0;
                quake_.stopGame = false;
                ++visualRev_;
            } else {
                // Uniform 50 ms keyframes, except for a possibly shorter final interval.
                const size_t seg = (std::min)(static_cast<size_t>(quake_.elapsedMs / 50.0),
                                              quake_.keyframes.size() - 2);
                const double t0 = seg * 50.0;
                const double t1 = (std::min)(t0 + 50.0, quake_.durationMs);
                const double frac = (quake_.elapsedMs - t0) / (t1 - t0);
                const auto& from = quake_.keyframes[seg];
                const auto& to = quake_.keyframes[seg + 1];
                quake_.curX = from.first + (to.first - from.first) * frac;
                quake_.curY = from.second + (to.second - from.second) * frac;
            }
        }

        // 2. Typewriter reveal
        if (typingActive_) {
            if (skip || nowait_ || msgSpeedMs_ < 4) {
                flushTyping();
            } else {
                typingAccumMs_ += effDt;
                while (typingActive_ && typingAccumMs_ >= static_cast<double>(msgSpeedMs_)) {
                    typingAccumMs_ -= static_cast<double>(msgSpeedMs_);
                    emitOneTypedGlyph();
                }
            }
        }

        // 3. Timed waits (respect canskip=0 in real time even when Ctrl fast-forward is held!)
        if (waitActive_) {
            waitElapsedMs_ += ((waitCanSkip_ && clickSkip_) ? effDt : dtMs);
            if (waitElapsedMs_ >= waitDurationMs_) {
                waitActive_ = false;
            }
        }
        if (audioWait_ != AudioWait::None && !audioPending()) audioWait_ = AudioWait::None;

        // 4. Auto-play or fast-forward click handling
        if (skip) {
            autoWaitMs_ = 0.0;
            if (isWaitingClick() && !hasButtons()) {
                releaseClick();
            } else if (waitActive_ && waitCanSkip_ && clickSkip_) {
                waitActive_ = false;
            } else if (trans_.active && trans_.stopGame && trans_.canSkip) {
                finishTrans();
            }
        } else if (autoPlay && isWaitingClick() && !hasButtons()) {
            autoWaitMs_ += dtMs;
            if (autoWaitMs_ >= autoPlayDelayMs()) {
                autoWaitMs_ = 0.0;
                releaseClick();
            }
        } else {
            autoWaitMs_ = 0.0;
        }

        // 5. Run script commands until blocked
        runUntilBlocked();
    }

    // Confirm / Left-click action
    bool onConfirm() {
        if (!loaded_ || fault_ != Fault::None || finished_) return false;
        autoWaitMs_ = 0.0;
        consumedInput_ = true;

        // If buttons are active at [s], trigger currently selected button!
        auto* btns = activeButtons();
        if (btns && !btns->empty()) {
            const size_t idx = (std::min)(selectedButton_, btns->size() - 1);
            if (!activateButton(*btns, idx)) {
                consumedInput_ = false;
                return false;
            }
            return true;
        }

        // If typewriter is still revealing text, finish current line immediately
        if (typingActive_) {
            if (clickSkip_) { flushTyping(); runUntilBlocked(); }
            else consumedInput_ = false;
            return true;
        }

        // Skip skippable blocking transition/move/quake/wait
        if (trans_.active && trans_.stopGame) {
            if (trans_.canSkip && clickSkip_) { finishTrans(); runUntilBlocked(); }
            else consumedInput_ = false;
            return true;
        }
        if (anyBlockingMove()) {
            if (skipBlockingMoves()) runUntilBlocked();
            else consumedInput_ = false;
            return true;
        }
        if (quake_.active && quake_.stopGame) {
            if (quake_.canSkip && clickSkip_) {
                quake_.active = false;
                quake_.curX = quake_.curY = 0;
                quake_.stopGame = false;
                ++visualRev_;
                runUntilBlocked();
            } else consumedInput_ = false;
            return true;
        }
        if (waitActive_) {
            if (waitCanSkip_ && clickSkip_) {
                waitActive_ = false;
                runUntilBlocked();
            } else consumedInput_ = false;
            return true;
        }
        if (audioWait_ != AudioWait::None) {
            if (audioWaitCanSkip_ && clickSkip_) {
                skipAudioWait();
                runUntilBlocked();
            } else consumedInput_ = false;
            return true;
        }
        if (isWaitingClick()) {
            releaseClick();
            runUntilBlocked();
            return true;
        }
        consumedInput_ = false;
        return false;
    }

    bool canSkipWait() const {
        if (!clickSkip_) return false;
        if (waitActive_) return waitCanSkip_;
        if (trans_.active && trans_.stopGame) return trans_.canSkip;
        if (quake_.active && quake_.stopGame) return quake_.canSkip;
        if (audioWait_ != AudioWait::None) return audioWaitCanSkip_;
        // A single unskippable layer vetoes the whole group.
        bool hasSkippable = false;
        const bool hasUnskippable = anyLayer([&](const auto& layer) {
            const auto& move = layer.move;
            if (!move.active || !move.stopGame) return false;
            if (!move.canSkip) return true;
            hasSkippable = true;
            return false;
        });
        return !hasUnskippable && (hasSkippable || typingActive_);
    }

    // Only skip the current blocker. Never finish concurrent background effects
    // or let a menu action double as a dialogue click / battle selection.
    void forceSkipWait() {
        if (canSkipWait() && !hasButtons() && !isWaitingClick()) onConfirm();
    }

    bool onMoveSelection(int delta) {
        auto* btns = activeButtons();
        if (!btns || btns->empty()) return false;
        const int n = static_cast<int>(btns->size());
        int next = (static_cast<int>(selectedButton_) + delta) % n;
        if (next < 0) next += n;
        if (selectedButton_ != static_cast<size_t>(next)) {
            selectedButton_ = static_cast<size_t>(next);
            ++visualRev_;
        }
        return true;
    }

    bool onMouseMove(double vx, double vy) {
        const int layer = activeButtonLayer();
        if (layer < 0) return false;
        const auto& m = msgFore_[layer];
        const double lx = vx - m.x;
        const double ly = vy - m.y;
        for (size_t k = 0; k < m.buttons.size(); ++k) {
            const auto& b = m.buttons[k];
            if (lx >= b.x && lx <= b.x + b.w && ly >= b.y && ly <= b.y + b.h) {
                if (selectedButton_ != k) {
                    selectedButton_ = k;
                    ++visualRev_;
                }
                return true;
            }
        }
        return false;
    }

    bool onMouseClick(double vx, double vy) {
        if (!sStop_) return onConfirm();
        // A click on empty space must not select the highlighted command.
        return onMouseMove(vx, vy) && clickButton(selectedButton_);
    }

    bool clickButton(size_t idx) {
        // [trans] copies the next page before [wt] finishes. Only [s] arms its buttons.
        auto* buttons = activeButtons();
        return buttons && activateButton(*buttons, idx);
    }

    // Accessors for Renderer & Offline Verifier
    bool finished() const { return finished_; }
    int chapterId() const { return chapterId_; }
    size_t pc() const { return pc_; }
    bool isWaitingClick() const { return clickWait_ != ClickWait::None && !typingActive_; }
    void resetAutoTimer() { autoWaitMs_ = 0; }
    double autoPlayDelayMs() const {
        if (autoPlayUnits_ <= 0.0) return 2400.0;
        return (std::clamp)(1500.0 + autoPlayUnits_ * 95.0, 1800.0, 7000.0);
    }
    bool isPageWait() const { return clickWait_ == ClickWait::Page; }
    bool showWaitGlyph() const { return isWaitingClick() && clickWait_ != ClickWait::Silent && !curMsgBack_; }
    unsigned waitGlyphMs() const { return static_cast<unsigned>(waitGlyphMs_); }
    std::pair<double, double> waitGlyphPosition(int height, int width = 0) const {
        if (glyphFix_) return {glyphX_, glyphY_};
        const auto& m = msgFore_[curMsgIdx_];
        double gx = m.x + m.curX;
        double gy = m.y + m.curY + m.activeLineHeight() + m.activeLineSpacing() - height;
        if (!m.anchored && !m.segments.empty() && m.curX == m.marginL &&
            m.segments.back().y < m.curY + m.activeLineSpacing()) {
            const auto& last = m.segments.back();
            gx = m.x + last.x + last.width + m.nowStyle.pitch;
            gy = m.y + last.y + m.activeLineHeight() - height;
        }
        if (width > 0 && m.dialogueFrame && !m.anchored) {
            const double maxX = m.x + m.width - m.marginR - width;
            if (gx > maxX) gx = (std::max)(static_cast<double>(m.x + m.marginL), maxX);
        }
        return {gx, gy};
    }
    bool isStoppedAtButtons() const { return hasButtons(); }
    size_t selectedButton() const { return selectedButton_; }
    const std::string& glyphLine() const { return glyphLine_; }
    const std::string& glyphPage() const { return glyphPage_; }
    bool glyphFixed() const { return glyphFix_; }
    int currentMsgLayer() const { return curMsgIdx_; }
    bool currentMsgBack() const { return curMsgBack_; }

    const ImageLayerState& baseFore() const { return baseFore_; }
    const std::array<ImageLayerState, NumImages>& imgFore() const { return imgFore_; }
    const std::array<MsgLayerState, NumMsgs>& msgFore() const { return msgFore_; }
    const TransState& trans() const { return trans_; }
    const QuakeState& quake() const { return quake_; }
    const std::vector<std::wstring>& history() const { return history_; }
    std::vector<std::wstring> historySnapshot() const {
        auto snapshot = history_;
        for (const auto& m : msgFore_) {
            if (m.visible && m.textOpacity > 0 && !m.pendingHistory.empty())
                snapshot.push_back(m.revealedHistory());
        }
        return snapshot;
    }
    const JsEnv& env() const { return env_; }
    const std::unordered_map<std::string, std::string>& imagelist() const { return imagelist_; }

    std::vector<ButtonItem>* activeButtons() {
        const int layer = activeButtonLayer();
        return layer < 0 ? nullptr : &msgFore_[layer].buttons;
    }
    bool hasButtons() const { return activeButtonLayer() >= 0; }

    std::wstring currentYokokuSubtitle() const {
        if (finished_ || activeYokokuKey_.empty()) return {};
        auto it = yokokuSubs_.find(activeYokokuKey_);
        if (it == yokokuSubs_.end()) return {};
        unsigned ms = 0;
        if (audio_ && activeYokokuAudioStarted_) {
            if (!audio_->bgmPositionMsIfKey(activeYokokuKey_, ms)) return {};
        } else {
            if (activeYokokuElapsedMs_ >= 20000.0) return {};
            ms = static_cast<unsigned>(activeYokokuElapsedMs_);
        }
        const auto& cues = it->second;
        const auto next = std::upper_bound(cues.begin(), cues.end(), ms,
            [](unsigned time, const YokokuCue& cue) { return time < cue.tMs; });
        return next == cues.begin() ? std::wstring{} : (next - 1)->text;
    }

    std::string resolveImageFile(const std::string& key) const {
        auto it = imagelist_.find(toLowerAscii(key));
        return it != imagelist_.end() ? it->second : std::string();
    }

    // Diagnostic stats for offline tests
    size_t evalErrorCount() const { return evalErrors_; }
    const std::string& lastEvalError() const { return lastEvalError_; }
    size_t executedSteps() const { return executedSteps_; }
    uint64_t visualRevision() const { return visualRev_; }
#ifdef HEROINE12_VM_AUDIT
    // Only the offline verifier observes dispatch after guards and before execution.
    std::function<void(size_t, const ScriptNode&)> onDispatch;
    std::function<void(const MsgLayerState&, bool)> onTextLayout;
    std::function<void(size_t, const ScriptNode&, const std::unordered_map<std::string, std::string>&)> onArgs;
#endif

private:
    bool activateButton(std::vector<ButtonItem>& buttons, size_t idx) {
        if (idx >= buttons.size()) return false;
        const ButtonItem chosen = buttons[idx];
        if (chosen.exUrl.empty() &&
            (chosen.target.empty() || !labels_.count(toLowerAscii(chosen.target)))) {
            return false;
        }
        consumedInput_ = true;
        autoWaitMs_ = 0.0;
        autoPlayUnits_ = 0.0;
        buttons.clear();
        selectedButton_ = 0;
        ++visualRev_;
        if (!chosen.exUrl.empty()) {
            finished_ = true;
            return true;
        }
        const size_t retPc = pc_;
        if (chosen.call && callStack_.size() >= MaxStackDepth) {
            fault_ = Fault::StackDepth;
            return false;
        }
        if (jumpLabel(chosen.target)) {
            if (chosen.call) callStack_.push_back({retPc, ifStack_.size()});
            else unwindIfToCurrentCall();
            sStop_ = false;
            clickWait_ = ClickWait::None;
            runUntilBlocked();
            return true;
        }
        return false;
    }

    int activeButtonLayer() const {
        if (sStop_ && !finished_ && fault_ == Fault::None) {
            for (int i = NumMsgs - 1; i >= 0; --i)
                if (msgFore_[i].visible && !msgFore_[i].buttons.empty()) return i;
        }
        return -1;
    }

    enum class ClickWait { None, Line, Page, LineBreak, Silent };
    enum class AudioWait { None, Se, Bgm, SeFade, BgmFade };
    struct MacroDef {
        size_t start = 0;
        size_t end = 0;
    };
    struct MacroFrame {
        std::string name;
        size_t returnPc = 0;
        JsVal prevMp;
    };
    struct CallFrame {
        size_t returnPc = 0;
        size_t ifDepth = 0;
    };
    struct IfFrame {
        size_t endLine = 0;
        size_t jumpTo = 0;
    };

    bool isBlocked() const {
        return fault_ != Fault::None || finished_ || typingActive_ || waitActive_ ||
               audioWait_ != AudioWait::None || (trans_.active && trans_.stopGame) ||
               (quake_.active && quake_.stopGame) || sStop_ || isWaitingClick() || anyBlockingMove();
    }

    void runUntilBlocked() try {
        constexpr int MaxOpsPerFrame = 8000;
        int ops = 0;
        while (!isBlocked()) {
            if (pc_ >= script_.size()) { finished_ = true; ++visualRev_; break; }
            if (ops >= MaxOpsPerFrame) {
                if (++exhausted_ >= 4) fault_ = Fault::ExecutionBudget;
                return;
            }
            ++ops;
            ++executedSteps_;
            ++visualRev_;
            stepOne();
        }
        exhausted_ = 0; // A real wait or the end of the chapter breaks the streak.
    } catch (Fault reason) {
        fault_ = reason;
    }

    JsVal evalJs(const std::string& expr) {
        if (expr.empty()) return JsVal::undef();
        bool ok = true;
        JsParser p(expr, env_);
        JsVal v = p.evalProgram(&ok);
        if (!ok) {
            ++evalErrors_;
            lastEvalError_ = p.errorMessage();
            if (p.tooDeep()) throw Fault::ParserDepth;
        }
        return v;
    }

    std::unordered_map<std::string, std::string> resolveArgs(const ScriptNode& node) {
        std::unordered_map<std::string, std::string> out;
        // Splat '*' from current mp first
        if (node.vars.count("*") && env_.mp.type == JsVal::Type::Object && env_.mp.obj) {
            for (const auto& kv : *env_.mp.obj) {
                out[toLowerAscii(kv.first)] = kv.second.toString();
            }
        }
        for (const auto& kv : node.vars) {
            if (kv.first == "*") continue;
            const ScriptArg& a = kv.second;
            if (a.type == "entity") {
                out[kv.first] = evalJs(a.val).toString();
            } else if (a.type == "var") {
                if (env_.mp.type == JsVal::Type::Object && env_.mp.obj) {
                    auto it = env_.mp.obj->find(a.val);
                    if (it == env_.mp.obj->end()) it = env_.mp.obj->find(toLowerAscii(a.val));
                    if (it != env_.mp.obj->end() && !it->second.isUndef()) {
                        out[kv.first] = it->second.toString();
                    } else if (a.hasDefault) {
                        out[kv.first] = a.defaultVal;
                    }
                } else if (a.hasDefault) {
                    out[kv.first] = a.defaultVal;
                }
            } else {
                out[kv.first] = a.val;
            }
        }
        return out;
    }

    std::optional<std::string> resolveSingleArg(const ScriptNode& node, const char* key) {
        const std::string k = toLowerAscii(key);
        if (auto it = node.vars.find(k); it != node.vars.end()) {
            const ScriptArg& a = it->second;
            if (a.type == "entity") return evalJs(a.val).toString();
            if (a.type == "var") {
                if (env_.mp.type == JsVal::Type::Object && env_.mp.obj) {
                    auto mpIt = env_.mp.obj->find(a.val);
                    if (mpIt == env_.mp.obj->end()) mpIt = env_.mp.obj->find(toLowerAscii(a.val));
                    if (mpIt != env_.mp.obj->end() && !mpIt->second.isUndef()) {
                        return mpIt->second.toString();
                    }
                }
                if (a.hasDefault) return a.defaultVal;
            } else {
                return a.val;
            }
        }
        if (node.vars.count("*") && env_.mp.type == JsVal::Type::Object && env_.mp.obj) {
            if (auto mpIt = env_.mp.obj->find(k); mpIt != env_.mp.obj->end()) {
                return mpIt->second.toString();
            }
            for (const auto& kv : *env_.mp.obj) {
                if (toLowerAscii(kv.first) == k) return kv.second.toString();
            }
        }
        return std::nullopt;
    }

    void unwindIfStack(size_t depth) {
        if (ifStack_.size() > depth) ifStack_.resize(depth);
    }

    void unwindIfToCurrentCall() {
        unwindIfStack(callStack_.empty() ? 0 : callStack_.back().ifDepth);
    }

    void enterClickWait(ClickWait kind) {
        clickWait_ = kind;
        waitGlyphMs_ = 0;
        autoWaitMs_ = 0.0;
        unpausedDialogue_ = false;
        if (!curMsgBack_) flushHistoryLine(curMsg());
    }

    static bool parseBool(const std::string& s, bool def = false) {
        if (s.empty()) return def;
        const std::string l = toLowerAscii(s);
        if (l == "false" || l == "0") return false;
        return true;
    }

    static uint32_t parseHexColor(const std::string& s, uint32_t def) {
        if (s.size() >= 8 && (s[0] == '0') && (s[1] == 'x' || s[1] == 'X')) {
            return 0xFF000000u | static_cast<uint32_t>(std::strtoul(s.c_str() + 2, nullptr, 16));
        }
        if (s.size() >= 7 && s[0] == '#') {
            return 0xFF000000u | static_cast<uint32_t>(std::strtoul(s.c_str() + 1, nullptr, 16));
        }
        return def;
    }

    static int layerIndex(const std::string& name, size_t start) {
        int index = -1;
        const auto end = name.data() + name.size();
        const auto parsed = std::from_chars(name.data() + start, end, index);
        return parsed.ec == std::errc{} && parsed.ptr == end ? index : -1;
    }

    static int parseMsgLayerIndex(const std::string& s, int currentIdx) {
        const std::string l = toLowerAscii(s);
        if (l == "message") return currentIdx;
        if (l.rfind("message", 0) == 0 && l.size() > 7) {
            const int idx = layerIndex(l, 7);
            if (idx >= 0 && idx < NumMsgs) return idx;
        }
        return -1;
    }

    static std::string makeTarget(const std::unordered_map<std::string, std::string>& args) {
        const auto storage = args.find("storage"), destination = args.find("target");
        const bool hasSto = storage != args.end() && !storage->second.empty();
        const bool hasTgt = destination != args.end() && !destination->second.empty();
        if (!hasSto && !hasTgt) return {};
        std::string file, target;
        const auto source = hasSto ? storage : args.find("_file");
        if (source != args.end()) file = source->second;
        if (hasTgt) {
            target = destination->second;
            if (target[0] == '*') target.erase(target.begin());
        }
        return "__" + file + "__" + target;
    }

    bool jumpLabel(const std::string& target) {
        if (target.empty()) return false;
        auto it = labels_.find(toLowerAscii(target));
        if (it == labels_.end()) return false;
        pc_ = it->second;
        sStop_ = false;
        return true;
    }

    void stepOne() {
        const ScriptNode& node = script_[pc_];
        const std::string& nm = node.name;

        // Reading macro definition body
        if (!macroReading_.empty() && nm != "endmacro" && nm != "macro") {
            ++pc_;
            return;
        }

        if (macroReading_.empty() && !prefixDone_) {
            auto prefix = textBefore_.find(pc_);
            if (prefix != textBefore_.end() && !prefix->second.empty()) {
                prefixDone_ = true;
                queueDisplayText(prefix->second);
                return;
            }
        }

        // Convert auto-advancing dialogue transitions ([face nopg=1], [uface nopg=1],
        // [hidemsg], [er], etc.) into normal manual click waits so the player reads
        // every speaker's line at their own pace (AUTO mode still uses autoPlayDelayMs()).
        if (macroReading_.empty() && unpausedDialogue_) {
            const bool inMacroBody = !macroStack_.empty() && [&]() {
                const auto it = macros_.find(macroStack_.back().name);
                return it != macros_.end() && pc_ >= it->second.start && pc_ <= it->second.end;
            }();
            if (!inMacroBody) {
                const auto& m = curMsg();
                const bool onScreen = !curMsgBack_ && m.visible && m.dialogueFrame &&
                                      m.opacity > 0.0 && m.textOpacity > 0.0 &&
                                      m.x < VirtualW && m.x + m.width > 0.0 &&
                                      m.y < VirtualH && m.y + m.height > 0.0;
                auto isAutoSwitchAt = [&](size_t idx) -> bool {
                    if (idx >= script_.size()) return false;
                    const auto& nd = script_[idx];
                    const std::string& n = nd.name;
                    if (n == "hidemsg" || n == "er" || n == "cm" || n == "ct" ||
                        n == "resetfg" || n == "white" || n == "black" ||
                        n == "bg" || n == "callbattle") return true;
                    if (n == "face" || n == "uface" || n == "ending") {
                        const auto nopg = resolveSingleArg(nd, "nopg");
                        return nopg && parseBool(*nopg);
                    }
                    return false;
                };
                auto condPasses = [&](const ScriptNode& nd) -> bool {
                    auto condIt = nd.vars.find("o2_cond");
                    return condIt == nd.vars.end() || evalJs(condIt->second.val).toBool();
                };
                if (!onScreen) {
                    if (isAutoSwitchAt(pc_)) unpausedDialogue_ = false;
                } else if (isAutoSwitchAt(pc_) && condPasses(node)) {
                    enterClickWait(ClickWait::Page);
                    return;
                } else if (nm == "wait" && condPasses(node) && !quake_.active && !trans_.active) {
                    const auto cs = resolveSingleArg(node, "canskip");
                    const bool canSkip = clickSkip_ && (!cs || parseBool(*cs, true));
                    if (canSkip) {
                        size_t probe = pc_ + 1;
                        while (probe < script_.size() &&
                               (script_[probe].name == "label" || script_[probe].name == "backlay"))
                            ++probe;
                        if (isAutoSwitchAt(probe) && condPasses(script_[probe])) {
                            prefixDone_ = false;
                            ++pc_;
                            enterClickWait(ClickWait::Page);
                            return;
                        }
                    }
                }
            }
        }
        prefixDone_ = false;

        // Exiting active if-branch
        if (!ifStack_.empty() && ifStack_.back().endLine == pc_) {
            pc_ = ifStack_.back().jumpTo + 1;
            ifStack_.pop_back();
            return;
        }

        // Macro call dispatch (unless macro calls built-in of same name)
        auto mit = macros_.find(nm);
        if (mit != macros_.end() && (macroStack_.empty() || macroStack_.back().name != nm)) {
            auto condIt = node.vars.find("o2_cond");
            if (condIt == node.vars.end() || evalJs(condIt->second.val).toBool()) {
#ifdef HEROINE12_VM_AUDIT
                if (onDispatch) onDispatch(pc_, node);
#endif
                auto resolved = resolveArgs(node);
                JsVal newMp = JsVal::makeObj();
                for (const auto& kv : resolved) {
                    if (kv.first == "o2_cond") continue;
                    (*newMp.obj)[kv.first] = JsVal::makeStr(kv.second);
                }
                if (macroStack_.size() >= MaxStackDepth) throw Fault::StackDepth;
                macroStack_.push_back({nm, pc_, std::move(env_.mp)});
                env_.mp = std::move(newMp);
                pc_ = mit->second.start + 1;
                return;
            }
            ++pc_;
            return;
        }

        // Check o2_cond on built-in tags (except macro/endmacro/if/else/elsif/endif)
        if (nm != "macro" && nm != "endmacro" && nm != "if" && nm != "else" && nm != "elsif" && nm != "endif") {
            auto condIt = node.vars.find("o2_cond");
            if (condIt != node.vars.end() && !evalJs(condIt->second.val).toBool()) {
                ++pc_;
                return;
            }
        }

        const size_t curPc = pc_;
#ifdef HEROINE12_VM_AUDIT
        if (onDispatch) onDispatch(pc_, node);
#endif
        execBuiltin(node);
        // Only auto-increment if command didn't jump/return/macro-return pc_
        if (pc_ == curPc) ++pc_;
    }

    void execBuiltin(const ScriptNode& node) {
        const std::string& nm = node.name;
        if (nm == "label" || nm == "else" || nm == "elsif" || nm == "endif" ||
            nm == "endignore" || nm == "endindent") {
            return;
        }
        if (nm == "macro") {
            auto it = node.vars.find("name");
            if (it != node.vars.end()) {
                macroReading_ = toLowerAscii(it->second.val);
                macros_[macroReading_] = {pc_, pc_};
            }
            return;
        }
        if (nm == "endmacro") {
            if (!macroReading_.empty()) {
                macros_[macroReading_].end = pc_;
                macroReading_.clear();
            } else if (!macroStack_.empty()) {
                auto& frame = macroStack_.back();
                env_.mp = std::move(frame.prevMp);
                pc_ = frame.returnPc + 1;
                macroStack_.pop_back();
            }
            return;
        }
        if (nm == "if") {
            const auto& branches = branches_.at(pc_);
            const size_t endifLine = branches.back().end;
            for (const auto& br : branches) {
                const auto& condition = script_[br.start];
                const auto exp = condition.vars.find("o2_exp");
                if (condition.name == "else" ||
                    (exp != condition.vars.end() && evalJs(exp->second.val).toBool())) {
                    if (ifStack_.size() >= MaxStackDepth) throw Fault::StackDepth;
                    ifStack_.push_back({br.end, endifLine});
                    pc_ = br.start + 1;
                    return;
                }
            }
            pc_ = endifLine + 1;
            return;
        }
        if (nm == "eval") {
            auto it = node.vars.find("o2_exp");
            if (it != node.vars.end()) evalJs(it->second.val);
            return;
        }

        const auto args = resolveArgs(node);
#ifdef HEROINE12_VM_AUDIT
        if (onArgs) onArgs(pc_, node, args);
#endif
        auto findArg = [&](const char* k) -> const std::string* {
            auto it = args.find(k);
            return it != args.end() ? &it->second : nullptr;
        };
        auto getStr = [&](const char* k, const std::string& def = "") -> std::string {
            const auto* v = findArg(k);
            return v ? *v : def;
        };
        auto has = [&](const char* k) -> bool { return findArg(k) != nullptr; };
        auto getNum = [&](const char* k, double def = 0.0) -> double {
            const auto* v = findArg(k);
            return v ? scriptNumber(*v, def) : def;
        };

        if (nm == "text" || nm == "ch") {
            const std::string raw = getStr("text");
            if (!raw.empty()) queueDisplayText(raw, nm == "ch");
            return;
        }
        if (nm == "emb") {
            auto it = node.vars.find("o2_exp");
            if (it != node.vars.end()) {
                std::string s = evalJs(it->second.val).toString();
                // Map internal Japanese entity names to localized Chinese display names!
                auto mapIt = embDisplayMap_.find(s);
                if (mapIt != embDisplayMap_.end()) {
                    s = mapIt->second;
                } else if (s.rfind("HP:", 0) == 0) {
                    auto sub = embDisplayMap_.find(s.substr(3));
                    if (sub != embDisplayMap_.end()) s = "HP:" + sub->second;
                }
                if (!s.empty()) queueDisplayText(s);
            }
            return;
        }
        if (nm == "r") {
            explicitBreak();
            return;
        }
        if (nm == "l" || nm == "p" || nm == "lr" || nm == "waitclick") {
            // Macro dispatch takes precedence. Ch06 and Ch08 call [lr] twice
            // each without including the battle library's [l][r] definition.
            enterClickWait(nm == "p" ? ClickWait::Page : nm == "lr" ? ClickWait::LineBreak :
                           nm == "waitclick" ? ClickWait::Silent : ClickWait::Line);
            return;
        }
        if (nm == "s") {
            sStop_ = true;
            unpausedDialogue_ = false;
            return;
        }
        if (nm == "er") {
            msgSyncedFromFore_[curMsgIdx_] = false;
            auto& m = curMsg();
            if (!curMsgBack_) {
                flushHistoryLine(m);
                autoPlayUnits_ = 0.0;
            }
            m.clearTextAndButtons();
            m.nowFont = m.defaultFont;
            m.nowStyle = m.defaultStyle;
            return;
        }
        if (nm == "cm" || nm == "ct") {
            autoPlayUnits_ = 0.0;
            msgSyncedFromFore_.fill(false);
            for (int i = 0; i < NumMsgs; ++i) {
                flushHistoryLine(msgFore_[i]);
                msgFore_[i].clearTextAndButtons();
                msgFore_[i].nowFont = msgFore_[i].defaultFont;
                msgFore_[i].nowStyle = msgFore_[i].defaultStyle;
                msgBack_[i].clearTextAndButtons();
                msgBack_[i].nowFont = msgBack_[i].defaultFont;
                msgBack_[i].nowStyle = msgBack_[i].defaultStyle;
            }
            if (nm == "ct") { curMsgIdx_ = 0; curMsgBack_ = false; }
            return;
        }
        if (nm == "current") {
            int nextIdx = curMsgIdx_;
            if (has("layer")) {
                const int idx = parseMsgLayerIndex(getStr("layer"), curMsgIdx_);
                if (idx >= 0) nextIdx = idx;
            }
            const bool nextBack = (toLowerAscii(getStr("page", "fore")) == "back");
            if (!curMsgBack_ && nextIdx != curMsgIdx_) {
                flushHistoryLine(msgFore_[curMsgIdx_]);
            }
            curMsgIdx_ = nextIdx;
            curMsgBack_ = nextBack;
            return;
        }
        if (nm == "locate") {
            msgSyncedFromFore_[curMsgIdx_] = false;
            auto& m = curMsg();
            m.anchored = true;
            m.curX = m.marginL + getNum("x", 0.0);
            m.curY = m.marginT + getNum("y", 0.0);
            return;
        }
        if (nm == "position") {
            int idx = curMsgIdx_;
            if (has("layer")) {
                const int p = parseMsgLayerIndex(getStr("layer"), curMsgIdx_);
                if (p >= 0) idx = p;
            }
            const bool back = has("page") ? (toLowerAscii(getStr("page")) == "back") : curMsgBack_;
            msgSyncedFromFore_[idx] = false;
            auto& m = back ? msgBack_[idx] : msgFore_[idx];
            if (!back) flushHistoryLine(m);
            m.marginL = static_cast<int>(getNum("marginl", m.marginL));
            m.marginT = static_cast<int>(getNum("margint", m.marginT));
            m.marginR = static_cast<int>(getNum("marginr", m.marginR));
            m.marginB = static_cast<int>(getNum("marginb", m.marginB));
            if (has("left")) m.x = getNum("left", m.x);
            if (has("top")) m.y = getNum("top", m.y);
            m.width = static_cast<int>(getNum("width", m.width));
            m.height = static_cast<int>(getNum("height", m.height));
            m.bgColor = parseHexColor(getStr("color"), m.bgColor);
            // [position] starts new content. Its opacity controls the frame only,
            // including frameless narration, battle HUD and choice layers.
            if (has("opacity")) {
                m.opacity = (std::clamp)(getNum("opacity", 255.0) / 255.0, 0.0, 1.0);
                m.textOpacity = 1.0;
            }
            if (has("frame") || has("color")) {
                const std::string fr = toLowerAscii(getStr("frame"));
                if (!fr.empty()) {
                    m.frameImage = true;
                    m.frameStorage = fr;
                    if (prov_.getImageSize) {
                        const auto sz = prov_.getImageSize(fr);
                        if (sz.first > 0 && sz.second > 0) { m.width = sz.first; m.height = sz.second; }
                    }
                    if (!back && m.visible && !has("opacity")) m.opacity = 1.0;
                } else {
                    m.frameImage = false;
                    m.frameStorage.clear();
                }
            }
            if (has("visible")) {
                m.visible = parseBool(getStr("visible"), m.visible);
                if (m.visible) m.textOpacity = 1.0;
            }
            // avnwin uses the same artwork at x=102 for scripted narration.
            const bool narration = m.x == 102 && m.frameStorage == "f1b82dad18cd21384abd3419d6965099";
            m.dialogueFrame = !narration && m.opacity > 0 && m.height < VirtualH &&
                              (m.frameImage || has("color") || has("opacity") || m.dialogueFrame);
            m.clearTextAndButtons();
            return;
        }
        if (nm == "deffont" || nm == "font") {
            msgSyncedFromFore_[curMsgIdx_] = false;
            auto& f = (nm == "deffont") ? curMsg().defaultFont : curMsg().nowFont;
            f.size = fontPixels(getNum("size", f.size));
            if (const auto* v = findArg("face")) f.face = utf8ToWide(*v);
            f.color = parseHexColor(getStr("color"), f.color);
            f.bold = parseBool(getStr("bold"), f.bold);
            f.italic = parseBool(getStr("italic"), f.italic);
            f.rubySize = fontPixels(getNum("rubysize", f.rubySize));
            f.rubyOffset = static_cast<int>(getNum("rubyoffset", f.rubyOffset));
            if (const auto* v = findArg("o2_shadow"); v || findArg("shadow"))
                f.shadow = parseBool(v ? *v : getStr("shadow"));
            f.shadowColor = parseHexColor(getStr("o2_shadowcolor", getStr("shadowcolor")), f.shadowColor);
            f.shadowBlur = static_cast<int>(getNum("o2_shadowblur", f.shadowBlur));
            f.shadowX = static_cast<int>(getNum("o2_shadowoffsetx", f.shadowX));
            f.shadowY = static_cast<int>(getNum("o2_shadowoffsety", f.shadowY));
            if (const auto* v = findArg("edge")) f.edge = parseBool(*v);
            f.edgeColor = parseHexColor(getStr("edgecolor"), f.edgeColor);
            return;
        }
        if (nm == "resetfont") { msgSyncedFromFore_[curMsgIdx_] = false; curMsg().nowFont = curMsg().defaultFont; return; }
        if (nm == "defstyle" || nm == "style") {
            msgSyncedFromFore_[curMsgIdx_] = false;
            auto& st = (nm == "defstyle") ? curMsg().defaultStyle : curMsg().nowStyle;
            st.lineSpacing = static_cast<int>(getNum("linespacing", st.lineSpacing));
            st.pitch = static_cast<int>(getNum("pitch", st.pitch));
            st.lineSize = static_cast<int>(getNum("linesize", st.lineSize));
            st.autoReturn = parseBool(getStr("autoreturn"), st.autoReturn);
            if (const auto* v = findArg("align")) {
                const auto align = toLowerAscii(*v);
                st.align = align == "center" ? StyleState::Align::Center :
                           align == "right" ? StyleState::Align::Right : StyleState::Align::Left;
            }
            return;
        }
        if (nm == "resetstyle") { msgSyncedFromFore_[curMsgIdx_] = false; curMsg().nowStyle = curMsg().defaultStyle; return; }
        if (nm == "delay") {
            const std::string sp = toLowerAscii(getStr("speed"));
            if (sp == "nowait") msgSpeedMs_ = 0;
            else if (sp == "user") msgSpeedMs_ = 10;
            else msgSpeedMs_ = static_cast<int>(getNum("speed", 10));
            return;
        }
        if (nm == "nowait") { nowait_ = true; return; }
        if (nm == "endnowait") { nowait_ = false; return; }
        if (nm == "clickskip") { clickSkip_ = parseBool(getStr("enabled")); return; }
        if (nm == "history") {
            historyOutput_ = parseBool(getStr("output"), historyOutput_);
            return;
        }
        if (nm == "o2_prov_glyph" || nm == "glyph") {
            if (const auto* v = findArg("line")) glyphLine_ = toLowerAscii(*v);
            if (const auto* v = findArg("page")) glyphPage_ = toLowerAscii(*v);
            glyphFix_ = parseBool(getStr("fix"), glyphFix_);
            glyphX_ = static_cast<int>(getNum("left", glyphX_));
            glyphY_ = static_cast<int>(getNum("top", glyphY_));
            return;
        }
        if (nm == "button") {
            msgSyncedFromFore_[curMsgIdx_] = false;
            ButtonItem btn;
            btn.graphic = toLowerAscii(getStr("graphic"));
            btn.target = makeTarget(args);
            btn.exUrl = getStr("ex_url");
            btn.call = parseBool(getStr("o2_call"), false);
            auto& m = curMsg();
            btn.x = m.curX;
            btn.y = m.curY;
            if (prov_.getImageSize) {
                const auto sz = prov_.getImageSize(btn.graphic);
                if (sz.first >= 3 && sz.second > 0) { btn.w = sz.first / 3.0; btn.h = static_cast<double>(sz.second); }
            }
            m.buttons.push_back(std::move(btn));
            // Default to "继续前进" (*battle_game_win_next) when victory menu appears so Confirm advances naturally
            if (m.buttons.back().target.find("battle_game_win_next") != std::string::npos) {
                selectedButton_ = m.buttons.size() - 1;
            } else if (m.buttons.size() == 1) {
                selectedButton_ = 0;
            }
            return;
        }
        if (nm == "image") {
            const std::string layer = toLowerAscii(getStr("layer"));
            const bool back = (toLowerAscii(getStr("page", "fore")) == "back");
            ImageLayerState* st = findImageLayer(layer, back);
            if (!st) return;
            setImageSync(st, false);
            // Ch04 PC 40-42 swaps the foreground face during a 960 ms tremble.
            // Only a replacement on the back page discards the current move.
            if (back) st->move = MoveAnim{};
            const std::string sto = toLowerAscii(getStr("storage"));
            st->storage = sto;
            st->hasFill = false;
            if (has("opacity")) st->opacity = (std::clamp)(getNum("opacity", 255.0) / 255.0, 0.0, 1.0);
            st->zoom = has("o2_zoom") ? getNum("o2_zoom", 100.0) / 100.0 : 1.0;
            st->rotate = has("o2_rotate") ? getNum("o2_rotate", 0.0) : 0.0;
            if (has("visible")) st->visible = parseBool(getStr("visible"), st->visible);

            int iw = 0, ih = 0;
            if (prov_.getImageSize) {
                const auto sz = prov_.getImageSize(sto);
                iw = sz.first; ih = sz.second;
            }
            st->imgW = iw;
            if (has("pos")) {
                const std::string p = toLowerAscii(getStr("pos"));
                int px = posXCenter_;
                if (p == "left") px = posXLeft_;
                else if (p == "left_center") px = posXLeftCenter_;
                else if (p == "right_center") px = posXRightCenter_;
                else if (p == "right") px = posXRight_;
                st->x = px - iw * 0.5;
                st->y = VirtualH - ih;
            } else {
                if (has("left")) st->x = getNum("left", st->x);
                if (has("top")) st->y = getNum("top", st->y);
            }
            const int cw = (std::max)(VirtualW, iw);
            const int ch = (std::max)(VirtualH, ih);
            st->afx = has("afx") ? getNum("afx", 0.0) : (cw - iw) * 0.5;
            st->afy = has("afy") ? getNum("afy", 0.0) : (ch - ih) * 0.5;
            return;
        }
        if (nm == "layopt") {
            const std::string layer = toLowerAscii(getStr("layer"));
            const bool back = (toLowerAscii(getStr("page", "fore")) == "back");
            if (ImageLayerState* st = findImageLayer(layer, back)) {
                setImageSync(st, false);
                st->x = getNum("left", st->x);
                st->y = getNum("top", st->y);
                if (has("opacity")) st->opacity = (std::clamp)(getNum("opacity", 255.0) / 255.0, 0.0, 1.0);
                st->visible = parseBool(getStr("visible"), st->visible);
                if (has("o2_zoom")) st->zoom = getNum("o2_zoom", 100.0) / 100.0;
                st->rotate = getNum("o2_rotate", st->rotate);
                if (has("afx")) st->afx = getNum("afx", 0.0);
                if (has("afy")) st->afy = getNum("afy", 0.0);
            } else {
                const int midx = parseMsgLayerIndex(layer, curMsgIdx_);
                if (midx >= 0) {
                    msgSyncedFromFore_[midx] = false;
                    auto& m = back ? msgBack_[midx] : msgFore_[midx];
                    if (has("left")) { m.x = getNum("left", m.x); m.curX = m.marginL; }
                    if (has("top")) { m.y = getNum("top", m.y); m.curY = m.marginT; }
                    m.visible = parseBool(getStr("visible"), m.visible);
                    // [layopt] fades existing content. A visibility toggle must preserve that fade.
                    if (has("opacity")) {
                        m.opacity = (std::clamp)(getNum("opacity", 255.0) / 255.0, 0.0, 1.0);
                        m.textOpacity = m.opacity;
                    }
                    if (has("o2_zoom")) m.zoom = getNum("o2_zoom", 100.0) / 100.0;
                    m.rotate = getNum("o2_rotate", m.rotate);
                    m.afx = getNum("afx", m.afx);
                    m.afy = getNum("afy", m.afy);
                }
            }
            return;
        }
        if (nm == "backlay") {
            const std::string layer = toLowerAscii(getStr("layer"));
            if (layer.empty()) {
                copyStaticLayer(baseBack_, baseFore_);
                baseSyncedFromFore_ = true;
                for (int i = 0; i < NumImages; ++i) {
                    copyStaticLayer(imgBack_[i], imgFore_[i]);
                    imgSyncedFromFore_[i] = true;
                }
                for (int i = 0; i < NumMsgs; ++i) {
                    copyStaticLayer(msgBack_[i], msgFore_[i]);
                    msgBack_[i].pendingHistory.clear(); // Visual copy, not another utterance.
                    msgBack_[i].numericRuby.clear();
                    msgSyncedFromFore_[i] = true;
                }
            } else if (layer == "base") {
                copyStaticLayer(baseBack_, baseFore_);
                baseSyncedFromFore_ = true;
            } else if (const int imgIdx = parseExactImageIndex(layer); imgIdx >= 0) {
                copyStaticLayer(imgBack_[imgIdx], imgFore_[imgIdx]);
                imgSyncedFromFore_[imgIdx] = true;
            } else if (const int midx = parseMsgLayerIndex(layer, curMsgIdx_); midx >= 0) {
                copyStaticLayer(msgBack_[midx], msgFore_[midx]);
                msgBack_[midx].pendingHistory.clear(); // Visual copy, not another utterance.
                msgBack_[midx].numericRuby.clear();
                msgSyncedFromFore_[midx] = true;
            }
            return;
        }
        if (nm == "copylay") {
            const std::string srcL = toLowerAscii(getStr("srclayer"));
            const std::string dstL = toLowerAscii(getStr("destlayer"));
            const bool srcBack = (toLowerAscii(getStr("srcpage", "fore")) == "back");
            const bool dstBack = (toLowerAscii(getStr("destpage", "fore")) == "back");
            if (ImageLayerState* srcImg = findImageLayer(srcL, srcBack)) {
                if (ImageLayerState* dstImg = findImageLayer(dstL, dstBack)) {
                    if (dstImg != srcImg) {
                        copyStaticLayer(*dstImg, *srcImg);
                        setImageSync(dstImg, false);
                    }
                }
            } else {
                const int si = parseMsgLayerIndex(srcL, curMsgIdx_);
                const int di = parseMsgLayerIndex(dstL, curMsgIdx_);
                if (si >= 0 && di >= 0) {
                    auto& srcMsg = srcBack ? msgBack_[si] : msgFore_[si];
                    auto& dstMsg = dstBack ? msgBack_[di] : msgFore_[di];
                    if (&srcMsg == &dstMsg) return;
                    if (!dstBack) flushHistoryLine(dstMsg);
                    copyStaticLayer(dstMsg, srcMsg);
                    msgSyncedFromFore_[di] = false;
                    auto& duplicate = srcBack && !dstBack ? srcMsg : dstMsg;
                    duplicate.pendingHistory.clear();
                    duplicate.numericRuby.clear();
                }
            }
            return;
        }
        if (nm == "trans") {
            if (trans_.active) finishTrans();
            trans_ = TransState{};
            trans_.active = true;
            trans_.generation = ++nextTransGen_;
            trans_.canSkip = parseBool(getStr("canskip", "true"), true);
            trans_.durationMs = (std::max)(1.0, getNum("time", 500.0));
            trans_.method = toLowerAscii(getStr("method", "crossfade"));
            if (trans_.method.empty() || trans_.method == "universal") trans_.method = "crossfade";
            trans_.layerName = toLowerAscii(getStr("layer"));
            trans_.singleLayer = !trans_.layerName.empty();
            // Snapshot "from" state before copying back -> fore
            trans_.fromBase = baseFore_;
            trans_.fromImages = imgFore_;
            trans_.fromMsgs = msgFore_;
            // Apply back -> fore immediately (trans renders blend from snapshot to new fore).
            // Layers untouched since [backlay] stay intact so active non-blocking [move]
            // animations (emotion icons on layer 2, flashes on layer 7, etc.) finish cleanly.
            auto applyImageTrans = [](ImageLayerState& fore, const ImageLayerState& back, bool& synced) {
                if (synced) {
                    synced = false;
                    return;
                }
                fore = back;
            };
            auto applyMsgTrans = [this](MsgLayerState& fore, MsgLayerState& back, bool& synced) {
                if (synced) {
                    synced = false;
                    return;
                }
                flushHistoryLine(fore);
                fore = back;
                back.pendingHistory.clear();
                back.numericRuby.clear();
            };
            if (!trans_.singleLayer) {
                applyImageTrans(baseFore_, baseBack_, baseSyncedFromFore_);
                for (int i = 0; i < NumImages; ++i) {
                    applyImageTrans(imgFore_[i], imgBack_[i], imgSyncedFromFore_[i]);
                }
                for (int i = 0; i < NumMsgs; ++i) {
                    applyMsgTrans(msgFore_[i], msgBack_[i], msgSyncedFromFore_[i]);
                }
            } else if (trans_.layerName == "base") {
                applyImageTrans(baseFore_, baseBack_, baseSyncedFromFore_);
            } else if (const int imgIdx = parseExactImageIndex(trans_.layerName); imgIdx >= 0) {
                applyImageTrans(imgFore_[imgIdx], imgBack_[imgIdx], imgSyncedFromFore_[imgIdx]);
            } else if (const int midx = parseMsgLayerIndex(trans_.layerName, curMsgIdx_); midx >= 0) {
                applyMsgTrans(msgFore_[midx], msgBack_[midx], msgSyncedFromFore_[midx]);
            }
            return;
        }
        if (nm == "wt") {
            if (trans_.active) {
                trans_.stopGame = true;
                trans_.canSkip = trans_.canSkip && clickSkip_ && parseBool(getStr("canskip", "true"), true);
            }
            return;
        }
        if (nm == "stoptrans") {
            if (trans_.active) finishTrans();
            return;
        }
        if (nm == "move") {
            std::vector<MoveWaypoint> pts;
            if (has("affine")) pts = parsePath(getStr("affine"), 5);
            else if (has("o2_path")) pts = parsePath(getStr("o2_path"), 4);
            else if (has("path")) pts = parsePath(getStr("path"), 3);
            if (pts.empty()) return;

            const double segTime = (std::max)(0.0, getNum("time", 0.0));
            const double delay = (std::max)(0.0, getNum("delay", 0.0));
            const double accel = getNum("accel", 0.0);
            const bool spline = parseBool(getStr("spline", "false"), false);
            const std::string layer = toLowerAscii(getStr("layer"));
            const bool back = (toLowerAscii(getStr("page", "fore")) == "back");

            if (ImageLayerState* st = findImageLayer(layer, back)) {
                if (back) setImageSync(st, false);
                if (has("afx")) st->afx = getNum("afx", 0.0);
                if (has("afy")) st->afy = getNum("afy", 0.0);
                startMove(*st, pts, segTime, delay, accel, spline);
            } else {
                const int midx = parseMsgLayerIndex(layer, curMsgIdx_);
                if (midx >= 0) {
                    if (back) msgSyncedFromFore_[midx] = false;
                    auto& m = back ? msgBack_[midx] : msgFore_[midx];
                    if (has("afx")) m.afx = getNum("afx", 0.0);
                    if (has("afy")) m.afy = getNum("afy", 0.0);
                    startMove(m, pts, segTime, delay, accel, spline);
                }
            }
            return;
        }
        if (nm == "wm") {
            const bool canSkip = clickSkip_ && parseBool(getStr("canskip", "true"), true);
            forEachLayer([canSkip](auto& layer) {
                if (layer.move.active) { layer.move.stopGame = true; layer.move.canSkip = canSkip; }
            });
            return;
        }
        if (nm == "stopmove") {
            if (!has("layer")) {
                stopAllMoves();
                return;
            }
            const std::string layer = toLowerAscii(getStr("layer"));
            const bool back = (toLowerAscii(getStr("page", "fore")) == "back");
            if (ImageLayerState* st = findImageLayer(layer, back)) {
                if (back && st->move.active) setImageSync(st, false);
                finishMove(*st);
            } else {
                const int idx = parseMsgLayerIndex(layer, curMsgIdx_);
                if (idx >= 0) {
                    auto& m = back ? msgBack_[idx] : msgFore_[idx];
                    if (back && m.move.active) msgSyncedFromFore_[idx] = false;
                    finishMove(m);
                }
            }
            return;
        }
        if (nm == "quake") {
            if (quake_.active) return; // Match adSphere.js:183 (do not clobber an active quake)
            quake_ = QuakeState{};
            quake_.active = true;
            quake_.elapsedMs = 0.0;
            quake_.durationMs = (std::clamp)(getNum("time", 300.0), 1.0, double(MaxQuakeMs));
            quake_.hmax = static_cast<int>(getNum("hmax", 10.0));
            quake_.vmax = static_cast<int>(getNum("vmax", 10.0));
            quake_.stopGame = false;
            // Exact adSphere.js shakeAllLayers keyframe generation (50ms intervals, start & end at 0,0)
            const int g = (std::max)(0, static_cast<int>(std::ceil(quake_.durationMs / 50.0)) - 1);
            quake_.keyframes.reserve(static_cast<size_t>(g + 2));
            quake_.keyframes.emplace_back(0.0, 0.0);
            std::uniform_real_distribution<double> u01(0.0, 1.0);
            for (int i = 0; i < g; ++i) {
                const double lx = quake_.hmax > 0 ? (std::floor(2.0 * u01(rng_) * quake_.hmax) - quake_.hmax) : 0.0;
                const double ly = quake_.vmax > 0 ? (std::floor(2.0 * u01(rng_) * quake_.vmax) - quake_.vmax) : 0.0;
                quake_.keyframes.emplace_back(lx, ly);
            }
            quake_.keyframes.emplace_back(0.0, 0.0);
            return;
        }
        if (nm == "wq") {
            if (quake_.active) {
                quake_.stopGame = true;
                quake_.canSkip = clickSkip_ && parseBool(getStr("canskip", "true"), true);
            }
            return;
        }
        if (nm == "stopquake") {
            quake_.active = false; quake_.curX = quake_.curY = 0; quake_.stopGame = false;
            return;
        }
        if (nm == "wait" || nm == "wc") {
            const double t = getNum("time", 0.0) * (nm == "wc" ? msgSpeedMs_ : 1);
            if (t > 0.0) {
                waitActive_ = true;
                waitElapsedMs_ = 0.0;
                waitDurationMs_ = t;
                waitCanSkip_ = nm == "wait" && clickSkip_ && parseBool(getStr("canskip", "true"), true);
            }
            return;
        }
        if (nm == "jump") {
            const std::string exUrl = getStr("ex_url");
            if (!exUrl.empty()) {
                finished_ = true;
                return;
            }
            const std::string tgt = makeTarget(args);
            if (!tgt.empty() && jumpLabel(tgt)) {
                unwindIfToCurrentCall();
            }
            return;
        }
        if (nm == "call") {
            const std::string tgt = makeTarget(args);
            const size_t retPc = pc_;
            if (jumpLabel(tgt)) {
                if (callStack_.size() >= MaxStackDepth) throw Fault::StackDepth;
                callStack_.push_back({retPc, ifStack_.size()});
            }
            return;
        }
        if (nm == "return") {
            const std::string tgt = makeTarget(args);
            if (!callStack_.empty()) {
                const CallFrame frame = callStack_.back();
                callStack_.pop_back();
                if (!tgt.empty()) {
                    if (jumpLabel(tgt)) unwindIfToCurrentCall();
                    else unwindIfStack(frame.ifDepth);
                } else {
                    unwindIfStack(frame.ifDepth);
                    pc_ = frame.returnPc + 1;
                }
            }
            return;
        }
        // Audio commands
        if (nm == "playbgm" || nm == "fadeinbgm" || nm == "xchgbgm") {
            const std::string sto = toLowerAscii(getStr("storage"));
            const bool loop = parseBool(getStr("loop", "true"), true);
            const float vol = static_cast<float>(getNum("volume", 100.0) / 100.0);
            const unsigned timeMs = static_cast<unsigned>((std::max)(0.0, getNum("time", 0.0)));
            const unsigned overlapMs = static_cast<unsigned>((std::max)(0.0, getNum("overlap", 0.0)));
            const auto path = resolveSoundFile(sto);
            activeYokokuKey_ = yokokuSubs_.count(sto) ? sto : "";
            activeYokokuElapsedMs_ = 0.0;
            activeYokokuAudioStarted_ = false;
            if (audio_ && !path.empty()) {
                const bool started = nm == "xchgbgm" ? audio_->xchgBgm(path, sto, loop, vol, timeMs, overlapMs)
                    : audio_->playBgm(path, sto, loop, vol, nm == "fadeinbgm" ? timeMs : 0);
                activeYokokuAudioStarted_ = started && !activeYokokuKey_.empty();
            }
            return;
        }
        if (nm == "fadeoutbgm") {
            activeYokokuKey_.clear();
            if (audio_) audio_->fadeOutBgm(static_cast<unsigned>((std::max)(0.0, getNum("time", 500.0))));
            return;
        }
        if (nm == "stopbgm") { activeYokokuKey_.clear(); if (audio_) audio_->stopBgm(); return; }
        if (nm == "pausebgm") { if (audio_) audio_->pauseBgm(); return; }
        if (nm == "resumebgm") { if (audio_) audio_->resumeBgm(); return; }
        if (nm == "bgmopt") { if (audio_ && has("volume")) audio_->setBgmVolume(static_cast<float>(getNum("volume", 100.0) / 100.0)); return; }
        if (nm == "fadebgm") {
            if (audio_) audio_->fadeBgm(static_cast<float>(getNum("volume", 100.0) / 100.0),
                                        static_cast<unsigned>((std::max)(0.0, getNum("time", 500.0))));
            return;
        }
        if (nm == "playse" || nm == "fadeinse") {
            const int buf = static_cast<int>(getNum("buf", 0.0));
            const std::string sto = toLowerAscii(getStr("storage"));
            const bool loop = parseBool(getStr("loop", "false"), false);
            const unsigned timeMs = (nm == "fadeinse") ? static_cast<unsigned>((std::max)(0.0, getNum("time", 0.0))) : 0;
            const auto path = resolveSoundFile(sto);
            const float volume = static_cast<float>((std::clamp)(getNum("volume", 100.0) / 100.0, 0.0, 1.0));
            if (audio_ && !path.empty()) audio_->playSe(buf, path, sto, loop, volume, timeMs);
            return;
        }
        if (nm == "stopse") { if (audio_) audio_->stopSe(static_cast<int>(getNum("buf", 0.0))); return; }
        if (nm == "fadeoutse") {
            if (audio_) audio_->fadeOutSe(static_cast<int>(getNum("buf", 0.0)),
                                          static_cast<unsigned>((std::max)(0.0, getNum("time", 300.0))));
            return;
        }
        if (nm == "seopt") {
            if (audio_ && has("volume"))
                audio_->setSeVolume(static_cast<int>(getNum("buf", 0.0)), static_cast<float>(getNum("volume", 100.0) / 100.0));
            return;
        }
        if (nm == "ws" || nm == "wf" || nm == "wb" || nm == "wl") {
            waitSeBuf_ = static_cast<int>(getNum("buf", 0.0));
            audioWaitCanSkip_ = clickSkip_ && parseBool(getStr("canskip"));
            audioWait_ = nm == "ws" ? AudioWait::Se : nm == "wl" ? AudioWait::Bgm :
                         nm == "wf" ? AudioWait::SeFade : AudioWait::BgmFade;
            if (!audioPending()) audioWait_ = AudioWait::None;
            return;
        }
    }

    std::filesystem::path resolveSoundFile(const std::string& key) const {
        auto it = soundlist_.find(key);
        if (it == soundlist_.end()) return {};
        const std::string& rel = it->second;
        // rel is e.g. "sound/<hash>" -> file is soundDir_ / "<hash>.ogg"
        const auto pos = rel.find_last_of("/\\");
        const std::string leaf = (pos != std::string::npos) ? rel.substr(pos + 1) : rel;
        return soundDir_ / (utf8ToWide(leaf) + L".ogg");
    }

    ImageLayerState* findImageLayer(const std::string& name, bool back) {
        if (name == "base") return back ? &baseBack_ : &baseFore_;
        if (!name.empty() && std::isdigit(static_cast<unsigned char>(name[0]))) {
            const int idx = layerIndex(name, 0);
            if (idx >= 0 && idx < NumImages) return back ? &imgBack_[idx] : &imgFore_[idx];
        }
        return nullptr;
    }

    void setImageSync(const ImageLayerState* st, bool val) {
        if (st == &baseFore_ || st == &baseBack_) {
            baseSyncedFromFore_ = val;
            return;
        }
        constexpr std::less<const ImageLayerState*> lt{};
        if (!lt(st, imgFore_.data()) && lt(st, imgFore_.data() + NumImages)) {
            imgSyncedFromFore_[static_cast<size_t>(st - imgFore_.data())] = val;
            return;
        }
        if (!lt(st, imgBack_.data()) && lt(st, imgBack_.data() + NumImages)) {
            imgSyncedFromFore_[static_cast<size_t>(st - imgBack_.data())] = val;
        }
    }

    MsgLayerState& curMsg() { return curMsgBack_ ? msgBack_[curMsgIdx_] : msgFore_[curMsgIdx_]; }

    void explicitBreak() {
        msgSyncedFromFore_[curMsgIdx_] = false;
        curMsg().breakLine();
        curMsg().finishNumericRuby();
        auto& line = curMsg().pendingHistory;
        if (historyOutput_ && !line.empty()) line.push_back(L'\n');
    }

    void releaseClick() {
        if (clickWait_ == ClickWait::LineBreak) explicitBreak();
        clickWait_ = ClickWait::None;
        autoWaitMs_ = 0;
        autoPlayUnits_ = 0.0;
        unpausedDialogue_ = false;
        ++visualRev_;
    }

    bool audioPending() const {
        if (!audio_) return false;
        switch (audioWait_) {
        case AudioWait::Se: return audio_->waitingForSound(false, false, waitSeBuf_);
        case AudioWait::Bgm: return audio_->waitingForSound(true, false, 0);
        case AudioWait::SeFade: return audio_->waitingForSound(false, true, waitSeBuf_);
        case AudioWait::BgmFade: return audio_->waitingForSound(true, true, 0);
        default: return false;
        }
    }

    void skipAudioWait() {
        if (audio_) {
            if (audioWait_ == AudioWait::Se) audio_->stopSe(waitSeBuf_);
            else if (audioWait_ == AudioWait::Bgm) audio_->stopBgm();
            else audio_->finishFade(audioWait_ == AudioWait::BgmFade, waitSeBuf_);
        }
        audioWait_ = AudioWait::None;
    }

    void flushHistoryLine(MsgLayerState& m) {
        m.finishNumericRuby();
        auto& line = m.pendingHistory;
        while (!line.empty() && line.back() == L'\n') line.pop_back();
        if (line.empty()) return;
        history_.push_back(std::move(line));
        line.clear();
        if (history_.size() > 256) history_.erase(history_.begin());
    }

    double measureW(const std::wstring& s, const FontState& f) const {
        if (prov_.measureText) return prov_.measureText(s, f);
        double w = 0;
        for (size_t i = 0; i < s.size(); i = nextCharacter(s, i))
            w += (s[i] < 128) ? f.size * 0.55 : f.size;
        return w;
    }

    void appendTextCells(const std::wstring& w, const FontState& font,
                         std::deque<TextCell>& cells) const {
        auto addCell = [&](std::wstring ch, std::wstring ruby) {
            if (ch.empty()) return;
            TextCell cell;
            cell.ch = std::move(ch);
            cell.ruby = std::move(ruby);
            if (cell.ch != L"\n") {
                cell.baseWidth = measureW(cell.ch, font);
                if (!cell.ruby.empty()) {
                    auto rubyFont = font;
                    rubyFont.size = rubyFont.rubySize;
                    cell.rubyWidth = measureW(cell.ruby, rubyFont);
                }
                cell.width = (std::max)(cell.baseWidth, cell.rubyWidth);
            }
            cells.push_back(std::move(cell));
        };
        for (size_t i = 0; i < w.size();) {
            if (w[i] == L'{') {
                const size_t bar = w.find(L'|', i + 1);
                const size_t close = w.find(L'}', i + 1);
                if (bar != std::wstring::npos && close != std::wstring::npos && bar > i + 1 && bar < close) {
                    addCell(w.substr(i + 1, bar - i - 1), w.substr(bar + 1, close - bar - 1));
                    i = close + 1;
                    continue;
                }
            }
            const size_t end = nextCharacter(w, i);
            if (w[i] == L'\n') addCell(L"\n", L"");
            else if (w[i] != L'\r') addCell(w.substr(i, end - i), L"");
            i = end;
        }
    }

    // Include every deferred cut before the next page/box or control-flow
    // boundary. The builder follows nested macros to identify those boundaries.
    std::string speechContinuation() const {
        std::string rest;
        for (size_t i = pc_ + (prefixDone_ ? 0 : 1); i < script_.size(); ++i) {
            if (i != pc_) {
                auto it = textBefore_.find(i);
                if (it != textBefore_.end()) rest += it->second;
            }
            const auto& n = script_[i];
            // Ch07/09 use a bare [p][r] to pause before appending a cry
            // in the same balloon. Unlike [pg], this does not clear the page.
            if (n.name == "p" && i + 2 < script_.size() && script_[i+1].name == "r" &&
                script_[i+2].name == "text") continue;
            if (speechBreaks_.count(n.name) || n.name == "p" || n.name == "cm" || n.name == "er" ||
                n.name == "ct" || n.name == "position" || n.name == "locate" || n.name == "current" ||
                n.name == "call" || n.name == "jump" || n.name == "s" || n.name == "return" ||
                n.name == "label" || n.name == "macro" || n.name == "endmacro" || n.name == "if" ||
                n.name == "else" || n.name == "elsif" || n.name == "endif" ||
                (speechBreaks_.empty() && (n.name == "pg" || n.name == "face" || n.name == "uface"))) break;
            if (n.name == "text" && n.vars.count("text")) {
                if (n.vars.count("o2_cond")) break;
                rest += n.vars.at("text").val;
            }
            else if (n.name == "r" || n.name == "lr") rest += '\n';
        }
        return rest;
    }

    void queueDisplayText(const std::string& utf8Text, bool single = false) {
        msgSyncedFromFore_[curMsgIdx_] = false;
        auto& m = curMsg();
        appendTextCells(utf8ToWide(utf8Text), m.nowFont, typingQueue_);
        if (typingQueue_.empty()) return;
#ifdef HEROINE12_VM_AUDIT
        if (onTextLayout) onTextLayout(m, false);
#endif

        // Wrap the entire utterance before revealing its first cell. This also
        // resolves kinsoku across fragments without moving already painted text.
        const size_t revealCount = typingQueue_.size();
        if (!single && !m.anchored && m.nowStyle.autoReturn)
            appendTextCells(utf8ToWide(speechContinuation()), m.nowFont, typingQueue_);
        const double width = (std::min)(double(m.width), VirtualW - m.x) - m.marginL - m.marginR;
        const double used = m.curX - m.marginL;
        // Fit the whole utterance, including later gesture cuts,
        // before revealing it. Preserve script line advances and existing ink.
        // The same 596 px art is also used for narration without dialogueFrame.
        // Battle messages use a transparent layer over a separate 800x184
        // window. The layer can inherit either a 154 or a 600 px height.
        const bool battle = (western_ || korean_) && !m.frameImage && m.y == 416 && m.width == 800;
        const bool fit = (battle || ((japanese_ || korean_) && m.dialogueFrame) ||
                          ((western_ || korean_) && m.frameImage)) &&
                         !single && !m.anchored && m.nowStyle.autoReturn;
        // The HF wait GIF is 26 px wide. Malgun Gothic's proportional runs can
        // fill the last few pixels that a fullwidth Japanese row leaves unused.
        const double inset = battle ? 16.0 : korean_ ? 26.0 : western_ ? 20.0 : 16.0;
        const double available = width - (fit ? inset : 0.0);
        auto rows = wrapRows(typingQueue_, available, used, m.nowStyle.pitch, !single && m.nowStyle.autoReturn);
        if (fit) {
            auto f = m.nowFont;
            auto visibleRows = [&] {
                return !rows.empty() && rows.back().begin == rows.back().end ? rows.size() - 1 : rows.size();
            };
            if (western_ || korean_) {
                auto applySize = [&](int sz) {
                    f.size = fontPixels(sz);
                    for (auto& cell : typingQueue_) {
                        if (cell.ch == L"\n") continue;
                        cell.fittedSize = f.size;
                        cell.baseWidth = measureW(cell.ch, f);
                        cell.width = (std::max)(cell.baseWidth, cell.rubyWidth);
                    }
                    rows = wrapRows(typingQueue_, available, used, m.nowStyle.pitch, true);
                };
                if (!m.segments.empty() && f.size > m.segments.back().font.size) {
                    applySize(m.segments.back().font.size);
                }
                auto fitsFrame = [&](int sz, int lh, int ls) {
                    // A long indivisible word can exceed a row without adding a line.
                    for (const auto& row : rows)
                        if (row.width > available && row.end > row.begin && typingQueue_[row.end - 1].ch != L" ")
                            return false;
                    const size_t visRows = visibleRows();
                    const int step = (std::max)(lh, m.nowStyle.lineSize) + ls;
                    if (battle)
                        return m.curY + static_cast<double>(visRows) * step <= VirtualH - m.y - m.marginB;
                    const double lastBaseline = m.curY +
                        (visRows == 0 ? 0.0 : static_cast<double>(visRows - 1) * step) + ls + sz;
                    return m.curY + static_cast<double>(visRows) * step <= m.height + 0.01 &&
                           lastBaseline <= m.height - 5.0;
                };
                // A battle macro can append two more rows beyond the lookahead
                // boundary. Preserve each authored line on the full-width panel
                // whenever it fits at 15 px or larger. Longer paragraphs use
                // the normal three-row budget at the largest fitting size.
                if (battle && m.x == 0) {
                    size_t authored = 1;
                    for (const auto& cell : typingQueue_) if (cell.ch == L"\n") ++authored;
                    const int initial = f.size;
                    while (f.size > 15 && rows.size() > authored) applySize(f.size - 1);
                    if (rows.size() > authored && f.size < initial) applySize(initial);
                }
                int lh = m.activeLineHeight();
                int ls = m.activeLineSpacing();
                // First shrink font size so 1..3-line boxes avoid wrapping onto a 4th line.
                while (f.size > 20 && !fitsFrame(f.size, lh, ls)) {
                    applySize(f.size - 1);
                }
                // If 4+ rows are still needed on a fresh frame, smoothly compact font size
                // and line spacing so every translated word fits inside the 596x154 frame.
                if (!battle && m.segments.empty() && !fitsFrame(f.size, lh, ls)) {
                    size_t explicitRows = 1;
                    for (const auto& cell : typingQueue_) {
                        if (cell.ch == L"\n") ++explicitRows;
                    }
                    applySize((std::min)(m.nowFont.size, 22));
                    lh = (std::max)(f.size, m.nowStyle.lineSize);
                    ls = (std::min)(m.nowStyle.lineSpacing, 12);
                    while ((f.size > 15 || ls > 8) && !fitsFrame(f.size, lh, ls)) {
                        if (f.size > 15 && (rows.size() > explicitRows || ls <= 8)) {
                            applySize(f.size - 1);
                            lh = (std::max)(f.size, m.nowStyle.lineSize);
                        } else {
                            --ls;
                        }
                    }
                    m.fittedLineHeight = lh;
                    m.fittedLineSpacing = ls;
                } else {
                    while (f.size > 15 && !fitsFrame(f.size, lh, ls)) {
                        applySize(f.size - 1);
                    }
                }
            } else {
                if (!m.segments.empty()) {
                    f.size = fontPixels((std::min)(f.size, fontPixels(m.segments.back().font.size) + 1));
                }
                const auto step = m.lineHeight() + m.nowStyle.lineSpacing;
                while (f.size > 15 && ((!m.segments.empty() && f.size > m.segments.back().font.size) ||
                        m.curY + static_cast<double>(visibleRows()) * step > m.height + 0.01)) {
                    --f.size;
                    for (auto& cell : typingQueue_) {
                        if (cell.ch == L"\n") continue;
                        cell.fittedSize = f.size;
                        cell.baseWidth = measureW(cell.ch, f);
                        cell.width = (std::max)(cell.baseWidth, cell.rubyWidth);
                    }
                    rows = wrapRows(typingQueue_, available, used, m.nowStyle.pitch, true);
                }
            }
        }
        for (size_t r = 0; r < rows.size(); ++r) {
            const auto& row = rows[r];
            double x = r == 0 ? m.curX : m.marginL;
            if (!m.anchored && x == m.marginL) {
                const double extra = (std::max)(0.0, width - row.width);
                if (m.nowStyle.align == StyleState::Align::Center) x += extra * 0.5;
                if (m.nowStyle.align == StyleState::Align::Right) x += extra;
            }
            for (size_t i = row.begin; i < row.end; ++i) {
                auto& cell = typingQueue_[i];
                cell.wrap = r > 0 && i == row.begin && rows[r - 1].end == i;
                cell.x = x;
                x += cell.width + m.nowStyle.pitch;
            }
        }
        typingQueue_.resize(revealCount);
        typingAccumMs_ = 0;
        drainBreaks();
        if (nowait_ || msgSpeedMs_ < 4) flushTyping();
#ifdef HEROINE12_VM_AUDIT
        if (onTextLayout) onTextLayout(m, true);
#endif
    }

    void flushTyping() {
        while (!typingQueue_.empty()) emitOneTypedGlyph();
        typingActive_ = false;
    }

    // [r] is an immediate cursor change, not a character with its own delay.
    void drainBreaks() {
        while (!typingQueue_.empty() && typingQueue_.front().ch == L"\n") {
            explicitBreak();
            typingQueue_.pop_front();
        }
        typingActive_ = !typingQueue_.empty();
    }

    void emitOneTypedGlyph() {
        if (typingQueue_.empty()) { typingActive_ = false; return; }
        ++visualRev_;
        auto& cell = typingQueue_.front();
        auto& m = curMsg();
        if (!cell.revealed) {
            if (cell.wrap) m.breakLine();
            DrawnSegment seg;
#ifdef HEROINE12_VM_AUDIT
            seg.autoWrapped = cell.wrap;
#endif
            seg.x = cell.x;
            seg.y = m.curY + m.activeLineSpacing();
            seg.font = m.nowFont;
            if (cell.fittedSize) seg.font.size = cell.fittedSize;
            seg.width = cell.width;
            seg.baseWidth = cell.baseWidth;
            seg.rubyWidth = cell.rubyWidth;
            m.segments.push_back(std::move(seg));
        }
        auto& seg = m.segments.back();
        const size_t end = nextCharacter(cell.ch, cell.revealed);
        if (!curMsgBack_) {
            const wchar_t wc = cell.ch[cell.revealed];
            if (wc != L' ' && wc != L'\t' && wc != L'\n' && wc != L'\r' && wc != L'\u3000') {
                const bool punct = (wc == L'…' || wc == L'—' || wc == L'，' || wc == L'。' || wc == L'、' ||
                                    wc == L'！' || wc == L'？' || wc == L'「' || wc == L'」' || wc == L'『' ||
                                    wc == L'』' || wc == L'（' || wc == L'）' || wc == L'·' || wc == L'：' ||
                                    wc == L'；' || wc == L'!' || wc == L'?' || wc == L',' || wc == L'.');
                const double weight = punct ? 0.5 : 1.0;
                autoPlayUnits_ += weight;
                if (m.visible && m.dialogueFrame && m.opacity > 0.0 && m.textOpacity > 0.0)
                    unpausedDialogue_ = true;
            }
        }
        seg.text.append(cell.ch, cell.revealed, end - cell.revealed);
        // Ch01 spells a single equation with one ruby cell per digit. Preserve
        // the equation and its reading together without peeking at future cells.
        const bool digitRuby = !cell.ruby.empty() && cell.ch.size() == 1 &&
                               ((cell.ch[0] >= L'0' && cell.ch[0] <= L'9') ||
                                (cell.ch[0] >= L'０' && cell.ch[0] <= L'９'));
        if (historyOutput_) {
            if (!digitRuby && cell.ch != L"＋" && cell.ch != L"＝") m.finishNumericRuby();
            m.pendingHistory.append(cell.ch, cell.revealed, end - cell.revealed);
        }
        cell.revealed = end;
        if (end == cell.ch.size()) {
            seg.ruby = std::move(cell.ruby);
            if (!curMsgBack_ && !seg.ruby.empty()) autoPlayUnits_ += seg.ruby.size() * 0.5;
            if (historyOutput_ && digitRuby) m.numericRuby += seg.ruby;
            else if (historyOutput_ && !seg.ruby.empty()) m.pendingHistory += L"（" + seg.ruby + L"）";
            m.curX = seg.x + seg.width + m.nowStyle.pitch;
            typingQueue_.pop_front();
            drainBreaks();
        }
    }

    static std::vector<MoveWaypoint> parsePath(const std::string& raw, int expectedFields) {
        std::vector<MoveWaypoint> out;
        size_t i = 0;
        while (i < raw.size()) {
            const size_t open = raw.find('(', i);
            if (open == std::string::npos) break;
            const size_t close = raw.find(')', open + 1);
            if (close == std::string::npos) break;
            const std::string body = raw.substr(open + 1, close - open - 1);
            std::vector<double> vals;
            size_t p = 0;
            while (p <= body.size()) {
                size_t comma = body.find(',', p);
                if (comma == std::string::npos) comma = body.size();
                vals.push_back(scriptNumber(body.substr(p, comma - p), 0.0));
                p = comma + 1;
            }
            if (vals.size() >= 3) {
                MoveWaypoint wp;
                wp.left = vals[0];
                wp.top = vals[1];
                wp.opacity = (std::clamp)(vals[2] / 255.0, 0.0, 1.0);
                // Exact sphereScript.js line 58: path always sets e.zoom = 1, o2_path/affine set d[3]/100
                wp.hasZoom = true;
                wp.zoom = (expectedFields >= 4 && vals.size() >= 4) ? (vals[3] / 100.0) : 1.0;
                if (expectedFields >= 5 && vals.size() >= 5) { wp.hasRotate = true; wp.rotate = vals[4]; }
                out.push_back(wp);
            }
            i = close + 1;
        }
        return out;
    }

    static std::pair<double, double> evalBSpline(const MoveAnim& move, double t01) {
        const int b = static_cast<int>(move.points.size()) + 1;
        const int c = b - 1;
        const double g = (b + 1.0) / 100.0;
        const double u = g * (std::clamp)(t01 * 100.0, 0.0, 100.0) - 1.0;
        double rx = 0.0, ry = 0.0;
        // Each cubic basis function is zero outside a radius of two.
        const int cell = static_cast<int>(std::floor(u));
        for (int h = cell - 1; h <= cell + 2; ++h) {
            const double q = std::fabs(u - h);
            double n = 0.0;
            if (q < 1.0) {
                const double l = 3.0 * q * q;
                n = (q * l - 2.0 * l + 4.0) / 6.0;
            } else if (q < 2.0) {
                const double l = q - 2.0;
                n = -(l * l * l) / 6.0;
            }
            const int idx = (std::clamp)(h, 0, c);
            const auto& point = idx == 0 ? move.start : move.points[static_cast<size_t>(idx - 1)];
            rx += point.left * n;
            ry += point.top * n;
        }
        return {rx, ry};
    }

    static void sampleMove(const MoveAnim& m, double& outX, double& outY, double& outOp,
                           double& outZoom, double& outRot) {
        if (m.points.empty()) return;
        double t = m.durationMs > 0.0 ? (std::clamp)(m.elapsedMs / m.durationMs, 0.0, 1.0) : 1.0;
        KeySpline ks = m.accel < -1.0 ? KeySpline{0.08, 0.44, 0.42, 0.93}
                     : (m.accel > 1.0 ? KeySpline{0.45, 0.0, 0.97, 0.65}
                                      : KeySpline{0.0, 0.0, 1.0, 1.0});
        const double c = (std::clamp)(ks.get(t), 0.0, 1.0);
        const double segSize = 1.0 / static_cast<double>(m.points.size());
        int seg = static_cast<int>(std::floor(c / segSize));
        if (seg >= static_cast<int>(m.points.size())) seg = static_cast<int>(m.points.size()) - 1;
        const MoveWaypoint& from = (seg <= 0) ? m.start : m.points[static_cast<size_t>(seg - 1)];
        const MoveWaypoint& to = m.points[static_cast<size_t>(seg)];
        const double localT = (std::clamp)(c / segSize - seg, 0.0, 1.0);

        if (m.spline && m.points.size() >= 2) {
            const auto xy = evalBSpline(m, c);
            outX = xy.first;
            outY = xy.second;
        } else {
            outX = from.left + (to.left - from.left) * localT;
            outY = from.top + (to.top - from.top) * localT;
        }
        outOp = from.opacity + (to.opacity - from.opacity) * localT;
        outZoom = to.hasZoom ? (from.zoom + (to.zoom - from.zoom) * localT) : m.start.zoom;
        outRot = to.hasRotate ? (from.rotate + (to.rotate - from.rotate) * localT) : from.rotate;
    }

    template<class Layer>
    static void applyMoveEndpoint(Layer& st, const MoveAnim& move) {
        if (move.points.empty()) return;
        const auto& last = move.points.back();
        st.x = last.left;
        st.y = last.top;
        st.opacity = last.opacity;
        if constexpr (std::is_same_v<Layer, MsgLayerState>) st.textOpacity = last.opacity;
        if (last.hasZoom) st.zoom = last.zoom;
        if (last.hasRotate) st.rotate = last.rotate;
    }

    template<class Layer>
    static void copyStaticLayer(Layer& dst, const Layer& src) {
        if (&dst == &src) return;
        dst = src;
        // Match adSphere.js CSS3 animation semantics: a layer's static target
        // properties already reflect the move endpoint while the animation plays.
        if (src.move.active) applyMoveEndpoint(dst, src.move);
        dst.move = {};
    }

    template<class Layer>
    void startMove(Layer& st, const std::vector<MoveWaypoint>& pts,
                        double segTime, double delay, double accel, bool spline) {
        if (st.move.active) finishMove(st);
        st.move = MoveAnim{};
        st.move.active = true;
        st.move.delayMs = delay;
        st.move.durationMs = segTime * static_cast<double>(pts.size());
        st.move.accel = accel;
        st.move.spline = spline;
        st.move.start = {st.x, st.y, st.opacity, true, st.zoom, true, st.rotate};
        if constexpr (std::is_same_v<Layer, MsgLayerState>) st.move.start.opacity = st.textOpacity;
        st.move.points = pts;
        double prevRot = st.rotate;
        for (auto& wp : st.move.points) {
            if (!wp.hasRotate) wp.rotate = prevRot;
            else prevRot = wp.rotate;
        }
        if (st.move.durationMs <= 0.0 && delay <= 0.0) finishMove(st);
    }

    template<class Layer>
    void finishMove(Layer& st) {
        if (!st.move.active) return;
        applyMoveEndpoint(st, st.move);
        st.move.active = false;
        st.move.stopGame = false;
        ++visualRev_;
    }

    template<class Layer>
    void updateMove(Layer& st, double dtMs) {
        if (!st.move.active) return;
        if (st.move.delayMs > 0.0) {
            if (dtMs <= st.move.delayMs) { st.move.delayMs -= dtMs; return; }
            dtMs -= st.move.delayMs;
            st.move.delayMs = 0.0;
        }
        st.move.elapsedMs += dtMs;
        if (st.move.elapsedMs >= st.move.durationMs) {
            finishMove(st);
            return;
        }
        sampleMove(st.move, st.x, st.y, st.opacity, st.zoom, st.rotate);
        if constexpr (std::is_same_v<Layer, MsgLayerState>) st.textOpacity = st.opacity;
        if (dtMs > 0.0) ++visualRev_;
    }

    static int parseExactImageIndex(const std::string& name) {
        if (name.size() == 1 && name[0] >= '0' && name[0] < '0' + NumImages) return name[0] - '0';
        return -1;
    }

    template<typename Fn>
    void forEachLayer(Fn&& fn) {
        fn(baseFore_); fn(baseBack_);
        for (int i = 0; i < NumImages; ++i) { fn(imgFore_[i]); fn(imgBack_[i]); }
        for (int i = 0; i < NumMsgs; ++i) { fn(msgFore_[i]); fn(msgBack_[i]); }
    }

    template<typename Fn>
    bool anyLayer(Fn&& pred) const {
        if (pred(baseFore_) || pred(baseBack_)) return true;
        for (int i = 0; i < NumImages; ++i) {
            if (pred(imgFore_[i]) || pred(imgBack_[i])) return true;
        }
        for (int i = 0; i < NumMsgs; ++i) {
            if (pred(msgFore_[i]) || pred(msgBack_[i])) return true;
        }
        return false;
    }

    bool anyBlockingMove() const {
        return anyLayer([](const auto& layer) { return layer.move.active && layer.move.stopGame; });
    }

    bool skipBlockingMoves() {
        bool anySkipped = false;
        forEachLayer([&](auto& s) {
            if (s.move.active && s.move.stopGame && s.move.canSkip) { finishMove(s); anySkipped = true; }
        });
        return anySkipped;
    }

    void stopAllMoves() {
        forEachLayer([this](auto& s) { finishMove(s); });
    }

    void finishTrans() {
        trans_.active = false;
        trans_.stopGame = false;
        ++visualRev_;
    }

    bool loaded_ = false;
    int chapterId_ = 0;
    bool finished_ = false;
    Fault fault_ = Fault::None;
    unsigned exhausted_ = 0;
    size_t pc_ = 0;
    bool sStop_ = false;
    ClickWait clickWait_ = ClickWait::None;
    double waitGlyphMs_ = 0;
    bool consumedInput_ = false;
    bool prefixDone_ = false;
    std::unordered_map<size_t, std::string> textBefore_;
    std::unordered_set<std::string> speechBreaks_;
    bool clickSkip_ = true;
    bool nowait_ = false;
    int msgSpeedMs_ = 10;

    bool waitActive_ = false;
    double waitElapsedMs_ = 0.0;
    double waitDurationMs_ = 0.0;
    bool waitCanSkip_ = true;
    AudioWait audioWait_ = AudioWait::None;
    int waitSeBuf_ = 0;
    bool audioWaitCanSkip_ = false;

    bool typingActive_ = false;
    std::deque<TextCell> typingQueue_;
    double typingAccumMs_ = 0.0;
    double autoWaitMs_ = 0.0;
    double autoPlayUnits_ = 0.0;
    bool unpausedDialogue_ = false;

    int posXLeft_ = 160, posXLeftCenter_ = 240, posXCenter_ = 320, posXRightCenter_ = 400, posXRight_ = 480;
    std::string glyphLine_ = "linebreak";
    std::string glyphPage_ = "pagebreak";
    bool glyphFix_ = false;
    int glyphX_ = 0, glyphY_ = 0;

    std::string macroReading_;
    std::unordered_map<std::string, MacroDef> macros_;
    std::vector<MacroFrame> macroStack_;
    std::vector<CallFrame> callStack_;
    std::vector<IfFrame> ifStack_;
    JsEnv env_;

    struct Branch { size_t start, end; };
    std::unordered_map<size_t, std::vector<Branch>> branches_;
    std::vector<ScriptNode> script_;
    std::unordered_map<std::string, size_t> labels_;
    std::unordered_map<std::string, std::string> imagelist_;
    std::unordered_map<std::string, std::string> soundlist_;

    ImageLayerState baseFore_{}, baseBack_{};
    std::array<ImageLayerState, NumImages> imgFore_{}, imgBack_{};
    std::array<MsgLayerState, NumMsgs> msgFore_{}, msgBack_{};
    bool baseSyncedFromFore_ = false;
    std::array<bool, NumImages> imgSyncedFromFore_{};
    std::array<bool, NumMsgs> msgSyncedFromFore_{};
    int curMsgIdx_ = 0;
    bool curMsgBack_ = false;

    TransState trans_{};
    QuakeState quake_{};
    size_t selectedButton_ = 0;

    bool historyOutput_ = true;
    std::vector<std::wstring> history_;

    std::unordered_map<std::string, std::string> embDisplayMap_;
    std::unordered_map<std::string, std::vector<YokokuCue>> yokokuSubs_;
    std::string activeYokokuKey_;
    bool activeYokokuAudioStarted_ = false;
    double activeYokokuElapsedMs_ = 0.0;

    bool japanese_ = false;
    bool western_ = false;
    bool korean_ = false;
    ImageDimsProvider prov_{};
    AudioMixer* audio_ = nullptr;
    std::filesystem::path soundDir_;

    size_t evalErrors_ = 0;
    std::string lastEvalError_;
    size_t executedSteps_ = 0;
    uint64_t visualRev_ = 0;
    uint64_t nextTransGen_ = 0;
    std::mt19937 rng_{20130401u};
};

} // namespace heroine12
