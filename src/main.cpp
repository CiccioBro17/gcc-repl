#include <iostream>

#include "repl/repl.h"

int main() {
    grepl::Repl repl(std::cin, std::cout, std::cerr);
    return repl.run();
}
