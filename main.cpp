#include "common.h"
#include <iostream>

int main(int argc, char* argv[])
{
    if (argc > 2) {
        std::cerr << "Usage: ambulance [scenario-file]\n";
        return 1;
    }

    const char* path = argc == 2 ? argv[1] : "scenario.txt";
    std::cout << "Ambulance Dispatch System | " << path << '\n';
    Metrics priority, fcfs;
    if (!runSimulation(path, PRIORITY, priority))
        return 1;
    if (!runSimulation(path, FCFS, fcfs))
        return 1;
    return 0;
}
