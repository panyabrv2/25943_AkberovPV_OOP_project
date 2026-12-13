#include "checks.h"
#include <iostream>

int main(int argc, char** argv) {
    int passed = 0, failed = 0;
    for (const auto* group : {&checks::registration, &checks::matches, &checks::standings,
                              &checks::storage, &checks::reports}) {
        for (const auto& test : *group) {
            if (argc > 1 && test.name != std::string(argv[1])) continue;
            try {
                test.run();
                ++passed;
                std::cout << "OK    " << test.name << '\n';
            } catch (const std::exception& e) {
                ++failed;
                std::cerr << "FAIL  " << test.name << "  " << e.what() << '\n';
            }
        }
    }
    std::cout << passed << " passed, " << failed << " failed\n";
    return passed > 0 && !failed ? 0 : 1;
}
