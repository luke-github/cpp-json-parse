#ifdef TRACY_ENABLE
#include "third_party/tracy/public/tracy/Tracy.hpp"
#else
#define ZoneScoped
#define FrameMark
#endif

#include "jsonparse.hpp"
#include <iostream>

int main(int argc, char* argv[]) {


    typedef unsigned char v8c __attribute__ (( vector_size(32) ));

    v8c a = {'[', '"', 'f', '}'};
    v8c b = {'[', 'f', 't', '}'};

    v8c c;
    c = a == b;

    for (int i = 0; i < 4; i++) {
        if (c[i]) {
            std::cout << "Match at index " << i << std::endl;
        }
    }

    return 0;
}
