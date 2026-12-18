#include <iostream>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

int main()
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    std::cout << "FileDeduper 工程骨架已就绪" << std::endl;
    return 0;
}
