#include <cstdint>
#include <fstream>
#ifdef TRACY_ENABLE
#include "third_party/tracy/public/tracy/Tracy.hpp"
#else
#define ZoneScoped
#endif


#include <cstddef>
#include <float.h>
#include <string>
#include <string_view>
#include <vector>

namespace json {

struct ParsedDocument {
    std::string source;
    std::vector<uint64_t> tape;
};

class JsonValue {
    const ParsedDocument* doc;
    size_t tapePos;

    JsonValue(const ParsedDocument* doc, size_t tapePos) : doc(doc), tapePos(tapePos) {}

    friend struct JsonDocument;

public:
    JsonValue operator[](std::string_view key) const;
    JsonValue operator[](size_t index) const;
    std::string_view getString() const;
    double getDouble() const;
    int64_t getInt() const;
    bool getBool() const;
    bool isNull() const;
};


class Parser {
    ParsedDocument doc;
    size_t pos {0};
public:
    Parser(ParsedDocument& doc) : doc(doc) {}

    void parse() {
        ZoneScoped;
        //build structural indices
        //build the tape
    }
};

inline JsonValue parse_file(const std::string& path) {
    std::ifstream file(path);
    //can likely be improved with memory mapping
    std::string source((std::istreambuf_iterator<char>(file)),
                        std::istreambuf_iterator<char>());
    source.resize(source.size() + 32, '\0');

    // doc= std::move(source);

}

}
