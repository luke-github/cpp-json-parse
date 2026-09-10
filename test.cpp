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

//     std::string jsonString = R"({
//   "success": true,
//   "player": {
//     "uuid": "3fa85f6457174562b3fc2c963f66afa6",
//     "displayname": "string",
//     "rank": "ADMIN",
//     "packageRank": "MVP_PLUS",
//     "newPackageRank": "MVP_PLUS",
//     "monthlyPackageRank": "SUPERSTAR",
//     "firstLogin": 0,
//     "lastLogin": 0,
//     "lastLogout": 0,
//     "stats": {}
//   }
// })";
    std::string jsonString = R"({
    "name": "John Doe",
    "age": 30,
    "active": true,
    "score": 98.6,
    "address": {
        "street": "123 Main St",
        "city": "Springfield",
        "zip": "12345"
    },
    "tags": ["admin", "user", "moderator"],
    "loginCount": 1523,
    "metadata": null
    })";


    json::JsonDocument doc = json::parse_string(jsonString);

    #ifdef TRACY_ENABLE
    std::ifstream file("samples/twitter.json");
    std::string source((std::istreambuf_iterator<char>(file)),
                        std::istreambuf_iterator<char>());
    for (int i = 0; i < 1000; ++i) {
        ZoneScoped;
        std::string padded = source;
        padded.resize(padded.size() + 32, '\0');
        json::JsonDocument doc = json::parse_string(std::move(padded));
    }
    #endif

    return 0;
}
