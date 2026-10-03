#include <cstdint>
#include <cstring>
#include <emmintrin.h>
#include <fstream>
#include <iostream>
#ifdef TRACY_ENABLE
#include "third_party/tracy/public/tracy/Tracy.hpp"
#else
#define ZoneScoped
#define ZoneScopedN
#endif

#define CHUNK_SIZE 32 //avx2 processes 256 bits at a time, so 32 bytes

#include <immintrin.h>
#include <cstddef>
#include <float.h>
#include <string>
#include <string_view>
#include <vector>

namespace json {

enum class TapeType : uint64_t {
    Null = 'n',
    True = 't',
    False = 'f',
    Integer = 'i',
    Float = 'd',
    ArrayStart = '[',
    ArrayEnd = ']',
    ObjectStart = '{',
    ObjectEnd = '}',
    String = '"',
    EndOfDocument = 'r',
};

struct ParsedDocument {
    std::string source;
    std::vector<uint64_t> tape;
};

class JsonValue {
    const ParsedDocument* doc;
    size_t tapePos;

    JsonValue(const ParsedDocument* doc, size_t tapePos) : doc(doc), tapePos(tapePos) {}

    friend struct JsonDocument;

    TapeType type() const {
        return static_cast<TapeType>(doc->tape[tapePos] >> 56);
    }

public:
    JsonValue operator[](std::string_view key) const {
        size_t pos = tapePos + 1; //skip initial objectstart

        while (true) {
            TapeType t = static_cast<TapeType>(doc->tape[pos] >> 56);

            if (t == TapeType::ObjectEnd) {
                throw std::runtime_error("Key not found: " + std::string(key));
            }

            uint32_t strIdx = doc->tape[pos] & 0x00FFFFFFFFFFFFFFull;
            const char* start = doc->source.data() + strIdx + 1;
            const char *p = start;
            while (*p != '"') {
                ++p;
            }
            std::string_view key_in_doc(start, p - start);

            ++pos;

            if (key_in_doc == key) {
                return JsonValue{ doc, pos };
            }

            //skipping the value after the non-matching key
            TapeType valType = static_cast<TapeType>(doc->tape[pos] >> 56);
            if (valType == TapeType::ObjectStart || valType == TapeType::ArrayStart) {
                pos = (doc->tape[pos] & 0x00FFFFFFFFFFFFFFull) + 1;
            } else {
                ++pos;
            }

        }
    }

    JsonValue operator[](size_t index) const {
        size_t pos =  tapePos + 1;

        for (size_t i = 0; i < index; ++i) {
            TapeType t = static_cast<TapeType>(doc->tape[pos] >> 56);

            if (t == TapeType::ArrayEnd) {
                throw std::runtime_error("Index out of bounds: " + std::to_string(index));
            }

            if (t == TapeType::ObjectStart || t == TapeType::ArrayStart) {
                pos = (doc->tape[pos] & 0x00FFFFFFFFFFFFFFull) + 1;
            } else {
                ++pos;
            }
        }

        return JsonValue{ doc, pos };

    }

    std::string_view getString() const {
        uint32_t idx = doc->tape[tapePos] & 0x00FFFFFFFFFFFFFFull;
        const char* start = doc->source.data() + idx + 1; // skip the opening quote
        const char* p = start;
        while (*p != '"') {
            ++p;
        }
        return std::string_view(start, p - start);
    }

    double getDouble() const {
        // lower 56 bits are the source offset, next tape word is the bits
        uint32_t idx = doc->tape[tapePos] & 0x00FFFFFFFFFFFFFFull;
        double result;
        const char* p = doc->source.data() + idx;
        result = std::strtod(p, nullptr);
        return result;
    }

    int64_t getInt() const {
        //the lower 56 bits of the tape entry contain the integer value
        return static_cast<int64_t>(doc->tape[tapePos] & 0x00FFFFFFFFFFFFFFull);
    }

    bool getBool() const {
        return type() == TapeType::True;
    }

    bool isNull() const {
        return type() == TapeType::Null;
    }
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
    std::vector<uint32_t> structuralIndices;
public:
    Parser(ParsedDocument& docIn) : doc(docIn) {
        //should avoid any resizes
    }

    void parse() {
        ZoneScoped;
        buildStructuralIndices();
        buildTape();
    }

private:
    void buildStructuralIndices() {
        ZoneScoped;
        const __m128i lowTable128 = _mm_setr_epi8(16, 0, 0, 0, 0, 0, 0, 0,
                                                0, 8, 10, 4, 1, 12, 0, 0);
        const __m256i lowTable = _mm256_broadcastsi128_si256(lowTable128);

        const __m128i highTable128 = _mm_setr_epi8(8, 0, 17, 2, 0, 4, 0, 4,
                                                    0, 0, 0, 0, 0, 0, 0, 0);
        const __m256i highTable = _mm256_broadcastsi128_si256(highTable128);

        size_t realSize = doc.source.size() - 32;
        structuralIndices.reserve(realSize / 8);

        uint32_t prev_in_string = 0;

        for (size_t i = 0; i < realSize; i += 32) {
            __m256i chunk = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(doc.source.data() + i));

            // nibble classification
            __m256i lowNibbles  = _mm256_and_si256(chunk, _mm256_set1_epi8(0x0f));
            __m256i highNibbles = _mm256_and_si256(_mm256_srli_epi16(chunk, 4), _mm256_set1_epi8(0x0f));
            __m256i lowLookup   = _mm256_shuffle_epi8(lowTable, lowNibbles);
            __m256i highLookup  = _mm256_shuffle_epi8(highTable, highNibbles);
            __m256i classified  = _mm256_and_si256(lowLookup, highLookup);

            // extract structural mask (bits 0-2)
            __m256i structuralVec = _mm256_and_si256(classified, _mm256_set1_epi8(0b00000111));
            __m256i structuralNz  = _mm256_cmpgt_epi8(structuralVec, _mm256_setzero_si256());
            uint32_t S = _mm256_movemask_epi8(structuralNz);

            // extract whitespace mask (bits 3-4)
            __m256i whitespaceVec = _mm256_and_si256(classified, _mm256_set1_epi8(0b00011000));
            __m256i whitespaceNz  = _mm256_cmpgt_epi8(whitespaceVec, _mm256_setzero_si256());
            uint32_t W = _mm256_movemask_epi8(whitespaceNz);

            // extract quote mask
            __m256i quoteVec = _mm256_cmpeq_epi8(chunk, _mm256_set1_epi8('"'));
            uint32_t Q = _mm256_movemask_epi8(quoteVec);

            // build string region mask with carry from previous chunk
            // this would typically rely on the validated quotes concept, but we're ignoring that
            //   and treating all quotes as valid
            uint32_t R = Q;
            R ^= R << 1;
            R ^= R << 2;
            R ^= R << 4;
            R ^= R << 8;
            R ^= R << 16;
            R ^= prev_in_string;
            prev_in_string = (uint32_t)(-(int32_t)(R >> 31));

            // pseudostructural algorithm from SIMDJSON paper
            S = S & ~R;
            S = S | Q;
            uint32_t P = S | W;
            P = P << 1;
            P &= ~W & ~R;
            S = S | P;
            S &= ~(Q & ~R);

            // extract indices
            while (S) {
                const uint32_t bit = __builtin_ctz(S);
                const uint32_t idx = i + bit;
                if (idx < realSize) {
                    structuralIndices.push_back(i + bit);
                }
                S &= S - 1;
            }
        }

    }

    void buildTape() {
        ZoneScoped;
        //build the tape of values
        doc.tape.reserve(structuralIndices.size() + 1);

        std::vector<size_t> openStack;
        openStack.reserve(64);

        for (uint32_t idx : structuralIndices) {

            const char c = doc.source[idx];

            switch (c) {
                case '{': {
                    // ZoneScopedN("ObjectStart");
                    openStack.push_back(doc.tape.size());
                    doc.tape.push_back((uint64_t)TapeType::ObjectStart << 56);
                    break;
                }
                case '}': {
                    // ZoneScopedN("ObjectEnd");
                    size_t matchIdx = openStack.back();
                    openStack.pop_back();
                    doc.tape[matchIdx] |= doc.tape.size();
                    doc.tape.push_back(((uint64_t)TapeType::ObjectEnd<< 56) | matchIdx);
                    break;
                }
                case '[': {
                    // ZoneScopedN("ArrayStart");
                    openStack.push_back(doc.tape.size());
                    doc.tape.push_back((uint64_t)TapeType::ArrayStart<< 56);
                    break;
                }
                case ']': {
                    // ZoneScopedN("ArrayEnd");
                    size_t matchIdx = openStack.back();
                    openStack.pop_back();
                    doc.tape[matchIdx] |= doc.tape.size();
                    doc.tape.push_back(((uint64_t)TapeType::ArrayEnd<< 56) | matchIdx);
                    break;
                }
                case '"': {
                    // ZoneScopedN("String");
                    doc.tape.push_back(((uint64_t)TapeType::String << 56) | idx);
                    break;
                }
                case ':':
                case ',':
                    break;
                case 't': {
                    // ZoneScopedN("True");
                    doc.tape.push_back((uint64_t)TapeType::True << 56);
                    break;
                }
                case 'f': {
                    // ZoneScopedN("False");
                    doc.tape.push_back((uint64_t)TapeType::False << 56);
                    break;
                }
                case 'n': {
                    // ZoneScopedN("Null");
                    doc.tape.push_back((uint64_t)TapeType::Null << 56);
                    break;
                }
                default:
                    parseNumberLazy(idx);
                    break;
            }

        }

        doc.tape.push_back((uint64_t)TapeType::EndOfDocument << 56);
    }

    // parse up to 8 digits at once using SIMD
    uint32_t parse8Digits(const char* p) {
        ZoneScoped;
        __m128i chunk = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        
        // subtract '0' from each digit character
        __m128i zeros = _mm_set1_epi8('0');
        chunk = _mm_sub_epi8(chunk, zeros);
        
        // multiply alternating digits by 10 and add to neighbor
        // [d0,d1,d2,d3,d4,d5,d6,d7] -> [d0*10+d1, d2*10+d3, ...]
        __m128i mult1 = _mm_set_epi8(1,10,1,10,1,10,1,10,1,10,1,10,1,10,1,10);
        chunk = _mm_maddubs_epi16(chunk, mult1);
        
        // multiply alternating 16-bit values by 100 and add to neighbor
        // [v0,v1,v2,v3] -> [v0*100+v1, v2*100+v3]
        __m128i mult2 = _mm_set_epi16(1,100,1,100,1,100,1,100);
        chunk = _mm_madd_epi16(chunk, mult2);
        
        // pack 32-bit to 16-bit
        chunk = _mm_packus_epi32(chunk, chunk);
        
        // multiply alternating 16-bit values by 10000 and add
        __m128i mult3 = _mm_set_epi16(1,10000,1,10000,1,10000,1,10000);
        chunk = _mm_madd_epi16(chunk, mult3);
        
        return _mm_cvtsi128_si32(chunk);
    }

    void parseNumberLazy(uint32_t idx) {
        ZoneScoped;
        const char* p = doc.source.data() + idx;
        bool negative = *p == '-';
        if (negative) p++;
        
        const char* start = p;
        while (*p >= '0' && *p <= '9') {
            p++;
        }
        
        if (*p == '.' || *p == 'e' || *p == 'E') {
            // lazy float - just store offset, parse on access
            doc.tape.push_back((uint64_t)TapeType::Float << 56 | idx);
        } else {
            // eager int - parse now
            size_t numDigits = p - start;
            int64_t result = 0;
            if (numDigits >= 8) {
                result = parse8Digits(start);
                if (numDigits >= 16) {
                    result = result * 100000000LL + parse8Digits(start + 8);
                }
            } else {
                for (size_t i = 0; i < numDigits; i++) {
                    result = result * 10 + (start[i] - '0');
                }
            }
            if (negative) result = -result;
            doc.tape.push_back(((uint64_t)TapeType::Integer << 56) | (uint64_t)result);
        }
    }
};

//TODO: optimize both for memory usage

inline JsonDocument parse_string(std::string source) {
    ZoneScoped;
    source.resize(source.size() + 32, '\0');
    
    JsonDocument doc;
    doc.parsed.source = std::move(source);
    Parser parser(doc.parsed);
    parser.parse();
    return doc;
}

inline JsonDocument parse_file(const std::string& path) {
    ZoneScoped;
    std::ifstream file(path, std::ios::ate);
    if (!file) throw std::runtime_error("Could not open file: " + path);
    
    size_t fileSize = file.tellg();
    file.seekg(0);
    
    std::string source;
    source.reserve(fileSize + 32);
    source.assign((std::istreambuf_iterator<char>(file)),
                   std::istreambuf_iterator<char>());
    
    return parse_string(std::move(source));
}

}
