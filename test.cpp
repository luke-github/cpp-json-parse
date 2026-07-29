#ifdef TRACY_ENABLE
#include "third_party/tracy/public/tracy/Tracy.hpp"
#else
#define ZoneScoped
#define FrameMark
#endif

#include "jsonparse.hpp"
#include <iostream>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "usage: parser <file.json>\n";
        return 1;
    }

    std::ifstream file(argv[1]);
    if (!file) {
        std::cerr << "Could not open file: " << argv[1];
    }

    std::string source((std::istreambuf_iterator<char>(file)), 
                        std::istreambuf_iterator<char>());

    for (int i = 0; i < 1000; ++i) {
        FrameMark;
        auto doc = json::parse_view(source);
    }

    try {
    } catch (const std::bad_variant_access& e) {
        std::cerr << "Error: " << e.what() << "\n";
    }

    return 0;
}
