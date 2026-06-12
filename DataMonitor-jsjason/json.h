#pragma once
#include <string>
#include <vector>
#include <map>
#include <sstream>
#include <fstream>
#include <stdexcept>
#include <cctype>

// 단순 JSON 값 구조체. Null/Bool/Integer/Double/String/Array/Object 를 하나의 타입으로 표현.
struct JsonValue {
    enum class Type { Null, Bool, Integer, Double, String, Array, Object };

    Type        type = Type::Null;
    bool        bval = false;
    int64_t     ival = 0;
    double      dval = 0.0;
    std::string sval;
    std::vector<JsonValue>              aval;   // Array
    std::map<std::string, JsonValue>    oval;   // Object (키 알파벳 정렬)

    // ── 생성자 ──────────────────────────────────────────────────────────
    JsonValue() = default;
    JsonValue(std::nullptr_t)                        : type(Type::Null)    {}
    JsonValue(bool v)                                : type(Type::Bool),    bval(v) {}
    JsonValue(int v)                                 : type(Type::Integer), ival(v) {}
    JsonValue(int64_t v)                             : type(Type::Integer), ival(v) {}
    JsonValue(double v)                              : type(Type::Double),  dval(v) {}
    JsonValue(const char* v)                         : type(Type::String),  sval(v) {}
    JsonValue(std::string v)                         : type(Type::String),  sval(std::move(v)) {}
    JsonValue(std::vector<JsonValue> v)              : type(Type::Array),   aval(std::move(v)) {}
    JsonValue(std::map<std::string, JsonValue> v)    : type(Type::Object),  oval(std::move(v)) {}

    // ── 타입 확인 ────────────────────────────────────────────────────────
    bool isNull()   const { return type == Type::Null;    }
    bool isBool()   const { return type == Type::Bool;    }
    bool isInt()    const { return type == Type::Integer; }
    bool isDouble() const { return type == Type::Double;  }
    bool isString() const { return type == Type::String;  }
    bool isArray()  const { return type == Type::Array;   }
    bool isObject() const { return type == Type::Object;  }

    // ── 값 접근 ─────────────────────────────────────────────────────────
    bool               getBool()   const { return bval; }
    int64_t            getInt()    const { return ival; }
    double             getDouble() const { return dval; }
    const std::string& getString() const { return sval; }

    bool contains(const std::string& key) const {
        return type == Type::Object && oval.count(key) > 0;
    }

    const JsonValue& at(const std::string& key) const {
        if (type != Type::Object)
            throw std::runtime_error("JsonValue is not an object");
        auto it = oval.find(key);
        if (it == oval.end())
            throw std::runtime_error("Key not found: " + key);
        return it->second;
    }

    JsonValue& operator[](const std::string& key) {
        type = Type::Object;
        return oval[key];
    }

    // ── 직렬화 ──────────────────────────────────────────────────────────
    std::string serialize(int indent = 2) const {
        std::ostringstream oss;
        serializeTo(oss, indent, 0);
        return oss.str();
    }

private:
    static std::string escape(const std::string& s) {
        std::string r;
        r.reserve(s.size());
        for (unsigned char c : s) {
            switch (c) {
            case '"':  r += "\\\""; break;
            case '\\': r += "\\\\"; break;
            case '\n': r += "\\n";  break;
            case '\r': r += "\\r";  break;
            case '\t': r += "\\t";  break;
            default:   r += c;      break;
            }
        }
        return r;
    }

    void serializeTo(std::ostringstream& oss, int indent, int depth) const {
        auto pad = [&](int d) -> std::string {
            return std::string(static_cast<size_t>(d * indent), ' ');
        };

        switch (type) {
        case Type::Null:    oss << "null";  break;
        case Type::Bool:    oss << (bval ? "true" : "false"); break;
        case Type::Integer: oss << ival;   break;
        case Type::Double:  oss << dval;   break;
        case Type::String:  oss << '"' << escape(sval) << '"'; break;

        case Type::Array:
            oss << '[';
            for (size_t i = 0; i < aval.size(); ++i) {
                if (i > 0) oss << ',';
                if (indent > 0) oss << '\n' << pad(depth + 1);
                aval[i].serializeTo(oss, indent, depth + 1);
            }
            if (indent > 0 && !aval.empty()) oss << '\n' << pad(depth);
            oss << ']';
            break;

        case Type::Object:
            oss << '{';
            {
                bool first = true;
                for (const auto& [k, v] : oval) {
                    if (!first) oss << ',';
                    first = false;
                    if (indent > 0) oss << '\n' << pad(depth + 1);
                    oss << '"' << escape(k) << '"' << (indent > 0 ? ": " : ":");
                    v.serializeTo(oss, indent, depth + 1);
                }
            }
            if (indent > 0 && !oval.empty()) oss << '\n' << pad(depth);
            oss << '}';
            break;
        }
    }
};

// ── JSON 파서 ─────────────────────────────────────────────────────────────────

class JsonParser {
    const std::string& s_;
    size_t p_ = 0;

    void ws() {
        while (p_ < s_.size() &&
               (s_[p_] == ' ' || s_[p_] == '\t' ||
                s_[p_] == '\n' || s_[p_] == '\r'))
            ++p_;
    }

    char peek() { ws(); return p_ < s_.size() ? s_[p_] : '\0'; }

    char next() {
        if (p_ >= s_.size())
            throw std::runtime_error("Unexpected end of JSON input");
        return s_[p_++];
    }

    void expect(char c) {
        char got = next();
        if (got != c)
            throw std::runtime_error(
                std::string("Expected '") + c + "' but got '" + got + "'");
    }

    std::string parseStr() {
        expect('"');
        std::string r;
        while (p_ < s_.size() && s_[p_] != '"') {
            if (s_[p_] == '\\') {
                ++p_;
                switch (next()) {
                case '"':  r += '"';  break;
                case '\\': r += '\\'; break;
                case '/':  r += '/';  break;
                case 'n':  r += '\n'; break;
                case 'r':  r += '\r'; break;
                case 't':  r += '\t'; break;
                default:   break;
                }
            }
            else {
                r += s_[p_++];
            }
        }
        expect('"');
        return r;
    }

    JsonValue parseNum() {
        ws();
        size_t start = p_;
        bool isFloat = false;
        if (p_ < s_.size() && s_[p_] == '-') ++p_;
        while (p_ < s_.size() && std::isdigit((unsigned char)s_[p_])) ++p_;
        if (p_ < s_.size() && s_[p_] == '.') {
            isFloat = true; ++p_;
            while (p_ < s_.size() && std::isdigit((unsigned char)s_[p_])) ++p_;
        }
        if (p_ < s_.size() && (s_[p_] == 'e' || s_[p_] == 'E')) {
            isFloat = true; ++p_;
            if (p_ < s_.size() && (s_[p_] == '+' || s_[p_] == '-')) ++p_;
            while (p_ < s_.size() && std::isdigit((unsigned char)s_[p_])) ++p_;
        }
        std::string n = s_.substr(start, p_ - start);
        return isFloat ? JsonValue(std::stod(n))
                       : JsonValue((int64_t)std::stoll(n));
    }

    JsonValue parseVal() {
        char c = peek();
        switch (c) {
        case '"': return parseStr();
        case '[': return parseArr();
        case '{': return parseObj();
        case 'n': p_ += 4; return JsonValue(nullptr);
        case 't': p_ += 4; return JsonValue(true);
        case 'f': p_ += 5; return JsonValue(false);
        default:
            if (c == '-' || std::isdigit((unsigned char)c)) return parseNum();
            throw std::runtime_error(std::string("Unexpected character: ") + c);
        }
    }

    JsonValue parseArr() {
        ws(); expect('[');
        std::vector<JsonValue> arr;
        if (peek() == ']') { ++p_; return arr; }
        while (true) {
            arr.push_back(parseVal());
            ws();
            char c = peek();
            if (c == ']') { ++p_; break; }
            if (c == ',') { ++p_; continue; }
            throw std::runtime_error("Expected ',' or ']' in array");
        }
        return arr;
    }

    JsonValue parseObj() {
        ws(); expect('{');
        std::map<std::string, JsonValue> obj;
        if (peek() == '}') { ++p_; return obj; }
        while (true) {
            ws();
            std::string key = parseStr();
            ws(); expect(':');
            obj[key] = parseVal();
            ws();
            char c = peek();
            if (c == '}') { ++p_; break; }
            if (c == ',') { ++p_; continue; }
            throw std::runtime_error("Expected ',' or '}' in object");
        }
        return obj;
    }

public:
    explicit JsonParser(const std::string& s) : s_(s) {}

    JsonValue parse() { return parseVal(); }

    static JsonValue fromString(const std::string& s) {
        JsonParser p(s);
        return p.parse();
    }

    // 파일이 없으면 빈 배열 반환 (초기 상태 처리)
    static JsonValue fromFile(const std::string& path) {
        std::ifstream f(path, std::ios::binary);
        if (!f.is_open()) return std::vector<JsonValue>{};

        std::string content((std::istreambuf_iterator<char>(f)),
                              std::istreambuf_iterator<char>());

        // UTF-8 BOM 제거
        if (content.size() >= 3 &&
            (unsigned char)content[0] == 0xEF &&
            (unsigned char)content[1] == 0xBB &&
            (unsigned char)content[2] == 0xBF)
            content = content.substr(3);

        return fromString(content);
    }

    static void toFile(const std::string& path, const JsonValue& val, int indent = 2) {
        std::ofstream f(path, std::ios::binary);
        if (!f.is_open())
            throw std::runtime_error("Cannot open file for writing: " + path);
        f << val.serialize(indent);
    }
};
