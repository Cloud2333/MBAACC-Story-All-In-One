#pragma once
// Heroine12 AdSphere JS-subset runtime: UTF-8/UTF-16 helpers, RFC 1321 MD5, JsVal/JsEnv, and JsParser.

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "../../../../vn_ingame/runtime/player_common.h"

namespace heroine12 {

// --- String, Number & Hash Utilities ---

inline std::wstring utf8ToWide(std::string_view s) {
    return player_common::utf8ToWide(s);
}

// The script VM indexes UTF-16 code units. Windows replaces a surrogate split
// by substr with U+FFFD when encoding to UTF-8 without WC_ERR_INVALID_CHARS.
inline std::string jsSubstr(const std::wstring& text, double start, double length) {
    const double size = static_cast<double>(text.size());
    start = std::isnan(start) ? 0.0 : std::trunc(start);
    if (start < 0) {
        start = (std::max)(0.0, size + start);
    }
    if (start >= size || std::isnan(length) || length < 1) {
        return {};
    }
    const int count = static_cast<int>((std::min)(length, size - start));
    const auto* first = text.data() + static_cast<size_t>(start);
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, first, count, nullptr, 0, nullptr, nullptr);
    if (bytes <= 0) {
        return {};
    }
    std::string result(static_cast<size_t>(bytes), '\0');
    if (!WideCharToMultiByte(CP_UTF8, 0, first, count, result.data(), bytes, nullptr, nullptr)) {
        return {};
    }
    return result;
}

inline double scriptNumberView(std::string_view text, double fallback) {
    size_t first = 0;
    size_t last = text.size();
    while (first < last && std::isspace(static_cast<unsigned char>(text[first]))) {
        ++first;
    }
    while (last > first && std::isspace(static_cast<unsigned char>(text[last - 1]))) {
        --last;
    }
    if (first == last) {
        return fallback;
    }
    const std::string_view trimmed = text.substr(first, last - first);
    size_t p = 0;
    bool neg = false;
    if (trimmed[0] == '-' || trimmed[0] == '+') {
        neg = (trimmed[0] == '-');
        p = 1;
    }
    const size_t digits = trimmed.size() - p;
    if (digits >= 1 && digits <= 9) {
        int acc = 0;
        bool allDigits = true;
        for (size_t i = p; i < trimmed.size(); ++i) {
            const unsigned char ch = static_cast<unsigned char>(trimmed[i]);
            if (ch < '0' || ch > '9') {
                allDigits = false;
                break;
            }
            acc = acc * 10 + (ch - '0');
        }
        if (allDigits) {
            return neg ? -static_cast<double>(acc) : static_cast<double>(acc);
        }
    }
    auto parseNullTerm = [fallback](const char* data, size_t len) -> double {
        char* end = nullptr;
        const double value = std::strtod(data, &end);
        if (end != data + len || !std::isfinite(value) || value < INT_MIN || value > INT_MAX) {
            return fallback;
        }
        return value;
    };
    if (trimmed.size() < 64) {
        char buf[64];
        std::memcpy(buf, trimmed.data(), trimmed.size());
        buf[trimmed.size()] = '\0';
        return parseNullTerm(buf, trimmed.size());
    }
    std::string copy(trimmed);
    return parseNullTerm(copy.c_str(), copy.size());
}

inline double scriptNumber(const std::string& text, double fallback) {
    return scriptNumberView(text, fallback);
}

inline char lowerAsciiChar(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

inline bool hasUpperAscii(std::string_view s) noexcept {
    for (char c : s) {
        if (c >= 'A' && c <= 'Z') {
            return true;
        }
    }
    return false;
}

inline bool iequalsAscii(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (lowerAsciiChar(a[i]) != lowerAsciiChar(b[i])) {
            return false;
        }
    }
    return true;
}

inline std::string toLowerAscii(std::string s) {
    for (char& c : s) {
        c = lowerAsciiChar(c);
    }
    return s;
}

inline std::string toLowerAsciiView(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        c = lowerAsciiChar(c);
    }
    return out;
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

    uint32_t a0 = 0x67452301, b0 = 0xefcdab89, c0 = 0x98badcfe, d0 = 0x10325476;
    auto processBlock = [&](const uint8_t* block) {
        uint32_t M[16];
        for (int i = 0; i < 16; ++i) {
            const size_t base = static_cast<size_t>(i) * 4;
            M[i] = static_cast<uint32_t>(block[base]) |
                   (static_cast<uint32_t>(block[base + 1]) << 8) |
                   (static_cast<uint32_t>(block[base + 2]) << 16) |
                   (static_cast<uint32_t>(block[base + 3]) << 24);
        }
        uint32_t A = a0, B = b0, C = c0, D = d0;
        for (int i = 0; i < 64; ++i) {
            uint32_t F = 0;
            int g = 0;
            if (i < 16) {
                F = (B & C) | ((~B) & D);
                g = i;
            } else if (i < 32) {
                F = (D & B) | ((~D) & C);
                g = (5 * i + 1) % 16;
            } else if (i < 48) {
                F = B ^ C ^ D;
                g = (3 * i + 5) % 16;
            } else {
                F = C ^ (B | (~D));
                g = (7 * i) % 16;
            }
            const uint32_t sum = F + A + kTable[i] + M[g];
            A = D;
            D = C;
            C = B;
            const uint32_t s = kShift[i];
            B = B + ((sum << s) | (sum >> (32 - s)));
        }
        a0 += A;
        b0 += B;
        c0 += C;
        d0 += D;
    };

    const auto* bytes = reinterpret_cast<const uint8_t*>(input.data());
    const size_t fullBytes = input.size() & ~size_t{63};
    for (size_t off = 0; off < fullBytes; off += 64) {
        processBlock(bytes + off);
    }
    uint8_t tail[128]{};
    const size_t rem = input.size() - fullBytes;
    if (rem > 0) {
        std::memcpy(tail, bytes + fullBytes, rem);
    }
    tail[rem] = 0x80;
    const size_t tailBytes = rem < 56 ? size_t{64} : size_t{128};
    const uint64_t bitLen = static_cast<uint64_t>(input.size()) * 8u;
    for (int i = 0; i < 8; ++i) {
        tail[tailBytes - 8 + static_cast<size_t>(i)] =
            static_cast<uint8_t>((bitLen >> (8 * i)) & 0xFF);
    }
    processBlock(tail);
    if (tailBytes == size_t{128}) {
        processBlock(tail + 64);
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

// --- Dynamic JS Value & Environment ---

struct JsVal {
    enum class Type { Undefined, Null, Bool, Number, String, Array, Object };
    Type type = Type::Undefined;
    bool b = false;
    double n = 0.0;
    std::string s;
    std::shared_ptr<std::vector<JsVal>> arr;
    std::shared_ptr<std::unordered_map<std::string, JsVal>> obj;

    static JsVal undef() {
        return {};
    }

    static JsVal makeNull() {
        JsVal v;
        v.type = Type::Null;
        return v;
    }

    static JsVal makeBool(bool x) {
        JsVal v;
        v.type = Type::Bool;
        v.b = x;
        return v;
    }

    static JsVal makeNum(double x) {
        JsVal v;
        v.type = Type::Number;
        v.n = x;
        return v;
    }

    static JsVal makeStr(std::string x) {
        JsVal v;
        v.type = Type::String;
        v.s = std::move(x);
        return v;
    }

    static JsVal makeArr() {
        JsVal v;
        v.type = Type::Array;
        v.arr = std::make_shared<std::vector<JsVal>>();
        return v;
    }

    static JsVal makeObj() {
        JsVal v;
        v.type = Type::Object;
        v.obj = std::make_shared<std::unordered_map<std::string, JsVal>>();
        return v;
    }

    bool isUndef() const {
        return type == Type::Undefined;
    }

    bool toBool() const {
        switch (type) {
        case Type::Undefined:
        case Type::Null:
            return false;
        case Type::Bool:
            return b;
        case Type::Number:
            return n != 0.0 && !std::isnan(n);
        case Type::String:
            return !s.empty();
        case Type::Array:
        case Type::Object:
            return true;
        }
        return false;
    }

    double toNumber() const {
        switch (type) {
        case Type::Undefined:
            return std::nan("");
        case Type::Null:
            return 0.0;
        case Type::Bool:
            return b ? 1.0 : 0.0;
        case Type::Number:
            return n;
        case Type::String: {
            size_t first = 0, last = s.size();
            while (first < last && std::isspace(static_cast<unsigned char>(s[first]))) {
                ++first;
            }
            while (last > first && std::isspace(static_cast<unsigned char>(s[last - 1]))) {
                --last;
            }
            if (first == last) {
                return 0.0;
            }
            char* end = nullptr;
            const double val = std::strtod(s.c_str() + first, &end);
            return end == s.c_str() + last ? val : std::nan("");
        }
        default:
            return std::nan("");
        }
    }

    std::string toString() const {
        switch (type) {
        case Type::Undefined:
            return "undefined";
        case Type::Null:
            return "null";
        case Type::Bool:
            return b ? "true" : "false";
        case Type::Number: {
            if (std::isnan(n)) {
                return "NaN";
            }
            if (std::floor(n) == n && std::fabs(n) < 1e15) {
                return std::to_string(static_cast<long long>(n));
            }
            std::ostringstream oss;
            oss << n;
            return oss.str();
        }
        case Type::String:
            return s;
        case Type::Array:
            return "[Array]";
        case Type::Object:
            return "[Object]";
        }
        return {};
    }

    std::string typeOfStr() const {
        switch (type) {
        case Type::Undefined:
            return "undefined";
        case Type::Null:
            return "object";
        case Type::Bool:
            return "boolean";
        case Type::Number:
            return "number";
        case Type::String:
            return "string";
        case Type::Array:
        case Type::Object:
            return "object";
        }
        return "undefined";
    }

    static bool looseEqual(const JsVal& a, const JsVal& b) {
        if (a.type == b.type) {
            switch (a.type) {
            case Type::Undefined:
            case Type::Null:
                return true;
            case Type::Bool:
                return a.b == b.b;
            case Type::Number:
                return a.n == b.n;
            case Type::String:
                return a.s == b.s;
            case Type::Array:
                return a.arr == b.arr;
            case Type::Object:
                return a.obj == b.obj;
            }
        }
        if ((a.type == Type::Undefined && b.type == Type::Null) ||
            (a.type == Type::Null && b.type == Type::Undefined)) {
            return true;
        }
        if (a.type == Type::Undefined || b.type == Type::Undefined || a.type == Type::Null ||
            b.type == Type::Null) {
            return false;
        }
        if (a.type == Type::Number || b.type == Type::Number || a.type == Type::Bool ||
            b.type == Type::Bool) {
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

// --- Recursive-Descent Expression & Statement Evaluator ---

class JsParser {
  public:
    JsParser(const std::string& src, JsEnv& env) : src_(src), env_(env) {}

    JsVal evalProgram(bool* ok = nullptr) try {
        JsVal last = JsVal::undef();
        skipWs();
        while (pos_ < src_.size() && !error_) {
            if (peek() == ';') {
                ++pos_;
                skipWs();
                continue;
            }
            last = parseStatement();
            skipWs();
            if (pos_ < src_.size() && peek() == ';') {
                ++pos_;
                skipWs();
            }
        }
        if (ok) {
            *ok = !error_;
        }
        return last;
    } catch (DepthExceeded) {

        tooDeep_ = true;
        fail("script nesting limit");
        if (ok) {
            *ok = false;
        }
        return JsVal::undef();
    }

    bool tooDeep() const {
        return tooDeep_;
    }

    const std::string& errorMessage() const {
        return errorMsg_;
    }

  private:
    // Cover all recursion cycles, including skipped if statements and unary chains.
    struct DepthExceeded {};

    struct DepthGuard {
        unsigned& depth;

        explicit DepthGuard(unsigned& value) : depth(value) {
            if (depth >= 64) {
                throw DepthExceeded{};
            }
            ++depth;
        }

        ~DepthGuard() {
            --depth;
        }
    };

    unsigned depth_ = 0;
    bool tooDeep_ = false;

    // Zero-allocation tagged LValue avoiding per-literal/property std::function heap traffic.
    struct LValue {
        enum class Kind { Undef, RValue, EnvVar, ObjProp, ArrElem };
        Kind kind = Kind::Undef;
        JsVal val;
        JsVal* envSlot = nullptr;
        std::optional<size_t> arrIdx;

        bool assignable() const noexcept {
            return kind == Kind::EnvVar || kind == Kind::ObjProp || kind == Kind::ArrElem;
        }

        JsVal get() const {
            switch (kind) {
            case Kind::Undef:
                return JsVal::undef();
            case Kind::RValue:
                return val;
            case Kind::EnvVar:
                return *envSlot;
            case Kind::ObjProp: {
                auto it = val.obj->find(val.s);
                return it != val.obj->end() ? it->second : JsVal::undef();
            }
            case Kind::ArrElem:
                return arrIdx && *arrIdx < val.arr->size() ? (*val.arr)[*arrIdx] : JsVal::undef();
            }
            return JsVal::undef();
        }

        JsVal take() {
            if (kind == Kind::RValue) {
                return std::move(val);
            }
            return get();
        }

        void set(const JsVal& v) const {
            switch (kind) {
            case Kind::EnvVar:
                *envSlot = v;
                break;
            case Kind::ObjProp:
                (*val.obj)[val.s] = v;
                break;
            case Kind::ArrElem:
                if (arrIdx) {
                    if (*arrIdx >= val.arr->size()) {
                        val.arr->resize(*arrIdx + 1);
                    }
                    (*val.arr)[*arrIdx] = v;
                }
                break;
            case Kind::Undef:
            case Kind::RValue:
                break;
            }
        }
    };

    static LValue makeRValue(JsVal v) {
        LValue lv;
        lv.kind = LValue::Kind::RValue;
        lv.val = std::move(v);
        return lv;
    }

    static LValue makeUndefLValue() {
        return {};
    }

    static LValue makeObjPropLValue(std::shared_ptr<std::unordered_map<std::string, JsVal>> objPtr,
                                    std::string key) {
        LValue lv;
        lv.kind = LValue::Kind::ObjProp;
        lv.val.obj = std::move(objPtr);
        lv.val.s = std::move(key);
        return lv;
    }

    static LValue makeArrElemLValue(std::shared_ptr<std::vector<JsVal>> arrPtr,
                                    std::optional<size_t> idx) {
        LValue lv;
        lv.kind = LValue::Kind::ArrElem;
        lv.val.arr = std::move(arrPtr);
        lv.arrIdx = idx;
        return lv;
    }

    static LValue makeEnvVarLValue(JsVal& slot) {
        LValue lv;
        lv.kind = LValue::Kind::EnvVar;
        lv.envSlot = &slot;
        return lv;
    }

    // --- Lexing & Branch Skipping ---

    static bool isAsciiSpace(char c) noexcept {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    }

    char peek(size_t offset = 0) const {
        return (pos_ + offset < src_.size()) ? src_[pos_ + offset] : '\0';
    }

    void skipWsAt(size_t& cursor) const {
        while (cursor < src_.size() && isAsciiSpace(src_[cursor])) {
            ++cursor;
        }
    }

    void skipWs() {
        skipWsAt(pos_);
    }

    bool match(char ch) {
        skipWs();
        if (pos_ < src_.size() && src_[pos_] == ch) {
            ++pos_;
            return true;
        }
        return false;
    }

    bool matchKeyword(std::string_view kw) {
        skipWs();
        const size_t len = kw.size();
        if (pos_ + len <= src_.size() && src_.compare(pos_, len, kw.data(), len) == 0) {
            const unsigned char next =
                pos_ + len < src_.size() ? static_cast<unsigned char>(src_[pos_ + len]) : 0;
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
        if (!error_) {
            error_ = true;
            errorMsg_ = msg + " at pos " + std::to_string(pos_) + " in: " + src_;
        }
    }

    std::string_view parseIdentView() {
        skipWs();
        const size_t start = pos_;
        if (pos_ < src_.size() && isIdentStart(static_cast<unsigned char>(src_[pos_]))) {
            ++pos_;
            while (pos_ < src_.size() && isIdentCont(static_cast<unsigned char>(src_[pos_]))) {
                ++pos_;
            }
        }
        return std::string_view(src_.data() + start, pos_ - start);
    }

    // --- Statements & Control Flow ---

    JsVal parseStatement() {
        DepthGuard guard(depth_);
        skipWs();
        if (matchKeyword("if")) {
            if (!match('(')) {
                fail("expected '(' after if");
                return JsVal::undef();
            }
            const JsVal cond = parseComma();
            if (!match(')')) {
                fail("expected ')' after if cond");
                return JsVal::undef();
            }
            JsVal res = JsVal::undef();
            if (cond.toBool()) {
                res = parseBlockOrStmt(true);
                skipWs();
                if (matchKeyword("else")) {
                    parseBlockOrStmt(false);
                }
            } else {
                parseBlockOrStmt(false);
                skipWs();
                if (matchKeyword("else")) {
                    res = parseBlockOrStmt(true);
                }
            }
            return res;
        }
        if (peek() == '{') {
            return parseBlockOrStmt(true);
        }
        if (peek() == ';') {
            return JsVal::undef();
        }
        return parseComma();
    }

    JsVal parseBlockOrStmt(bool execute) {
        skipWs();
        if (!execute) {
            skipStmtSyntax();
            return JsVal::undef();
        }
        if (match('{')) {
            JsVal last = JsVal::undef();
            skipWs();
            while (pos_ < src_.size() && peek() != '}' && !error_) {
                if (peek() == ';') {
                    ++pos_;
                    skipWs();
                    continue;
                }
                last = parseStatement();
                skipWs();
                if (peek() == ';') {
                    ++pos_;
                    skipWs();
                }
            }
            if (!match('}')) {
                fail("expected '}'");
            }
            return last;
        }
        JsVal res = parseStatement();
        skipWs();
        if (peek() == ';') {
            ++pos_;
        }
        return res;
    }

    bool skipBalanced(size_t& cursor, char openCh, char closeCh) const {
        int depth = 0;
        while (cursor < src_.size()) {
            const char c = src_[cursor++];
            if (c == '\'' || c == '"') {
                skipStringBody(cursor, c);
            } else if (c == openCh) {
                ++depth;
            } else if (c == closeCh && --depth == 0) {
                return true;
            }
        }
        return depth == 0;
    }

    void skipStmtSyntax() {
        DepthGuard guard(depth_);
        skipWs();
        if (matchKeyword("if")) {
            skipWs();
            if (peek() == '(') {
                skipBalanced(pos_, '(', ')');
            }
            skipStmtSyntax();
            skipWs();
            if (matchKeyword("else")) {
                skipStmtSyntax();
            }
            return;
        }
        if (peek() == '{') {
            skipBalanced(pos_, '{', '}');
            return;
        }
        skipBranch(Stop::Statement);
    }

    enum class Stop { Statement, Ternary, Or, And };

    // Consume skipped syntax without evaluating it. The caller still owns its
    // closing delimiter, except for the semicolon of an entire statement.
    void skipBranch(Stop stop) {
        int paren = 0, brack = 0, brace = 0, questions = 0;
        while (pos_ < src_.size()) {
            const char c = src_[pos_];
            if (c == '\'' || c == '"') {
                ++pos_;
                skipStringBody(pos_, c);
                continue;
            }
            if (c == '(') {
                ++paren;
            } else if (c == ')') {
                if (!paren) {
                    break;
                }
                --paren;
            } else if (c == '[') {
                ++brack;
            } else if (c == ']') {
                if (!brack) {
                    break;
                }
                --brack;
            } else if (c == '{') {
                ++brace;
            } else if (c == '}') {
                if (brace) {
                    --brace;
                } else if (stop != Stop::Statement || (!paren && !brack)) {
                    break;
                }
            } else if (!paren && !brack && !brace) {
                if (c == ';') {
                    if (stop == Stop::Statement) {
                        ++pos_;
                    }
                    break;
                }
                if (stop != Stop::Statement && c == ',') {
                    break;
                }
                if (stop == Stop::Ternary) {
                    if (c == '?') {
                        ++questions;
                    }
                    if (c == ':') {
                        if (!questions) {
                            break;
                        }
                        --questions;
                    }
                } else if (stop != Stop::Statement) {
                    if (c == '?' || c == ':' || (c == '|' && peek(1) == '|')) {
                        break;
                    }
                    if (stop == Stop::And && c == '&' && peek(1) == '&') {
                        break;
                    }
                }
            }
            ++pos_;
        }
    }

    void skipStringBody(size_t& cursor, char quote) const {
        while (cursor < src_.size()) {
            const char c = src_[cursor++];
            if (c == '\\' && cursor < src_.size()) {
                ++cursor;
                continue;
            }
            if (c == quote) {
                break;
            }
        }
    }

    // --- Expressions (Precedence Climbing) ---

    JsVal parseComma() {
        JsVal v = parseAssign();
        while (!error_) {
            skipWs();
            if (peek() == ',') {
                ++pos_;
                v = parseAssign();
            } else {
                break;
            }
        }
        return v;
    }

    bool hasAssignAfterLhs() const {
        size_t p = pos_;
        skipWsAt(p);
        if (p >= src_.size() || !isIdentStart(static_cast<unsigned char>(src_[p]))) {
            return false;
        }
        const size_t idStart = p;
        ++p;
        while (p < src_.size() && isIdentCont(static_cast<unsigned char>(src_[p]))) {
            ++p;
        }
        const std::string_view firstId(src_.data() + idStart, p - idStart);
        if (firstId == "typeof" || firstId == "void" || firstId == "true" || firstId == "false" ||
            firstId == "null" || firstId == "undefined" || firstId == "if" || firstId == "else") {
            return false;
        }
        while (p < src_.size()) {
            skipWsAt(p);
            if (p < src_.size() && src_[p] == '.') {
                ++p;
                skipWsAt(p);
                if (p >= src_.size() || !isIdentStart(static_cast<unsigned char>(src_[p]))) {
                    return false;
                }
                ++p;
                while (p < src_.size() && isIdentCont(static_cast<unsigned char>(src_[p]))) {
                    ++p;
                }
            } else if (p < src_.size() && src_[p] == '[') {
                if (!skipBalanced(p, '[', ']')) {
                    return false;
                }
            } else {
                break;
            }
        }
        skipWsAt(p);
        if (p >= src_.size()) {
            return false;
        }
        const char c0 = src_[p];
        const char c1 = (p + 1 < src_.size()) ? src_[p + 1] : '\0';
        if (c0 == '=' && c1 != '=') {
            return true;
        }
        if ((c0 == '+' || c0 == '-' || c0 == '*' || c0 == '/') && c1 == '=') {
            return true;
        }
        return false;
    }

    JsVal parseAssign() {
        DepthGuard guard(depth_);
        if (hasAssignAfterLhs()) {
            LValue lhs = parsePostfixLVal();
            skipWs();
            if (!lhs.assignable()) {
                fail("invalid assignment target");
                return JsVal::undef();
            }
            if (pos_ < src_.size()) {
                const char op = peek();
                if (op == '=' && peek(1) != '=') {
                    ++pos_;
                    JsVal rhs = parseAssign();
                    if (!error_) {
                        lhs.set(rhs);
                    }
                    return rhs;
                }
                if ((op == '+' || op == '-' || op == '*' || op == '/') && peek(1) == '=') {
                    pos_ += 2;
                    JsVal rhs = parseAssign();
                    if (error_) {
                        return JsVal::undef();
                    }
                    JsVal cur = lhs.get();
                    JsVal res;
                    if (op == '+') {
                        res = (cur.type == JsVal::Type::String || rhs.type == JsVal::Type::String)
                                  ? JsVal::makeStr(cur.toString() + rhs.toString())
                                  : JsVal::makeNum(cur.toNumber() + rhs.toNumber());
                    } else if (op == '-') {
                        res = JsVal::makeNum(cur.toNumber() - rhs.toNumber());
                    } else if (op == '*') {
                        res = JsVal::makeNum(cur.toNumber() * rhs.toNumber());
                    } else {
                        const double r = rhs.toNumber();
                        res = JsVal::makeNum(r != 0.0 ? cur.toNumber() / r : 0.0);
                    }
                    lhs.set(res);
                    return res;
                }
            }
            return lhs.take();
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
                if (!match(':')) {
                    fail("expected ':' in ternary");
                    return JsVal::undef();
                }
                skipBranch(Stop::Ternary);
                return t;
            } else {
                skipBranch(Stop::Ternary);
                if (!match(':')) {
                    fail("expected ':' in ternary");
                    return JsVal::undef();
                }
                return parseAssign();
            }
        }
        return cond;
    }

    JsVal parseOr() {
        JsVal left = parseAnd();
        while (!error_) {
            skipWs();
            if (peek() == '|' && peek(1) == '|') {
                pos_ += 2;
                if (left.toBool()) {
                    skipBranch(Stop::Or);
                } else {
                    left = parseAnd();
                }
            } else {
                break;
            }
        }
        return left;
    }

    JsVal parseAnd() {
        JsVal left = parseEquality();
        while (!error_) {
            skipWs();
            if (peek() == '&' && peek(1) == '&') {
                pos_ += 2;
                if (!left.toBool()) {
                    skipBranch(Stop::And);
                } else {
                    left = parseEquality();
                }
            } else {
                break;
            }
        }
        return left;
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
                left =
                    JsVal::makeBool(!(left.type == right.type && JsVal::looseEqual(left, right)));
            } else if (peek() == '=' && peek(1) == '=') {
                pos_ += 2;
                JsVal right = parseRelational();
                left = JsVal::makeBool(JsVal::looseEqual(left, right));
            } else if (peek() == '!' && peek(1) == '=') {
                pos_ += 2;
                JsVal right = parseRelational();
                left = JsVal::makeBool(!JsVal::looseEqual(left, right));
            } else {
                break;
            }
        }
        return left;
    }

    static std::optional<size_t> arrayIndex(const JsVal& key) {
        constexpr size_t maxElements = 65536;
        const double index = key.toNumber();
        if (!std::isfinite(index) || index < 0 || index >= maxElements ||
            std::trunc(index) != index) {
            return std::nullopt;
        }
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
                bool found = false;
                if (right.type == JsVal::Type::Object && right.obj) {
                    found = right.obj->find(left.toString()) != right.obj->end();
                } else if (right.type == JsVal::Type::Array && right.arr) {
                    const auto idx = arrayIndex(left);
                    found = idx && *idx < right.arr->size();
                }
                left = JsVal::makeBool(found);
            } else {
                break;
            }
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
            } else {
                break;
            }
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
            } else {
                break;
            }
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
        if ((peek() == '+' && peek(1) == '+') || (peek() == '-' && peek(1) == '-')) {
            const double delta = (peek() == '+') ? 1.0 : -1.0;
            pos_ += 2;
            LValue lv = parsePostfixLVal();
            const double nv = lv.get().toNumber() + delta;
            if (!error_ && lv.assignable()) {
                lv.set(JsVal::makeNum(nv));
            }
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
        return parsePostfixLVal().take();
    }

    // --- Postfix & Primary Expressions ---

    std::vector<JsVal> parseArgList(const char* closeErr) {
        std::vector<JsVal> args;
        skipWs();
        while (pos_ < src_.size() && peek() != ')' && !error_) {
            args.push_back(parseAssign());
            skipWs();
            if (peek() == ',') {
                ++pos_;
                skipWs();
            } else {
                break;
            }
        }
        if (!match(')')) {
            fail(closeErr);
        }
        return args;
    }

    LValue parsePostfixLVal() {
        LValue lv = parsePrimaryLVal();
        while (!error_) {
            skipWs();
            if (peek() == '.') {
                ++pos_;
                const std::string_view prop = parseIdentView();
                if (prop.empty()) {
                    fail("expected property name");
                    break;
                }
                JsVal base = lv.take();
                if (prop == "substr" || prop == "floor") {
                    skipWs();
                    if (match('(')) {
                        const auto args = parseArgList("expected ')' in method call");
                        JsVal res = JsVal::undef();
                        if (prop == "substr") {
                            const auto s = utf8ToWide(base.toString());
                            const double start = args.empty() ? 0.0 : args[0].toNumber();
                            const double length =
                                args.size() < 2 || args[1].type == JsVal::Type::Undefined
                                    ? static_cast<double>(s.size())
                                    : args[1].toNumber();
                            res = JsVal::makeStr(jsSubstr(s, start, length));
                        } else if (prop == "floor") {
                            res =
                                JsVal::makeNum(args.empty() ? 0.0 : std::floor(args[0].toNumber()));
                        }
                        lv = makeRValue(std::move(res));
                        continue;
                    }
                }
                if (prop == "length") {
                    JsVal res = JsVal::makeNum(0);
                    if (base.type == JsVal::Type::Array && base.arr) {
                        res = JsVal::makeNum(static_cast<double>(base.arr->size()));
                    } else if (base.type == JsVal::Type::String) {
                        res = JsVal::makeNum(static_cast<double>(utf8ToWide(base.s).size()));
                    }
                    lv = makeRValue(std::move(res));
                    continue;
                }
                if (base.type == JsVal::Type::Object && base.obj) {
                    lv = makeObjPropLValue(std::move(base.obj), std::string(prop));
                } else {
                    lv = makeUndefLValue();
                }
            } else if (peek() == '[') {
                ++pos_;
                JsVal keyVal = parseComma();
                if (!match(']')) {
                    fail("expected ']'");
                }
                JsVal base = lv.take();
                if (base.type == JsVal::Type::Array && base.arr) {
                    lv = makeArrElemLValue(std::move(base.arr), arrayIndex(keyVal));
                } else if (base.type == JsVal::Type::Object && base.obj) {
                    lv = makeObjPropLValue(std::move(base.obj), keyVal.toString());
                } else {
                    lv = makeUndefLValue();
                }
            } else if ((peek() == '+' && peek(1) == '+') || (peek() == '-' && peek(1) == '-')) {
                const double delta = (peek() == '+') ? 1.0 : -1.0;
                pos_ += 2;
                const double oldVal = lv.get().toNumber();
                if (lv.assignable()) {
                    lv.set(JsVal::makeNum(oldVal + delta));
                }
                lv = makeRValue(JsVal::makeNum(oldVal));
            } else {
                break;
            }
        }
        return lv;
    }

    LValue parsePrimaryLVal() {
        skipWs();
        if (pos_ >= src_.size()) {
            fail("unexpected end of expression");
            return makeUndefLValue();
        }
        const char c = peek();
        if (c == '(') {
            ++pos_;
            JsVal v = parseComma();
            if (!match(')')) {
                fail("expected ')'");
            }
            return makeRValue(std::move(v));
        }
        if (c == '\'' || c == '"') {
            ++pos_;
            std::string s;
            bool closed = false;
            while (pos_ < src_.size()) {
                const char ch = src_[pos_++];
                if (ch == '\\' && pos_ < src_.size()) {
                    const char esc = src_[pos_++];
                    if (esc == 'n') {
                        s.push_back('\n');
                    } else if (esc == 'r') {
                        s.push_back('\r');
                    } else if (esc == 't') {
                        s.push_back('\t');
                    } else {
                        s.push_back(esc);
                    }
                } else if (ch == c) {
                    closed = true;
                    break;
                } else {
                    s.push_back(ch);
                }
            }
            if (!closed) {
                fail("unterminated string");
            }
            return makeRValue(JsVal::makeStr(std::move(s)));
        }
        if (std::isdigit(static_cast<unsigned char>(c)) ||
            (c == '.' && std::isdigit(static_cast<unsigned char>(peek(1))))) {
            const size_t start = pos_;
            bool hasDot = false;
            uint64_t intVal = 0;
            while (pos_ < src_.size()) {
                const unsigned char ch = static_cast<unsigned char>(src_[pos_]);
                if (ch >= '0' && ch <= '9') {
                    if (!hasDot && pos_ - start < 15) {
                        intVal = intVal * 10u + static_cast<uint64_t>(ch - '0');
                    }
                    ++pos_;
                } else if (ch == '.') {
                    hasDot = true;
                    ++pos_;
                } else {
                    break;
                }
            }
            const size_t len = pos_ - start;
            double num = 0.0;
            if (!hasDot && len <= 15) {
                num = static_cast<double>(intVal);
            } else if (len < 64) {
                char buf[64];
                std::memcpy(buf, src_.data() + start, len);
                buf[len] = '\0';
                num = std::strtod(buf, nullptr);
            } else {
                num = std::strtod(src_.substr(start, len).c_str(), nullptr);
            }
            return makeRValue(JsVal::makeNum(num));
        }
        if (c == '[') {
            ++pos_;
            JsVal arr = JsVal::makeArr();
            skipWs();
            while (pos_ < src_.size() && peek() != ']' && !error_) {
                arr.arr->push_back(parseAssign());
                skipWs();
                if (peek() == ',') {
                    ++pos_;
                    skipWs();
                } else {
                    break;
                }
            }
            if (!match(']')) {
                fail("expected ']' in array literal");
            }
            return makeRValue(std::move(arr));
        }
        if (c == '{') {
            ++pos_;
            JsVal obj = JsVal::makeObj();
            skipWs();
            while (pos_ < src_.size() && peek() != '}' && !error_) {
                std::string k;
                if (peek() == '\'' || peek() == '"') {
                    k = parsePrimaryLVal().take().toString();
                } else {
                    k = std::string(parseIdentView());
                }
                if (!match(':')) {
                    fail("expected ':' in object literal");
                    break;
                }
                (*obj.obj)[k] = parseAssign();
                skipWs();
                if (peek() == ',') {
                    ++pos_;
                    skipWs();
                } else {
                    break;
                }
            }
            if (!match('}')) {
                fail("expected '}' in object literal");
            }
            return makeRValue(std::move(obj));
        }
        const std::string_view id = parseIdentView();
        if (id.empty()) {
            fail(std::string("unexpected char '") + c + "'");
            return makeUndefLValue();
        }
        if (id == "true") {
            return makeRValue(JsVal::makeBool(true));
        }
        if (id == "false") {
            return makeRValue(JsVal::makeBool(false));
        }
        if (id == "undefined") {
            return makeUndefLValue();
        }
        if (id == "null") {
            return makeRValue(JsVal::makeNull());
        }
        if (id == "tf") {
            return makeEnvVarLValue(env_.tf);
        }
        if (id == "mp") {
            return makeEnvVarLValue(env_.mp);
        }
        if (id == "f") {
            return makeEnvVarLValue(env_.f);
        }
        if (id == "sf") {
            return makeEnvVarLValue(env_.sf);
        }
        if (id == "browser") {
            return makeRValue(env_.browser);
        }
        if (id == "Math") {
            return makeRValue(JsVal::makeObj());
        }
        // Built-in functions: Number(x), _hexhash(x)
        skipWs();
        if (peek() == '(') {
            ++pos_;
            const auto args = parseArgList("expected ')' in function call");
            JsVal res = JsVal::undef();
            if (id == "Number") {
                res = JsVal::makeNum(args.empty() ? 0.0 : args[0].toNumber());
            } else if (id == "_hexhash") {
                res = JsVal::makeStr(args.empty() ? "" : md5Hex(args[0].toString()));
            } else {
                fail("unknown function: " + std::string(id));
            }
            return makeRValue(std::move(res));
        }
        return makeUndefLValue();
    }

    const std::string& src_;
    JsEnv& env_;
    size_t pos_ = 0;
    bool error_ = false;
    std::string errorMsg_;
};

} // namespace heroine12
