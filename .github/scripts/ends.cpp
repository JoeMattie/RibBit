#include "EndOfProgram.h"

#include <cstring>

struct Global {
    ~Global() { std::puts("a global object was destroyed"); }
} global;

int main(int, char** arguments)
{
    for (int line = 0; line < 5000; ++line)
        std::cout << "cout " << line << '\n';
    std::printf("the last line of printf\n");
    std::cout << "the last line of cout";
    return iconsequence::test::endWith(std::atoi(arguments[1]));
}
