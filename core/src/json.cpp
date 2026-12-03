#include "pd/json.h"

#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>

namespace pd::json {

namespace detail {

class Parser {
public:
    explicit Parser(const std::string& text) : t_(text) {}

    Value document() {
        if (t_.compare(0, 3, "\xEF\xBB\xBF") == 0) p_ = 3;  // UTF-8 BOM
        skipWs();
        Value v = value(0);
        skipWs();
        if (p_ != t_.size()) fail("unexpected text after the value");
        return v;
    }

private:
    const std::string& t_;
    std::size_t p_ = 0;

    [[noreturn]] void fail(const std::string& msg) const {
        int line = 1, col = 1;
        for (std::size_t i = 0; i < p_ && i < t_.size(); ++i) {
            if (t_[i] == '\n') {
                ++line;
                col = 1;
            } else if ((static_cast<unsigned char>(t_[i]) & 0xC0) != 0x80) {
                ++col;
            }
        }
        throw Error("JSON line " + std::to_string(line) + ", column " + std::to_string(col) + ": " + msg);
    }

    bool atEnd() const { return p_ >= t_.size(); }
    char peek() const { return atEnd() ? '\0' : t_[p_]; }

    void skipWs() {
        while (!atEnd() && (t_[p_] == ' ' || t_[p_] == '\t' || t_[p_] == '\n' || t_[p_] == '\r')) ++p_;
    }

    void expect(char c) {
        if (peek() != c) fail(std::string("expected '") + c + "'");
        ++p_;
    }

    Value value(int depth) {
        if (depth > 200) fail("nesting too deep");
        switch (peek()) {
            case '{': return object(depth);
            case '[': return array(depth);
            case '"': {
                Value v;
                v.type_ = Value::Type::String;
                v.string_ = string();
                return v;
            }
            case 't': return literal("true", Value::Type::Bool, true);
            case 'f': return literal("false", Value::Type::Bool, false);
            case 'n': return literal("null", Value::Type::Null, false);
            default: return number();
        }
    }

    Value literal(const char* word, Value::Type type, bool b) {
        std::string w(word);
        if (t_.compare(p_, w.size(), w) != 0) fail("unknown literal");
        p_ += w.size();
        Value v;
        v.type_ = type;
        v.bool_ = b;
        return v;
    }

    Value object(int depth) {
        Value v;
        v.type_ = Value::Type::Object;
        expect('{');
        skipWs();
        if (peek() == '}') {
            ++p_;
            return v;
        }
        for (;;) {
            skipWs();
            if (peek() != '"') fail("expected a key string");
            std::string key = string();
            for (const Member& m : v.members_)
                if (m.key == key) fail("duplicate key \"" + key + "\"");
            skipWs();
            expect(':');
            skipWs();
            Value item = value(depth + 1);
            v.members_.push_back(Member{std::move(key), std::move(item)});
            skipWs();
            if (peek() == ',') {
                ++p_;
                continue;
            }
            expect('}');
            return v;
        }
    }

    Value array(int depth) {
        Value v;
        v.type_ = Value::Type::Array;
        expect('[');
        skipWs();
        if (peek() == ']') {
            ++p_;
            return v;
        }
        for (;;) {
            skipWs();
            v.items_.push_back(value(depth + 1));
            skipWs();
            if (peek() == ',') {
                ++p_;
                continue;
            }
            expect(']');
            return v;
        }
    }

    unsigned hex4() {
        if (p_ + 4 > t_.size()) fail("short \\u escape");
        unsigned code = 0;
        for (int i = 0; i < 4; ++i) {
            char c = t_[p_++];
            code <<= 4;
            if (c >= '0' && c <= '9') code |= static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f') code |= static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') code |= static_cast<unsigned>(c - 'A' + 10);
            else fail("bad \\u escape");
        }
        return code;
    }

    static void appendUtf8(std::string& out, unsigned cp) {
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }

    std::string string() {
        expect('"');
        std::string out;
        for (;;) {
            if (atEnd()) fail("unterminated string");
            char c = t_[p_++];
            if (c == '"') return out;
            if (static_cast<unsigned char>(c) < 0x20) fail("control character in a string");
            if (c != '\\') {
                out += c;
                continue;
            }
            if (atEnd()) fail("unterminated escape");
            char e = t_[p_++];
            switch (e) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    unsigned cp = hex4();
                    if (cp >= 0xD800 && cp <= 0xDBFF) {
                        if (t_.compare(p_, 2, "\\u") != 0) fail("lone surrogate");
                        p_ += 2;
                        unsigned lo = hex4();
                        if (lo < 0xDC00 || lo > 0xDFFF) fail("bad surrogate pair");
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                        fail("lone surrogate");
                    }
                    appendUtf8(out, cp);
                    break;
                }
                default: fail("unknown escape");
            }
        }
    }

    Value number() {
        std::size_t start = p_;
        auto digits = [&] {
            std::size_t s = p_;
            while (!atEnd() && t_[p_] >= '0' && t_[p_] <= '9') ++p_;
            return p_ > s;
        };
        if (peek() == '-') ++p_;
        if (peek() == '0') {
            ++p_;
        } else if (!digits()) {
            fail("unexpected character");
        }
        if (peek() == '.') {
            ++p_;
            if (!digits()) fail("digits expected after '.'");
        }
        if (peek() == 'e' || peek() == 'E') {
            ++p_;
            if (peek() == '+' || peek() == '-') ++p_;
            if (!digits()) fail("digits expected in the exponent");
        }
        std::istringstream in(t_.substr(start, p_ - start));
        in.imbue(std::locale::classic());
        double d = 0.0;
        in >> d;
        if (in.fail() || !std::isfinite(d)) fail("bad number");
        Value v;
        v.type_ = Value::Type::Number;
        v.number_ = d;
        return v;
    }
};

}  // namespace detail

Value Value::parse(const std::string& text) {
    return detail::Parser(text).document();
}

Value::Value(bool b) : type_(Type::Bool), bool_(b) {}
Value::Value(int n) : type_(Type::Number), number_(n) {}
Value::Value(double n) : type_(Type::Number), number_(n) {
    if (!std::isfinite(n)) throw Error("JSON: number is not finite");
}
Value::Value(const char* s) : type_(Type::String), string_(s) {}
Value::Value(std::string s) : type_(Type::String), string_(std::move(s)) {}

Value Value::array() {
    Value v;
    v.type_ = Type::Array;
    return v;
}

Value Value::object() {
    Value v;
    v.type_ = Type::Object;
    return v;
}

Value& Value::push(Value v) {
    if (type_ != Type::Array) throw Error("JSON: push() on a non-array");
    items_.push_back(std::move(v));
    return items_.back();
}

Value& Value::set(const std::string& key, Value v) {
    if (type_ != Type::Object) throw Error("JSON: set() on a non-object");
    for (Member& m : members_)
        if (m.key == key) {
            m.value = std::move(v);
            return m.value;
        }
    members_.push_back(Member{key, std::move(v)});
    return members_.back().value;
}

namespace {

std::string numberText(double d) {
    if (d == std::floor(d) && std::fabs(d) < 1e15) {
        std::ostringstream os;
        os.imbue(std::locale::classic());
        os << static_cast<long long>(d);
        return os.str();
    }
    for (int p = 1; p <= 17; ++p) {
        std::ostringstream os;
        os.imbue(std::locale::classic());
        os << std::setprecision(p) << d;
        std::istringstream in(os.str());
        in.imbue(std::locale::classic());
        double back = 0;
        in >> back;
        if (back == d) return os.str();
    }
    return "0";
}

void quote(std::string& out, const std::string& s) {
    out += '"';
    for (char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    static const char* hex = "0123456789abcdef";
                    out += "\\u00";
                    out += hex[(c >> 4) & 0xF];
                    out += hex[c & 0xF];
                } else {
                    out += c;
                }
        }
    }
    out += '"';
}

bool isScalar(const Value& v) {
    return !v.isArray() && !v.isObject();
}

void write(std::string& out, const Value& v, int indent, int level) {
    switch (v.type()) {
        case Value::Type::Null: out += "null"; return;
        case Value::Type::Bool: out += v.asBool() ? "true" : "false"; return;
        case Value::Type::Number: out += numberText(v.asNumber()); return;
        case Value::Type::String: quote(out, v.asString()); return;
        case Value::Type::Array:
        case Value::Type::Object: break;
    }
    const bool arr = v.isArray();
    const std::size_t n = arr ? v.items().size() : v.members().size();
    if (n == 0) {
        out += arr ? "[]" : "{}";
        return;
    }
    bool flat = true;
    for (std::size_t i = 0; i < n; ++i) flat = flat && isScalar(arr ? v.items()[i] : v.members()[i].value);
    const std::string pad(static_cast<std::size_t>(indent * (level + 1)), ' ');
    out += arr ? '[' : '{';
    for (std::size_t i = 0; i < n; ++i) {
        if (i) out += flat ? ", " : ",";
        if (!flat) out += "\n" + pad;
        if (!arr) {
            quote(out, v.members()[i].key);
            out += ": ";
        }
        write(out, arr ? v.items()[i] : v.members()[i].value, indent, level + 1);
    }
    if (!flat) out += "\n" + std::string(static_cast<std::size_t>(indent * level), ' ');
    out += arr ? ']' : '}';
}

}  // namespace

std::string Value::dump(int indent) const {
    std::string out;
    write(out, *this, indent, 0);
    out += '\n';
    return out;
}

namespace {
const char* typeName(Value::Type t) {
    switch (t) {
        case Value::Type::Null: return "null";
        case Value::Type::Bool: return "bool";
        case Value::Type::Number: return "number";
        case Value::Type::String: return "string";
        case Value::Type::Array: return "array";
        case Value::Type::Object: return "object";
    }
    return "?";
}

[[noreturn]] void typeError(Value::Type want, Value::Type got) {
    throw Error(std::string("JSON: expected ") + typeName(want) + ", got " + typeName(got));
}
}  // namespace

bool Value::asBool() const {
    if (type_ != Type::Bool) typeError(Type::Bool, type_);
    return bool_;
}

double Value::asNumber() const {
    if (type_ != Type::Number) typeError(Type::Number, type_);
    return number_;
}

int Value::asInt() const {
    double d = asNumber();
    if (d != std::floor(d) || std::fabs(d) > 2e9) throw Error("JSON: expected an integer");
    return static_cast<int>(d);
}

const std::string& Value::asString() const {
    if (type_ != Type::String) typeError(Type::String, type_);
    return string_;
}

const std::vector<Value>& Value::items() const {
    if (type_ != Type::Array) typeError(Type::Array, type_);
    return items_;
}

const std::vector<Member>& Value::members() const {
    if (type_ != Type::Object) typeError(Type::Object, type_);
    return members_;
}

const Value* Value::find(const std::string& key) const {
    if (type_ != Type::Object) return nullptr;
    for (const Member& m : members_)
        if (m.key == key) return &m.value;
    return nullptr;
}

const Value& Value::operator[](const std::string& key) const {
    static const Value null;
    const Value* v = find(key);
    return v ? *v : null;
}

std::string Value::str(const std::string& key, const std::string& def) const {
    const Value* v = find(key);
    return v && v->isString() ? v->string_ : def;
}

double Value::num(const std::string& key, double def) const {
    const Value* v = find(key);
    return v && v->isNumber() ? v->number_ : def;
}

}  // namespace pd::json
