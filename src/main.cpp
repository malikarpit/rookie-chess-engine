// ============================================================================
// main.cpp — ChessBot Standalone Engine Executable
// ============================================================================

#include "uci/uci.hpp"
#include <iostream>

int main(int argc, char* argv[]) {
    std::ios_base::sync_with_stdio(false);
    std::cin.tie(nullptr);

    (void)argc;
    (void)argv;

    chess::UCIEngine engine(std::cout);
    engine.run(std::cin);

    return 0;
}
