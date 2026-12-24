#pragma once

#include <cctype>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

class Json
{
public:
    using Object = std::map<std::string, Json>;
    using Array = std::vector<Json>;

    Json() : value_(nullptr) {}
    Json(bool value) : value_(value) {}
    Json(int value) : value_(static_cast<double>(value)) {}
    Json(long value) : value_(static_cast<double>(value)) {}
    Json(double value) : value_(value) {}
    Json(const char* value) : value_(std::string(value)) {}
    Json(std::string value) : value_(std::move(value)) {}
    Json(Object value) : value_(std::move(value)) {}
    Json(Array value) : value_(std::move(value)) {}

    static Json parseFile(const std::string& path)
    {
        std::ifstream input(path);
        if (!input)
            throw std::runtime_error("Cannot open JSON file: " + path);

        std::string text(
            (std::istreambuf_iterator<char>(input)),
            std::istreambuf_iterator<char>()
        );
        return parseText(text, path);
    }

    static Json parseText(const std::string& text, const std::string& path = "JSON")
    {
        Parser parser(text);
        Json result = parser.parse();
        parser.skipWhitespace();
        if (!parser.atEnd())
            throw std::runtime_error("Unexpected content in JSON file: " + path);
        return result;
    }

    bool isObject() const { return std::holds_alternative<Object>(value_); }
    bool isArray() const { return std::holds_alternative<Array>(value_); }
    bool isString() const { return std::holds_alternative<std::string>(value_); }
    bool isNumber() const { return std::holds_alternative<double>(value_); }
    bool isBool() const { return std::holds_alternative<bool>(value_); }
    bool isNull() const { return std::holds_alternative<std::nullptr_t>(value_); }

    bool contains(const std::string& key) const
    {
        if (!isObject())
            return false;
        const Object& object = std::get<Object>(value_);
        return object.find(key) != object.end();
    }

    const Json& operator[](const std::string& key) const
    {
        if (!isObject())
            throw std::runtime_error("JSON value is not an object");
        const Object& object = std::get<Object>(value_);
        auto found = object.find(key);
        if (found == object.end())
            throw std::runtime_error("JSON key not found: " + key);
        return found->second;
    }

    const Json& operator[](std::size_t index) const
    {
        if (!isArray())
            throw std::runtime_error("JSON value is not an array");
        const Array& array = std::get<Array>(value_);
        if (index >= array.size())
            throw std::runtime_error("JSON array index out of range");
        return array[index];
    }

    const Object& object() const
    {
        if (!isObject())
            throw std::runtime_error("JSON value is not an object");
        return std::get<Object>(value_);
    }

    const Array& array() const
    {
        if (!isArray())
            throw std::runtime_error("JSON value is not an array");
        return std::get<Array>(value_);
    }

    std::string string() const
    {
        if (!isString())
            throw std::runtime_error("JSON value is not a string");
        return std::get<std::string>(value_);
    }

    double number() const
    {
        if (!isNumber())
            throw std::runtime_error("JSON value is not a number");
        return std::get<double>(value_);
    }

    float floatValue() const
    {
        return static_cast<float>(number());
    }

    bool boolean() const
    {
        if (!isBool())
            throw std::runtime_error("JSON value is not a boolean");
        return std::get<bool>(value_);
    }

private:
    using Value = std::variant<std::nullptr_t, bool, double, std::string, Object, Array>;
    Value value_;

    class Parser
    {
    public:
        explicit Parser(const std::string& text) : text(text), position(0) {}

        Json parse()
        {
            skipWhitespace();
            Json result = parseValue();
            skipWhitespace();
            return result;
        }

        void skipWhitespace()
        {
            while (position < text.size() &&
                   (text[position] == ' ' || text[position] == '\t' ||
                    text[position] == '\r' || text[position] == '\n'))
                ++position;
        }

        bool atEnd() const
        {
            return position >= text.size();
        }

    private:
        const std::string& text;
        std::size_t position;

        char peek() const
        {
            return position < text.size() ? text[position] : '\0';
        }

        char take()
        {
            return position < text.size() ? text[position++] : '\0';
        }

        void expect(char expected)
        {
            skipWhitespace();
            if (take() != expected)
                throw std::runtime_error("Invalid JSON syntax");
        }

        Json parseValue()
        {
            skipWhitespace();
            char c = peek();
            if (c == '{')
                return Json(parseObject());
            if (c == '[')
                return Json(parseArray());
            if (c == '"')
                return Json(parseString());
            if (c == '-' || std::isdigit(static_cast<unsigned char>(c)))
                return Json(parseNumber());
            if (text.compare(position, 4, "true") == 0)
            {
                position += 4;
                return Json(true);
            }
            if (text.compare(position, 5, "false") == 0)
            {
                position += 5;
                return Json(false);
            }
            if (text.compare(position, 4, "null") == 0)
            {
                position += 4;
                return Json();
            }
            throw std::runtime_error("Invalid JSON value");
        }

        Object parseObject()
        {
            Object object;
            expect('{');
            skipWhitespace();
            if (peek() == '}')
            {
                take();
                return object;
            }

            while (true)
            {
                skipWhitespace();
                if (peek() != '"')
                    throw std::runtime_error("JSON object key must be a string");
                std::string key = parseString();
                expect(':');
                if (!object.emplace(std::move(key), parseValue()).second)
                    throw std::runtime_error("Duplicate JSON key");
                skipWhitespace();
                char c = take();
                if (c == '}')
                    break;
                if (c != ',')
                    throw std::runtime_error("Invalid JSON object");
            }
            return object;
        }

        Array parseArray()
        {
            Array array;
            expect('[');
            skipWhitespace();
            if (peek() == ']')
            {
                take();
                return array;
            }

            while (true)
            {
                array.push_back(parseValue());
                skipWhitespace();
                char c = take();
                if (c == ']')
                    break;
                if (c != ',')
                    throw std::runtime_error("Invalid JSON array");
            }
            return array;
        }

        std::string parseString()
        {
            expect('"');
            std::string result;
            while (position < text.size())
            {
                char c = take();
                if (c == '"')
                    return result;
                if (c != '\\')
                {
                    result.push_back(c);
                    continue;
                }

                if (position >= text.size())
                    throw std::runtime_error("Invalid JSON escape");

                char escaped = take();
                switch (escaped)
                {
                case '"': result.push_back('"'); break;
                case '\\': result.push_back('\\'); break;
                case '/': result.push_back('/'); break;
                case 'b': result.push_back('\b'); break;
                case 'f': result.push_back('\f'); break;
                case 'n': result.push_back('\n'); break;
                case 'r': result.push_back('\r'); break;
                case 't': result.push_back('\t'); break;
                default: throw std::runtime_error("Unsupported JSON escape");
                }
            }
            throw std::runtime_error("Unterminated JSON string");
        }

        double parseNumber()
        {
            std::size_t start = position;
            if (peek() == '-')
                take();

            while (std::isdigit(static_cast<unsigned char>(peek())))
                take();

            if (peek() == '.')
            {
                take();
                while (std::isdigit(static_cast<unsigned char>(peek())))
                    take();
            }

            if (peek() == 'e' || peek() == 'E')
            {
                take();
                if (peek() == '+' || peek() == '-')
                    take();
                while (std::isdigit(static_cast<unsigned char>(peek())))
                    take();
            }

            std::string number = text.substr(start, position - start);
            std::size_t parsed = 0;
            double value = std::stod(number, &parsed);
            if (parsed != number.size())
                throw std::runtime_error("Invalid JSON number");
            return value;
        }
    };
};
