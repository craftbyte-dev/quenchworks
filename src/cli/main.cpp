#include <iostream>
#include <string>
#include <vector>

#include "quenchworks/cli.hpp"

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    // newlines as they are, so what is written on Windows matches what is written elsewhere
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stdin), _O_BINARY);
#endif
    std::vector<std::string> words(argv + 1, argv + argc);
    return qw::cli::run(words, std::cin, std::cout, std::cerr);
}
