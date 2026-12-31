// The small program that an AI program such as Claude starts to reach the open Author. It passes each message on: lines
// of JSON from standard input go to Author, and its answers to standard output.
#include "instructor/assistant/bridge.hpp"

#include <iostream>
#include <string>

#ifdef _WIN32
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#endif

int main() {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    const instructor::assistant::Bridge bridge(instructor::assistant::ConnectionFile());
    for (std::string line; std::getline(std::cin, line);) {
        if (line.find_first_not_of(" \r") == std::string::npos) {
            continue;
        }
        if (const auto answer = bridge.Answer(line); !answer.empty()) {
            std::cout << answer << '\n' << std::flush;
        }
    }
    return 0;
}
