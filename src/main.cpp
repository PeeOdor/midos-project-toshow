#include <iostream>
#include "OS.h"
#include "Program.h"

int main(int argc, char* argv[])
{
    const char* filename = (argc > 1) ? argv[1] : "CombinedSamples.txt";

    OS os(2048, 256, 256); 

    os.memoryManager.mapPage(0xEF, 7, -1);

    loadProgram(os, filename);

    os.run();
    return 0;
}