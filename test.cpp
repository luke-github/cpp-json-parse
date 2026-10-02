#include "jsonparse.hpp"
#include "third_party/simdjson/singleheader/simdjson.h"
#include <chrono>
#include <iostream>
#include <fstream>

int main() {
    std::ifstream file("samples/twitter.json");
    std::string source((std::istreambuf_iterator<char>(file)),
                        std::istreambuf_iterator<char>());

    // your parser
    uint64_t myChecksum = 0;
    auto start = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < 1000; ++i) {
        std::string padded = source;
        padded.resize(padded.size() + 32, '\0');
        json::JsonDocument doc = json::parse_string(std::move(padded));
        //TODO sum values
    }
    auto end = std::chrono::high_resolution_clock::now();
    auto myMs = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

    // simdjson
    uint64_t simdChecksum = 0;
    simdjson::ondemand::parser simdParser;
    simdjson::padded_string json = simdjson::padded_string::load("samples/twitter.json");
    
    start = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < 1000; ++i) {
        auto doc = simdParser.iterate(json);
        // traverse everything
        for (auto field : doc.get_object()) {
            auto val = field.value();
            // recurse into nested objects/arrays
        }
    }
    end = std::chrono::high_resolution_clock::now();
    auto simdMs = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

    double fileSizeMB = source.size() / (1024.0 * 1024.0);

    std::cout << "my parser:  " << myMs << "ms, " 
              << (fileSizeMB * 1000) / myMs << "MB/s\n";
    std::cout << "simdjson:   " << simdMs << "ms, "
              << (fileSizeMB * 1000) / simdMs << "MB/s\n";
    std::cout << "ratio:      " << (double)myMs / simdMs << "x slower\n";

    return 0;
}
