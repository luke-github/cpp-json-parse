#ifdef TRACY_ENABLE
#include "third_party/tracy/public/tracy/Tracy.hpp"
#else
#define ZoneScoped
#define FrameMark
#endif

#include "jsonparse.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <chrono>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "usage: parser <file.json>\n";
        return 1;
    }

    std::ifstream file(argv[1]);
    if (!file) {
        std::cerr << "could not open file: " << argv[1] << "\n";
        return 1;
    }
    std::string source((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());


    auto start = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < 1000; ++i) {
        FrameMark;
        JsonParser parser(source);
        JsonValue json_value = parser.parse();
    }
    auto end = std::chrono::high_resolution_clock::now();

    auto ms = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

    std::cout << "Parsed JSON in " << ms.count() << " microseconds\n";

    try {
    } catch (const std::bad_variant_access& e) {
        std::cerr << "Error: " << e.what() << "\n";
    }

    return 0;
}
