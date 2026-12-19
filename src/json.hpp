#pragma once

// Lightweight JSON reader and writer for accessory configuration.

// =============================================================================================
//  Lightweight JSON reader and writer for accessory configuration.
// =============================================================================================
namespace tjson {

    struct Value {
        enum class Type { Null, Object, Array, String, Number, Bool };
        Type type = Type::Null;
        std::map<std::string, Value> obj;
        std::vector<Value> arr;
        std::string str;
        double num = 0.0;
        bool bl = false;

        static Value makeObject() { Value v; v.type = Type::Object; return v; }
        static Value makeString(std::string const& s) { Value v; v.type = Type::String; v.str = s; return v; }
        static Value makeNumber(double n) { Value v; v.type = Type::Number; v.num = n; return v; }
        static Value makeBool(bool b) { Value v; v.type = Type::Bool; v.bl = b; return v; }

        Value& operator[](std::string const& key) {
            if (type != Type::Object) { type = Type::Object; }
            return obj[key];
        }

        bool has(std::string const& key) const {
            return type == Type::Object && obj.find(key) != obj.end();
        }

        double asNumber(double def = 0.0) const { return type == Type::Number ? num : def; }
        bool asBool(bool def = false) const { return type == Type::Bool ? bl : def; }
        std::string asString(std::string const& def = "") const { return type == Type::String ? str : def; }
    };

    inline void writeEscaped(std::ostringstream& out, std::string const& s) {
        out << '"';
        for (char c : s) {
            if (c == '"' || c == '\\') out << '\\' << c;
            else if (c == '\n') out << "\\n";
            else out << c;
        }
        out << '"';
    }

    inline void write(std::ostringstream& out, Value const& v) {
        switch (v.type) {
            case Value::Type::Object: {
                out << '{';
                bool first = true;
                for (auto const& [k, val] : v.obj) {
                    if (!first) out << ',';
                    first = false;
                    writeEscaped(out, k);
                    out << ':';
                    write(out, val);
                }
                out << '}';
                break;
            }
            case Value::Type::Array: {
                out << '[';
                for (size_t i = 0; i < v.arr.size(); i++) {
                    if (i) out << ',';
                    write(out, v.arr[i]);
                }
                out << ']';
                break;
            }
            case Value::Type::String:
                writeEscaped(out, v.str);
                break;
            case Value::Type::Number:
                out << v.num;
                break;
            case Value::Type::Bool:
                out << (v.bl ? "true" : "false");
                break;
            default:
                out << "null";
        }
    }

    inline std::string dump(Value const& v) {
        std::ostringstream out;
        write(out, v);
        return out.str();
    }

    // ---- minimal recursive-descent parser ----
    struct Parser {
        std::string const& s;
        size_t i = 0;
        Parser(std::string const& src) : s(src) {}

        void skipWs() { while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) i++; }

        Value parseValue() {
            skipWs();
            if (i >= s.size()) return Value{};
            char c = s[i];
            if (c == '{') return parseObject();
            if (c == '[') return parseArray();
            if (c == '"') return parseString();
            if (c == 't' || c == 'f') return parseBool();
            return parseNumber();
        }

        Value parseObject() {
            Value v = Value::makeObject();
            i++; // {
            skipWs();
            if (i < s.size() && s[i] == '}') { i++; return v; }
            while (true) {
                skipWs();
                Value key = parseString();
                skipWs();
                if (i < s.size() && s[i] == ':') i++;
                Value val = parseValue();
                v.obj[key.str] = val;
                skipWs();
                if (i < s.size() && s[i] == ',') { i++; continue; }
                if (i < s.size() && s[i] == '}') { i++; break; }
                break;
            }
            return v;
        }

        Value parseArray() {
            Value v; v.type = Value::Type::Array;
            i++; // [
            skipWs();
            if (i < s.size() && s[i] == ']') { i++; return v; }
            while (true) {
                Value val = parseValue();
                v.arr.push_back(val);
                skipWs();
                if (i < s.size() && s[i] == ',') { i++; continue; }
                if (i < s.size() && s[i] == ']') { i++; break; }
                break;
            }
            return v;
        }

        Value parseString() {
            Value v; v.type = Value::Type::String;
            if (i >= s.size() || s[i] != '"') return v;
            i++;
            std::string out;
            while (i < s.size() && s[i] != '"') {
                if (s[i] == '\\' && i + 1 < s.size()) {
                    i++;
                    if (s[i] == 'n') out += '\n';
                    else out += s[i];
                } else {
                    out += s[i];
                }
                i++;
            }
            if (i < s.size()) i++; // closing quote
            v.str = out;
            return v;
        }

        Value parseBool() {
            Value v; v.type = Value::Type::Bool;
            if (s.compare(i, 4, "true") == 0) { v.bl = true; i += 4; }
            else if (s.compare(i, 5, "false") == 0) { v.bl = false; i += 5; }
            return v;
        }

        Value parseNumber() {
            Value v; v.type = Value::Type::Number;
            size_t start = i;
            while (i < s.size() && (isdigit((unsigned char)s[i]) || s[i] == '-' || s[i] == '+' || s[i] == '.' || s[i] == 'e' || s[i] == 'E')) i++;
            try { v.num = std::stod(s.substr(start, i - start)); } catch (...) { v.num = 0.0; }
            return v;
        }
    };

    inline Value parse(std::string const& src) {
        Parser p(src);
        return p.parseValue();
    }
}
