/**
 * @file Json.h
 * @brief JSON Serialization/Deserialization
 *
 * Lightweight JSON parser and serializer for MCP protocol.
 * No external dependencies.
 */

#pragma once

#include "mcp/Config.h"

#if MCP_ENABLED

#include "mcp/Types.h"
#include <string>
#include <sstream>
#include <stdexcept>
#include <iomanip>

namespace mcp {
namespace json {

// =============================================================================
// JSON Parser
// =============================================================================

class MCP_API ParseError : public std::runtime_error {
public:
    ParseError(const std::string& msg, size_t pos)
        : std::runtime_error(msg + " at position " + std::to_string(pos))
        , position(pos) {}

    size_t position;
};

class MCP_API Parser {
public:
    explicit Parser(const std::string& input) : input_(input), pos_(0) {}

    Value parse() {
        skipWhitespace();
        Value result = parseValue();
        skipWhitespace();
        if (pos_ < input_.size()) {
            throw ParseError("Unexpected content after JSON", pos_);
        }
        return result;
    }

private:
    const std::string& input_;
    size_t pos_;

    char peek() const {
        return pos_ < input_.size() ? input_[pos_] : '\0';
    }

    char consume() {
        return pos_ < input_.size() ? input_[pos_++] : '\0';
    }

    void skipWhitespace() {
        while (pos_ < input_.size() && std::isspace(input_[pos_])) {
            ++pos_;
        }
    }

    bool match(const char* str) {
        size_t len = std::strlen(str);
        if (pos_ + len > input_.size()) return false;
        if (input_.compare(pos_, len, str) == 0) {
            pos_ += len;
            return true;
        }
        return false;
    }

    Value parseValue() {
        skipWhitespace();
        char c = peek();

        if (c == 'n') return parseNull();
        if (c == 't' || c == 'f') return parseBool();
        if (c == '"') return parseString();
        if (c == '[') return parseArray();
        if (c == '{') return parseObject();
        if (c == '-' || std::isdigit(c)) return parseNumber();

        throw ParseError("Unexpected character", pos_);
    }

    Value parseNull() {
        if (!match("null")) {
            throw ParseError("Expected 'null'", pos_);
        }
        return Value();
    }

    Value parseBool() {
        if (match("true")) return Value(true);
        if (match("false")) return Value(false);
        throw ParseError("Expected 'true' or 'false'", pos_);
    }

    Value parseNumber() {
        size_t start = pos_;
        bool isFloat = false;

        if (peek() == '-') consume();

        if (peek() == '0') {
            consume();
        } else if (std::isdigit(peek())) {
            while (std::isdigit(peek())) consume();
        } else {
            throw ParseError("Expected digit", pos_);
        }

        if (peek() == '.') {
            isFloat = true;
            consume();
            if (!std::isdigit(peek())) {
                throw ParseError("Expected digit after decimal", pos_);
            }
            while (std::isdigit(peek())) consume();
        }

        if (peek() == 'e' || peek() == 'E') {
            isFloat = true;
            consume();
            if (peek() == '+' || peek() == '-') consume();
            if (!std::isdigit(peek())) {
                throw ParseError("Expected digit in exponent", pos_);
            }
            while (std::isdigit(peek())) consume();
        }

        std::string numStr = input_.substr(start, pos_ - start);
        if (isFloat) {
            return Value(std::stod(numStr));
        } else {
            return Value(std::stoll(numStr));
        }
    }

    Value parseString() {
        if (consume() != '"') {
            throw ParseError("Expected '\"'", pos_ - 1);
        }

        std::string result;
        while (true) {
            if (pos_ >= input_.size()) {
                throw ParseError("Unterminated string", pos_);
            }

            char c = consume();
            if (c == '"') break;

            if (c == '\\') {
                if (pos_ >= input_.size()) {
                    throw ParseError("Unterminated escape sequence", pos_);
                }
                char escaped = consume();
                switch (escaped) {
                    case '"': result += '"'; break;
                    case '\\': result += '\\'; break;
                    case '/': result += '/'; break;
                    case 'b': result += '\b'; break;
                    case 'f': result += '\f'; break;
                    case 'n': result += '\n'; break;
                    case 'r': result += '\r'; break;
                    case 't': result += '\t'; break;
                    case 'u': {
                        if (pos_ + 4 > input_.size()) {
                            throw ParseError("Invalid unicode escape", pos_);
                        }
                        std::string hex = input_.substr(pos_, 4);
                        pos_ += 4;
                        int codepoint = std::stoi(hex, nullptr, 16);
                        // Simple UTF-8 encoding for BMP characters
                        if (codepoint < 0x80) {
                            result += static_cast<char>(codepoint);
                        } else if (codepoint < 0x800) {
                            result += static_cast<char>(0xC0 | (codepoint >> 6));
                            result += static_cast<char>(0x80 | (codepoint & 0x3F));
                        } else {
                            result += static_cast<char>(0xE0 | (codepoint >> 12));
                            result += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
                            result += static_cast<char>(0x80 | (codepoint & 0x3F));
                        }
                        break;
                    }
                    default:
                        throw ParseError("Invalid escape sequence", pos_ - 1);
                }
            } else {
                result += c;
            }
        }

        return Value(result);
    }

    Value parseArray() {
        if (consume() != '[') {
            throw ParseError("Expected '['", pos_ - 1);
        }

        Value::Array arr;
        skipWhitespace();

        if (peek() == ']') {
            consume();
            return Value(arr);
        }

        while (true) {
            arr.push_back(parseValue());
            skipWhitespace();

            if (peek() == ']') {
                consume();
                break;
            }

            if (consume() != ',') {
                throw ParseError("Expected ',' or ']'", pos_ - 1);
            }
        }

        return Value(arr);
    }

    Value parseObject() {
        if (consume() != '{') {
            throw ParseError("Expected '{'", pos_ - 1);
        }

        Value::Object obj;
        skipWhitespace();

        if (peek() == '}') {
            consume();
            return Value(obj);
        }

        while (true) {
            skipWhitespace();
            if (peek() != '"') {
                throw ParseError("Expected string key", pos_);
            }

            Value keyVal = parseString();
            std::string key = keyVal.asString();

            skipWhitespace();
            if (consume() != ':') {
                throw ParseError("Expected ':'", pos_ - 1);
            }

            obj[key] = parseValue();
            skipWhitespace();

            if (peek() == '}') {
                consume();
                break;
            }

            if (consume() != ',') {
                throw ParseError("Expected ',' or '}'", pos_ - 1);
            }
        }

        return Value(obj);
    }
};

// =============================================================================
// JSON Serializer
// =============================================================================

class MCP_API Serializer {
public:
    explicit Serializer(bool pretty = false, int indent = 2)
        : pretty_(pretty), indent_(indent), depth_(0) {}

    std::string serialize(const Value& value) {
        output_.str("");
        output_.clear();
        writeValue(value);
        return output_.str();
    }

private:
    std::ostringstream output_;
    bool pretty_;
    int indent_;
    int depth_;

    void writeIndent() {
        if (pretty_) {
            output_ << '\n';
            for (int i = 0; i < depth_ * indent_; ++i) {
                output_ << ' ';
            }
        }
    }

    void writeValue(const Value& value) {
        if (value.isNull()) {
            output_ << "null";
        } else if (value.isBool()) {
            output_ << (value.asBool() ? "true" : "false");
        } else if (value.isInt()) {
            output_ << value.asInt();
        } else if (value.isDouble()) {
            double d = value.asDouble();
            if (std::isfinite(d)) {
                output_ << std::setprecision(17) << d;
            } else {
                output_ << "null"; // JSON doesn't support inf/nan
            }
        } else if (value.isString()) {
            writeString(value.asString());
        } else if (value.isArray()) {
            writeArray(value.asArray());
        } else if (value.isObject()) {
            writeObject(value.asObject());
        }
    }

    void writeString(const std::string& s) {
        output_ << '"';
        for (char c : s) {
            switch (c) {
                case '"': output_ << "\\\""; break;
                case '\\': output_ << "\\\\"; break;
                case '\b': output_ << "\\b"; break;
                case '\f': output_ << "\\f"; break;
                case '\n': output_ << "\\n"; break;
                case '\r': output_ << "\\r"; break;
                case '\t': output_ << "\\t"; break;
                default:
                    if (static_cast<unsigned char>(c) < 0x20) {
                        output_ << "\\u" << std::hex << std::setfill('0')
                               << std::setw(4) << static_cast<int>(c) << std::dec;
                    } else {
                        output_ << c;
                    }
            }
        }
        output_ << '"';
    }

    void writeArray(const Value::Array& arr) {
        output_ << '[';
        if (!arr.empty()) {
            ++depth_;
            for (size_t i = 0; i < arr.size(); ++i) {
                if (i > 0) output_ << ',';
                if (pretty_) writeIndent();
                writeValue(arr[i]);
            }
            --depth_;
            if (pretty_) writeIndent();
        }
        output_ << ']';
    }

    void writeObject(const Value::Object& obj) {
        output_ << '{';
        if (!obj.empty()) {
            ++depth_;
            bool first = true;
            for (const auto& [key, val] : obj) {
                if (!first) output_ << ',';
                first = false;
                if (pretty_) writeIndent();
                writeString(key);
                output_ << ':';
                if (pretty_) output_ << ' ';
                writeValue(val);
            }
            --depth_;
            if (pretty_) writeIndent();
        }
        output_ << '}';
    }
};

// =============================================================================
// Convenience Functions
// =============================================================================

/**
 * @brief Parse JSON string to Value
 */
inline Value parse(const std::string& input) {
    return Parser(input).parse();
}

/**
 * @brief Serialize Value to JSON string
 */
inline std::string stringify(const Value& value, bool pretty = false) {
    return Serializer(pretty).serialize(value);
}

} // namespace json
} // namespace mcp

#endif // MCP_ENABLED
