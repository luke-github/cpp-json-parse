#include "jsonparse.hpp"
#include "third_party/rapidjson/include/rapidjson/document.h"
#include <chrono>
#include <iostream>
#include <fstream>

int main() {
    std::ifstream file("samples/twitter.json");
    std::string source((std::istreambuf_iterator<char>(file)),
                        std::istreambuf_iterator<char>());

    int iterations = 1000;

    //my parser
    auto start = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < iterations; ++i) {
        std::string padded = source;
        padded.resize(padded.size() + 32, '\0');
        json::JsonDocument doc = json::parse_string(std::move(padded));
    }
    auto end = std::chrono::high_resolution_clock::now();
    auto myMs = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

    //rapidjson
    start = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < iterations; ++i) {
        rapidjson::Document doc;
        doc.Parse(source.c_str());
    }
    end = std::chrono::high_resolution_clock::now();
    auto rapidMs = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

    double fileSizeMB = source.size() / (1024.0 * 1024.0);

    std::cout << "my parser:  " << myMs << "ms, "
              << (fileSizeMB * iterations) / (myMs / 1000.0) << "MB/s\n";
    std::cout << "rapidjson:  " << rapidMs << "ms, "
              << (fileSizeMB * iterations) / (rapidMs / 1000.0) << "MB/s\n";
    std::cout << "ratio:      " << (double)rapidMs / myMs << "x faster than rapidjson\n";

    return 0;
}
