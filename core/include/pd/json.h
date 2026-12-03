// Minimal JSON reader and writer (RFC 8259, UTF-8) for the data files and .evs documents.
// Numbers are parsed independently of the C locale (Qt may set a locale with a decimal comma).
#pragma once

#include <stdexcept>
#include <string>
#include <vector>

namespace pd::json {

class Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

namespace detail {
class Parser;
}

struct Member;

class Value {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    Value() = default;  // null
    Value(bool b);
    Value(int n);
    Value(double n);
    Value(const char* s);
    Value(std::string s);
    static Value array();
    static Value object();

    // Building. push() needs an array, set() an object (an existing key is replaced).
    Value& push(Value v);
    Value& set(const std::string& key, Value v);

    // Writes the value. Containers whose items are all scalars stay on one line; numbers use the
    // shortest form that reads back exactly, independent of the C locale.
    std::string dump(int indent = 2) const;

    // Parses a whole document. Throws json::Error with line and column.
    static Value parse(const std::string& text);

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isBool() const { return type_ == Type::Bool; }
    bool isNumber() const { return type_ == Type::Number; }
    bool isString() const { return type_ == Type::String; }
    bool isArray() const { return type_ == Type::Array; }
    bool isObject() const { return type_ == Type::Object; }

    // Typed access; throws json::Error on a type mismatch.
    bool asBool() const;
    double asNumber() const;
    int asInt() const;
    const std::string& asString() const;
    const std::vector<Value>& items() const;
    const std::vector<Member>& members() const;

    // Object lookup. find() returns nullptr when absent or when this is not an object;
    // operator[] returns a null value instead.
    const Value* find(const std::string& key) const;
    const Value& operator[](const std::string& key) const;
    bool has(const std::string& key) const { return find(key) != nullptr; }

    // Convenience getters with defaults for optional fields.
    std::string str(const std::string& key, const std::string& def = {}) const;
    double num(const std::string& key, double def) const;

private:
    friend class detail::Parser;

    Type type_ = Type::Null;
    bool bool_ = false;
    double number_ = 0.0;
    std::string string_;
    std::vector<Value> items_;
    std::vector<Member> members_;
};

struct Member {
    std::string key;
    Value value;
};

}  // namespace pd::json
