#include <cstdint>
#include <emmintrin.h>
#include <fstream>
#ifdef TRACY_ENABLE
#include "third_party/tracy/public/tracy/Tracy.hpp"
#else
#define ZoneScoped
#endif

#define CHUNK_SIZE 32 //avx2 processes 256 bits at a time, so 32 bytes

#include <immintrin.h>
#include <cstddef>
#include <float.h>
#include <string>
#include <string_view>
#include <vector>

namespace json {

struct ParsedDocument {
    std::string source;
    std::vector<uint64_t> tape;
    //temp
    std::vector<uint32_t> structuralIndices;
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

struct JsonDocument {
    ParsedDocument parsed;

    JsonDocument() = default;
    JsonDocument(const JsonDocument&) = delete;
    JsonDocument& operator=(const JsonDocument&) = delete;
    JsonDocument(JsonDocument&&) = default;
    JsonDocument& operator=(JsonDocument&&) = default;

    JsonValue root() const {
        return JsonValue{ &parsed, 0 };
    }
};


class Parser {
    ParsedDocument& doc;
public:
    Parser(ParsedDocument& docIn) : doc(docIn) {
        //should avoid any resizes
    }

    void parse() {
        ZoneScoped;
        doc.structuralIndices = buildStructuralArray();
    }
private:
    std::vector<uint32_t> buildStructuralArray() {
        ZoneScoped;
        //build the array of structural character indices
        std::vector<uint32_t> structuralIndices;
        structuralIndices.reserve(doc.source.size() / 8);

        const __m128i lowTable128 = _mm_setr_epi8(16, 0, 0, 0, 0, 0, 0, 0,
                                         0, 8, 10, 4, 1, 12, 0, 0);
        const __m256i lowTable = _mm256_broadcastsi128_si256(lowTable128);

        const __m128i highTable128 = _mm_setr_epi8(8, 0, 17, 2, 0, 4, 0, 4,
                                          0, 0, 0, 0, 0, 0, 0, 0);
        const __m256i highTable = _mm256_broadcastsi128_si256(highTable128);



        for (int i = 0; i < doc.source.size(); i += CHUNK_SIZE) {
            __m256i chunk = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(&doc.source[i]));
            
            //compare to the characters we care about
            //need nibbles
            //7b 7d 5b 5d -> {}[]
            //3a -> :
            //2c -> ,
            //9 a d AND 20 -> whitespace, two sets
            //everything else is something we dont care about

            const __m256i lowNibbles = _mm256_and_si256(chunk, _mm256_set1_epi8(0x0f));
            const __m256i highNibbles = _mm256_and_si256(_mm256_srli_epi16(chunk, 4), _mm256_set1_epi8(0x0f));

            const __m256i lowLookup = _mm256_shuffle_epi8(lowTable, lowNibbles);
            const __m256i highLookup = _mm256_shuffle_epi8(highTable, highNibbles);

            //all chars in vector end up getting mapped to a num 1, 2, 4, 8, 16, or 0
            const __m256i classified = _mm256_and_si256(lowLookup, highLookup);
            const __m256i structural = _mm256_and_si256(classified, _mm256_set1_epi8(0b111)); //compare with 0b111 -> this is a structural char
            const __m256i whitespace = _mm256_and_si256(classified, _mm256_set1_epi8(0b11000)); //compare with 0b11000 -> this is a whitespace char

            //the movemask instruction only checks the 7th bit,
            //  so this is an intermediate that makes anything nonzero have 7th bit set
            const __m256i structural2 = _mm256_cmpgt_epi8(structural, _mm256_setzero_si256());

            //vector is turned into a single 32-bit mask, where each bit corresponds to a byte in the vector
            //  if bit is 1, that char is structural, if 0, it is not
            uint32_t mask = _mm256_movemask_epi8(structural2);

            while (mask) {
                uint32_t index = __builtin_ctz(mask);
                structuralIndices.push_back(i + index);
                mask &= mask - 1; //clear the least significant bit
            }

        }

        return structuralIndices;
    }
};

inline JsonDocument parse_string(std::string source) {
    JsonDocument doc;
    doc.parsed.source = std::move(source); // parser takes ownership
    Parser parser(doc.parsed);
    parser.parse();
    return doc;
}

//probably bad optimization
inline JsonDocument parse_file(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Could not open file: " + path);
    std::string source((std::istreambuf_iterator<char>(file)),
                        std::istreambuf_iterator<char>());
    source.resize(source.size() + 32, '\0'); // padding
    return parse_string(std::move(source));
}

}
