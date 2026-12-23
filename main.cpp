#include "common.h"
#include <iomanip>
#include <iostream>
#include <sstream>

static void row(const char* label, const std::string& priority, const std::string& fcfs)
{
    std::cout << "  " << std::left << std::setw(24) << label << std::right
              << std::setw(25) << priority << std::setw(25) << fcfs << '\n';
}

static void counts(const char* label, long long priority, long long fcfs)
{
    row(label, std::to_string(priority), std::to_string(fcfs));
}

static std::string mean(long long total, int count)
{
    if (count == 0)
        return "N/A";
    std::ostringstream value;
    value << std::fixed << std::setprecision(count >= 1000 ? 3 : 2)
          << static_cast<double>(total) / count;
    return value.str();
}

static std::string fraction(long long total, int count)
{
    if (count == 0)
        return "";
    return " (" + std::to_string(total) + "/" + std::to_string(count) + ")";
}

static void meanRow(const char* label, long long pTotal, int pCount, long long fTotal, int fCount)
{
    std::string p = mean(pTotal, pCount);
    std::string f = mean(fTotal, fCount);
    std::string pInfo = fraction(pTotal, pCount);
    std::string fInfo = fraction(fTotal, fCount);
    // Leave a gap between columns even when a very long run has large totals.
    if (p.size() + pInfo.size() > 23 || f.size() + fInfo.size() > 23) {
        row(label, p, f);
        row("", pInfo, fInfo);
    } else {
        row(label, p + pInfo, f + fInfo);
    }
}

static std::string assigned(const Metrics& m)
{
    return std::to_string(m.assigned) + " / " + std::to_string(m.arrivals);
}

static void printComparison(const Metrics& p, const Metrics& f)
{
    const std::string rule(REPORT_WIDTH, '-');
    std::cout << std::string(REPORT_WIDTH, '=') << '\n';
    row("STRATEGY COMPARISON", "PRIORITY", "FCFS");
    std::cout << rule << '\n';
    counts("Emergencies", p.arrivals, f.arrivals);
    row("Assigned", assigned(p), assigned(f));
    counts("Picked up", p.reached, f.reached);
    counts("Delivered", p.delivered, f.delivered);
    counts("Pending", p.pending, f.pending);
    if (p.reached != p.delivered || f.reached != f.delivered)
        counts("Still on board", p.reached - p.delivered, f.reached - f.delivered);
    if (p.skipped || f.skipped)
        counts("Skipped events", p.skipped, f.skipped);
    counts("Final minute", p.endMinute, f.endMinute);

    std::cout << rule << "\n  PATIENT TIMES (minutes)\n";
    meanRow("Mean time to pickup", p.totalResponse, p.reached, f.totalResponse, f.reached);
    meanRow("Mean wait to assignment", p.totalWait, p.assigned, f.totalWait, f.assigned);
    row("Longest wait", p.assigned ? std::to_string(p.maxWait) : "N/A",
                        f.assigned ? std::to_string(f.maxWait) : "N/A");

    std::cout << rule << "\n  PROCESSING TIME (microseconds)\n";
    counts("Total decision time", p.decisionMicros, f.decisionMicros);
    meanRow("Mean per operation", p.decisionMicros, p.decisionCount, f.decisionMicros, f.decisionCount);
    std::cout << rule << "\n  Averages show (total/count). N/A means no samples.\n\n";
}

int main(int argc, char* argv[])
{
    bool detailed = true;
    const char* path = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--summary" && detailed)
            detailed = false;
        else if (!path && argv[i][0] != '-')
            path = argv[i];
        else {
            std::cerr << "Usage: " << argv[0] << " [scenario-file] [--summary]\n";
            return 1;
        }
    }
    if (!path)
        path = "scenario.txt";

    const std::string file(path);
    std::string name = file.substr(file.find_last_of("/\\") + 1);
    if (name.size() > 49)
        name = name.substr(0, 46) + "...";
    std::cout << '\n' << std::string(REPORT_WIDTH, '=') << "\n  AMBULANCE DISPATCH    /    "
              << name << '\n';
    if (detailed) {
        std::cout << std::string(REPORT_WIDTH, '=') << '\n'
                  << "  E = emergency    A = ambulance    H = hospital    Severity 5 = highest\n"
                  << "  Routes show location IDs. The fastest hospital with a free bed is chosen.\n"
                  << "  Unit score = pickup minutes (+5 for advanced units on basic calls).\n";
    }

    Metrics priority, fcfs;
    if (!runSimulation(path, PRIORITY, priority, detailed))
        return 1;
    if (!runSimulation(path, FCFS, fcfs, detailed))
        return 1;
    if (detailed)
        std::cout << '\n';
    printComparison(priority, fcfs);
    return 0;
}
