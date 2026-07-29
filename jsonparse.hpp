#include <fstream>
#ifdef TRACY_ENABLE
#include "third_party/tracy/public/tracy/Tracy.hpp"
#else
#define ZoneScoped
#endif


#include <array>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <float.h>
#include <iostream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

namespace json {

enum class TokenType {
    Unknown,
    LeftBrace,      // {
    RightBrace,     // }
    LeftBracket,    // [
    RightBracket,   // ]
    Colon,          // :
    Comma,          // ,
    String,         // "string"
    Number,         // 1234
    True,           // true
    False,          // false
    Null,           // null
    EndOfFile,      // End of input
};

struct Token {
    TokenType type;
    std::string_view value;
};

constexpr std::array<TokenType, 256> makeCharTable() {
    std::array<TokenType, 256> table = {};

    table['{'] = TokenType::LeftBrace;
    table['}'] = TokenType::RightBrace;
    table['['] = TokenType::LeftBracket;
    table[']'] = TokenType::RightBracket;
    table[':'] = TokenType::Colon;
    table[','] = TokenType::Comma;
    table['"'] = TokenType::String;
    table['-'] = TokenType::Number;
    table['0'] = TokenType::Number;
    table['1'] = TokenType::Number;
    table['2'] = TokenType::Number;
    table['3'] = TokenType::Number;
    table['4'] = TokenType::Number;
    table['5'] = TokenType::Number;
    table['6'] = TokenType::Number;
    table['7'] = TokenType::Number;
    table['8'] = TokenType::Number;
    table['9'] = TokenType::Number;
    table['t'] = TokenType::True;
    table['f'] = TokenType::False;
    table['n'] = TokenType::Null;

    return table;
}

static constexpr auto char_table = makeCharTable();

class Lexer {

public:
    Lexer(std::string_view source) : input(source), pos{0} {}

    std::vector<Token> tokenize() {
        ZoneScoped;
        pos = 0;
        std::vector<Token> tokens;
        tokens.reserve(input.size() / 3);

        while (pos < input.size()) {
            const char c = input[pos];

            if (c == '-' || std::isdigit(c)) {
                //handle number
                tokens.push_back(tokenize_number());
                continue;
            }

            if (c == '"') {
                //handle str
                tokens.push_back(tokenize_string());
                continue;
            }

            switch (char_table[static_cast<unsigned char>(c)]) {
                case TokenType::True:
                    tokens.push_back(Token{ TokenType::True, {} });
                    pos += 3;
                    break;
                case TokenType::False:
                    tokens.push_back(Token{ TokenType::False, {} });
                    pos += 4;
                    break;
                case TokenType::Null:
                    tokens.push_back(Token{ TokenType::Null, {} });
                    pos += 3;
                    break;
                case TokenType::LeftBrace:
                    tokens.push_back(Token{ TokenType::LeftBrace, {} });
                    break;
                case TokenType::RightBrace:
                    tokens.push_back(Token{ TokenType::RightBrace, {} });
                    break;
                case TokenType::LeftBracket:
                    tokens.push_back(Token{ TokenType::LeftBracket, {} });
                    break;
                case TokenType::RightBracket:
                    tokens.push_back(Token{ TokenType::RightBracket, {} });
                    break;
                case TokenType::Colon:
                    tokens.push_back(Token{ TokenType::Colon, {} });
                    break;
                case TokenType::Comma:
                    tokens.push_back(Token{ TokenType::Comma, {} });
                    break;
                default:
                    if (c == ' ' || c == '\n' || c == '\r' || c == '\t') {
                        // Skip whitespace
                        advance();
                        continue;
                    } else {
                        std::cout << "Unexpected character: " << c << "\n";
                        //general handle keywords?
                    }
            }

            advance();
        }

        tokens.push_back(Token{ TokenType::EndOfFile, {} });
        return tokens;
    }

private:
    std::string_view input;
    size_t pos;

    char peek() { return input[pos]; }
    char advance() { return input[pos++]; }
    bool atEnd() { return pos >= input.size(); }

    Token tokenize_string() {
        ZoneScoped;
        const size_t begin = pos;
        advance();
        bool escape = false;
        while (!atEnd() && (escape || peek() != '"')) {
            if (advance() == '\\') {
                escape = !escape;
            } else {
                escape = false;
            };
        }
        const size_t end = pos;
        advance();
        return Token {TokenType::String, {input.substr(begin + 1, end - begin - 1)}};
    }

    Token tokenize_number() {
        ZoneScoped;
        const size_t begin = pos;
        if (peek() == '-') {
            advance();
        }

        while (!atEnd() && (std::isdigit(peek()) || peek() == '.')) {
            advance();
        }
        //i could check for '-' being somewhere it shouldnt be but idc about data validation

        const size_t end = pos;

        return Token {TokenType::Number, {input.substr(begin, end - begin)}};
    }

};

struct JsonValue {
    using Object = std::unordered_map<std::string, JsonValue>; //closed addressing, possibly use a different map
    using Array = std::vector<JsonValue>;

    std::variant<
        std::nullptr_t,
        bool,
        double,
        std::string,
        Object,
        Array
    > value;

    bool isObject() const { return std::holds_alternative<Object>(value); }
    bool isArray() const { return std::holds_alternative<Array>(value); }
    bool isString() const { return std::holds_alternative<std::string>(value); }
    bool isNumber() const { return std::holds_alternative<double>(value); }
    bool isBool() const { return std::holds_alternative<bool>(value); }
    bool isNull() const { return std::holds_alternative<std::nullptr_t>(value); }

    Object& asObject() { return std::get<Object>(value); }
    Array& asArray() { return std::get<Array>(value); }
    std::string asString() { return std::get<std::string>(value); }
    double asNumber() { return std::get<double>(value); }
    bool asBool() { return std::get<bool>(value); }

    JsonValue& operator[](const std::string& key) {
        if (!isObject()) {
            throw std::runtime_error("JsonValue is not an object");
        }
        return asObject().at(key);
    }

    JsonValue& operator[](size_t index) {
        if (!isArray()) {
            throw std::runtime_error("JsonValue is not an array");
        }
        return asArray().at(index);
    }

};

class Parser {
public:
    Parser(std::string_view source) : pos{0} {
        Lexer lexer(source);
        tokens = lexer.tokenize();
    }

    Parser(std::vector<Token> tokens) : tokens(std::move(tokens)), pos{0} {}

    JsonValue parse() {
        pos = 0;
        return parse_value();
    }

private:
    size_t pos;
    std::vector<Token> tokens;

    Token peek() { return tokens[pos]; }
    Token advance() { return tokens[pos++]; }
    bool atEnd() { return pos >= tokens.size(); }

    //parses anything that comes after a key
    JsonValue parse_value() {
        ZoneScoped;
        const Token token = peek();
        // std::cout << "pos: " << pos << ", token type: " << static_cast<int>(token.type) << ", token value: " << token.value << "\n";
        switch (token.type) {
            case TokenType::LeftBrace:
                return parse_object();
            case TokenType::LeftBracket:
                return parse_array();
            case TokenType::True:
                advance();
                return JsonValue {true};
            case TokenType::False:
                advance();
                return JsonValue {false};
            case TokenType::Null:
                advance();
                return JsonValue {nullptr};
            case TokenType::String:
                return JsonValue {parse_string()};
            case TokenType::Number:
                return parse_number();

            //invalid cases
            case TokenType::RightBrace:
                std::cerr << "right brace | parse_value() ended up reading an invalid token.\n";
                break;
            case TokenType::RightBracket:
                std::cerr << "right bracket | parse_value() ended up reading an invalid token.\n";
                break;
            case TokenType::Colon:
                std::cerr << "colon | parse_value() ended up reading an invalid token.\n";
                break;
            case TokenType::Comma:
                std::cerr << "comma | parse_value() ended up reading an invalid token.\n";
                break;
            case TokenType::EndOfFile:
                std::cerr << "end of file | parse_value() ended up reading an invalid token.\n";
                break;
        }

        return JsonValue {nullptr};
    }

    //parses any object, always called when on '{'
    JsonValue parse_object() {
        ZoneScoped;
        advance(); //advance '{'
        JsonValue::Object object;
        while (peek().type != TokenType::RightBrace) {
            std::string key = parse_string();
            advance(); //advance past ':'
            JsonValue val = parse_value();
            object[key] = val;
            if (peek().type == TokenType::Comma) {
                advance(); //advance ','
            }
        }
        advance(); //advance '}'
        return JsonValue {object};
    }

    JsonValue parse_array() {
        ZoneScoped;
        advance(); //advance '['
        JsonValue::Array arr;
        while (peek().type != TokenType::RightBracket) {
            JsonValue json_value = parse_value();
            arr.push_back(json_value);
            if (peek().type == TokenType::Comma) {
                advance(); //advance ','
            }
        }
        advance(); //advance ']'
        return JsonValue {arr};
    }

    JsonValue parse_number() {
        ZoneScoped;
        Token token = peek();
        std::string_view sv = token.value;

        const char* start = sv.data();
        const char* end = sv.data() + sv.size();

        double result;

        auto [ptr, ec] = std::from_chars(start, end, result);

        if (!(ec == std::errc()) || !(ptr == end)) {
            std::cerr << "something went wrong with std::from_chars";
        }

        advance(); //advance past the number token
        return JsonValue {result};
    }

    std::string parse_string() {
        ZoneScoped;
        Token token = peek();
        advance(); //advance past the string token
        return std::string(token.value);
    }
};

struct JsonDocument {
    std::string source;
    JsonValue root;

    JsonDocument() = default;
    JsonDocument(const JsonDocument&) = delete;
    JsonDocument& operator=(const JsonDocument&) = delete;
    JsonDocument(JsonDocument&&) = default;
    JsonDocument& operator=(JsonDocument&&) = default;
};

inline JsonDocument parse_string(std::string source) {
    JsonDocument doc;
    doc.source = std::move(source);
    Lexer lexer(doc.source);
    auto tokens = lexer.tokenize();
    Parser parser(std::move(tokens));
    doc.root = parser.parse();
    return doc;
}

inline JsonDocument parse_file(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("Could not open file: " + path);
    }
    std::string source((std::istreambuf_iterator<char>(file)), 
                        std::istreambuf_iterator<char>());
    return parse_string(std::move(source));
}

inline JsonDocument parse_view(std::string_view source) {
    Lexer lexer(source);
    auto tokens = lexer.tokenize();
    Parser parser(std::move(tokens));
    return JsonDocument{ std::string(source), parser.parse() };
}

}
