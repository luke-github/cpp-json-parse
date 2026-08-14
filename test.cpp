#include <cstdint>
#ifdef TRACY_ENABLE
#include "third_party/tracy/public/tracy/Tracy.hpp"
#else
#define ZoneScoped
#define FrameMark
#endif

#include "jsonparse.hpp"
#include <iostream>

int main(int argc, char* argv[]) {

    std::string jsonString = R"({
  "success": true,
  "player": {
    "uuid": "3fa85f6457174562b3fc2c963f66afa6",
    "displayname": "string",
    "rank": "ADMIN",
    "packageRank": "MVP_PLUS",
    "newPackageRank": "MVP_PLUS",
    "monthlyPackageRank": "SUPERSTAR",
    "firstLogin": 0,
    "lastLogin": 0,
    "lastLogout": 0,
    "stats": {}
  }
})";

    json::JsonDocument doc = json::parse_string(jsonString);

    for (uint32_t n : doc.parsed.structuralIndices) {
        std::cout << n << " " << jsonString[n] << "\n";
    }

    return 0;
}
