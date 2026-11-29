// CPU Scheduler core.
//
//   Part 1: Priority Preemptive
//   Part 2: Priority + Round Robin (time quantum = 2)
//
// Two ways to run it:
//   cpu_scheduler           Interactive console mode (asks for the part first).
//   cpu_scheduler --json    Non-interactive mode used by server.py:
//                             stdin : "<part> <n> [quantum]" then n lines
//                                     "arrival burst priority"
//                                     (quantum is optional, default 2, used by part 2)
//                             stdout: one JSON object (or {"error": "..."} with exit code 1)
//
// Convention: a LOWER priority number means a HIGHER priority.

#include <algorithm>
#include <climits>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "algorithm/PriorityPreemptive.h"
#include "algorithm/PriorityRoundRobin.h"
#include "core/Process.h"
#include "core/SchedulerResult.h"

namespace {

constexpr int PART_PREEMPTIVE = 1;
constexpr int PART_ROUND_ROBIN = 2;

// Safety limit: the Gantt chart grows with the total burst time
// (Round Robin creates one segment per quantum), so refuse absurd inputs.
constexpr long long MAX_TOTAL_BURST = 1000000;

// ---------------------------------------------------------------- helpers

std::string partName(int part, int quantum) {
    return part == PART_PREEMPTIVE
               ? "Priority Preemptive"
               : "Priority Round Robin (Quantum = " +
                     std::to_string(quantum) + ")";
}

std::string segmentLabel(int processId) {
    return processId == -1 ? "IDLE" : "P" + std::to_string(processId);
}

// Checks the input before it reaches the algorithms.
void validateProcesses(const std::vector<Process>& processes) {
    if (processes.empty())
        throw std::invalid_argument("At least one process is required.");

    long long total = 0;
    long long lastArrival = 0;

    for (const Process& p : processes) {
        if (p.arrivalTime < 0)
            throw std::invalid_argument(
                "P" + std::to_string(p.id) + ": arrival time must be >= 0.");
        if (p.burstTime <= 0)
            throw std::invalid_argument(
                "P" + std::to_string(p.id) + ": burst time must be > 0.");
        total += p.burstTime;
        lastArrival = std::max<long long>(lastArrival, p.arrivalTime);
    }

    if (total > MAX_TOTAL_BURST)
        throw std::invalid_argument(
            "Total burst time is too large (maximum " +
            std::to_string(MAX_TOTAL_BURST) + ").");

    // All times are stored in int, so make sure the timeline cannot overflow.
    if (lastArrival + total > INT_MAX)
        throw std::invalid_argument(
            "Times are too large (the schedule would overflow).");
}

SchedulerResult runPart(int part, const std::vector<Process>& processes,
                        int quantum) {
    validateProcesses(processes);

    return part == PART_PREEMPTIVE
               ? PriorityPreemptive::schedule(processes)
               : PriorityRoundRobin::schedule(processes, quantum);
}

// ------------------------------------------------------ console output

void printGantt(const std::vector<GanttSegment>& chart) {
    const size_t maxLineWidth = 100;

    size_t i = 0;
    while (i < chart.size()) {

        std::string border = "+";
        std::string bar = "|";
        std::string times;

        auto putTime = [&](size_t column, int value) {
            if (times.size() < column)
                times.append(column - times.size(), ' ');
            times += std::to_string(value);
        };

        putTime(0, chart[i].startTime);

        size_t j = i;
        while (j < chart.size()) {

            std::string label = segmentLabel(chart[j].processId);
            size_t width = std::max(
                label.size(),
                std::max(std::to_string(chart[j].startTime).size(),
                         std::to_string(chart[j].endTime).size())) + 2;

            // Start a new row if this cell does not fit (but never leave
            // a row empty).
            if (j > i && bar.size() + width + 1 > maxLineWidth)
                break;

            size_t left = (width - label.size()) / 2;
            size_t right = width - label.size() - left;

            border += std::string(width, '-') + "+";
            bar += std::string(left, ' ') + label +
                   std::string(right, ' ') + "|";

            putTime(bar.size() - 1, chart[j].endTime);
            j++;
        }

        std::cout << border << "\n" << bar << "\n" << border << "\n"
                  << times << "\n";

        if (j < chart.size())
            std::cout << "\n";

        i = j;
    }
}

void printResults(const SchedulerResult& result) {
    std::cout << "\nGantt Chart:\n";
    printGantt(result.ganttChart);

    std::cout << "\n"
              << std::left
              << std::setw(10) << "Process"
              << std::setw(10) << "Arrival"
              << std::setw(10) << "Burst"
              << std::setw(10) << "Priority"
              << std::setw(12) << "Completion"
              << std::setw(12) << "Turnaround"
              << "Waiting\n"
              << std::string(74, '-') << "\n";

    for (const ProcessResult& p : result.processes) {
        std::cout << std::left
                  << std::setw(10) << segmentLabel(p.processId)
                  << std::setw(10) << p.arrivalTime
                  << std::setw(10) << p.burstTime
                  << std::setw(10) << p.priority
                  << std::setw(12) << p.completionTime
                  << std::setw(12) << p.turnaroundTime
                  << p.waitingTime << "\n";
    }

    std::cout << std::string(74, '-') << "\n"
              << "Average Waiting Time = " << std::fixed
              << std::setprecision(2) << result.averageWaitingTime << "\n";
}

// ---------------------------------------------------- interactive mode

// Reads one integer in [low, high]. Re-asks on invalid input.
// If allowEmpty is true, an empty line keeps the current value of `out`.
// Returns false if the input stream ends.
bool readInt(const std::string& prompt, long long low, long long high,
             int& out, bool allowEmpty = false) {
    while (true) {
        std::cout << prompt;

        std::string line;
        if (!std::getline(std::cin, line))
            return false;

        if (allowEmpty && line.find_first_not_of(" \t\r") == std::string::npos)
            return true;

        std::istringstream iss(line);
        long long value;
        std::string extra;

        if ((iss >> value) && !(iss >> extra) && value >= low &&
            value <= high) {
            out = static_cast<int>(value);
            return true;
        }

        std::cout << "  Invalid input. Enter an integer between " << low
                  << " and " << high << ".\n";
    }
}

int runInteractive() {
    std::cout << "=========== CPU Scheduler ===========\n"
              << "  1) Priority Preemptive\n"
              << "  2) Priority Round Robin (default Quantum = "
              << PriorityRoundRobin::TIME_QUANTUM << ", you can change it)\n"
              << "  (a lower priority number = a higher priority)\n"
              << "=====================================\n";

    while (true) {
        int part, n;

        if (!readInt("\nWhich part do you need? (1 or 2): ", 1, 2, part))
            return 0;

        // The quantum is 2 by default; the user may enter another value.
        int quantum = PriorityRoundRobin::TIME_QUANTUM;

        if (part == PART_ROUND_ROBIN &&
            !readInt("Time quantum (press Enter for " +
                         std::to_string(quantum) + "): ",
                     1, 1000000000, quantum, true))
            return 0;

        if (!readInt("Number of processes: ", 1, 1000000, n))
            return 0;

        std::vector<Process> processes;

        for (int i = 1; i <= n; i++) {
            int arrival, burst, priority;

            std::cout << "\nProcess P" << i << ":\n";

            if (!readInt("  Arrival time (>= 0): ", 0, 1000000000, arrival) ||
                !readInt("  Burst time   (> 0) : ", 1, 1000000000, burst) ||
                !readInt("  Priority           : ", INT_MIN, INT_MAX,
                         priority))
                return 0;

            processes.emplace_back(i, arrival, burst, priority);
        }

        try {
            SchedulerResult result = runPart(part, processes, quantum);

            std::cout << "\n--- " << partName(part, quantum) << " ---\n";
            printResults(result);
        } catch (const std::exception& e) {
            std::cout << "\nError: " << e.what() << "\n";
        }

        std::string again;
        std::cout << "\nRun again? (y/n): ";
        if (!std::getline(std::cin, again) || again.empty() ||
            (again[0] != 'y' && again[0] != 'Y'))
            return 0;
    }
}

// ----------------------------------------------------------- JSON mode

std::string jsonEscape(const std::string& text) {
    std::string out;
    for (char c : text) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:   out += c;
        }
    }
    return out;
}

void printJson(int part, int quantum, const SchedulerResult& result) {
    std::ostringstream out;

    out << "{\"algorithm\":\"" << jsonEscape(partName(part, quantum)) << "\",";

    if (part == PART_ROUND_ROBIN)
        out << "\"quantum\":" << quantum << ",";

    out << "\"gantt\":[";

    for (size_t i = 0; i < result.ganttChart.size(); i++) {
        const GanttSegment& s = result.ganttChart[i];
        if (i) out << ",";
        out << "{\"processId\":" << s.processId
            << ",\"label\":\"" << segmentLabel(s.processId) << "\""
            << ",\"start\":" << s.startTime
            << ",\"end\":" << s.endTime << "}";
    }

    out << "],\"processes\":[";

    for (size_t i = 0; i < result.processes.size(); i++) {
        const ProcessResult& p = result.processes[i];
        if (i) out << ",";
        out << "{\"id\":" << p.processId
            << ",\"arrival\":" << p.arrivalTime
            << ",\"burst\":" << p.burstTime
            << ",\"priority\":" << p.priority
            << ",\"completion\":" << p.completionTime
            << ",\"turnaround\":" << p.turnaroundTime
            << ",\"waiting\":" << p.waitingTime << "}";
    }

    out << std::fixed << std::setprecision(4);
    out << "],\"averageWaitingTime\":" << result.averageWaitingTime << "}";

    std::cout << out.str() << "\n";
}

int runJson() {
    try {
        long long part, n;
        long long quantum = PriorityRoundRobin::TIME_QUANTUM;

        // First line: "<part> <count> [quantum]"
        std::string header;
        std::getline(std::cin, header);
        std::istringstream headerStream(header);

        if (!(headerStream >> part >> n))
            throw std::invalid_argument(
                "Malformed input: expected '<part> <count> [quantum]'.");

        if (headerStream >> quantum && (quantum <= 0 || quantum > INT_MAX))
            throw std::invalid_argument(
                "Quantum must be a positive integer.");

        if (part != PART_PREEMPTIVE && part != PART_ROUND_ROBIN)
            throw std::invalid_argument("Part must be 1 or 2.");

        if (n <= 0)
            throw std::invalid_argument("Process count must be positive.");

        std::vector<Process> processes;

        for (long long i = 1; i <= n; i++) {
            long long arrival, burst, priority;

            if (!(std::cin >> arrival >> burst >> priority))
                throw std::invalid_argument(
                    "Malformed input: expected 'arrival burst priority' for P" +
                    std::to_string(i) + ".");

            if (arrival < INT_MIN || arrival > INT_MAX ||
                burst < INT_MIN || burst > INT_MAX ||
                priority < INT_MIN || priority > INT_MAX)
                throw std::invalid_argument(
                    "P" + std::to_string(i) + ": value out of range.");

            processes.emplace_back(static_cast<int>(i),
                                   static_cast<int>(arrival),
                                   static_cast<int>(burst),
                                   static_cast<int>(priority));
        }

        printJson(static_cast<int>(part), static_cast<int>(quantum),
                  runPart(static_cast<int>(part), processes,
                          static_cast<int>(quantum)));
        return 0;

    } catch (const std::exception& e) {
        std::cout << "{\"error\":\"" << jsonEscape(e.what()) << "\"}\n";
        return 1;
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];

        if (arg == "--json")
            return runJson();

        if (arg == "--help" || arg == "-h") {
            std::cout << "Usage: cpu_scheduler [--json]\n"
                         "  (no option)  interactive console mode\n"
                         "  --json       read from stdin, write JSON to stdout\n";
            return 0;
        }
    }

    return runInteractive();
}
