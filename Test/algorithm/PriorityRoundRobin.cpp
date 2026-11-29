#include "PriorityRoundRobin.h"

#include <map>
#include <deque>
#include <algorithm>

SchedulerResult PriorityRoundRobin::schedule(
    const std::vector<Process>& inputProcesses) {

    SchedulerResult result;

    if (inputProcesses.empty())
        return result;

    std::vector<Process> processes = inputProcesses;

    int n = processes.size();
    int completed = 0;
    int currentTime = 0;

    // Each priority has its own Round Robin queue.
    std::map<int, std::deque<int>> readyQueues;

    int currentProcess = -1;
    int remainingQuantum = TIME_QUANTUM;

    auto addSegment = [&](int processId, int start, int end) {

        if (!result.ganttChart.empty() &&
            result.ganttChart.back().processId == processId &&
            result.ganttChart.back().endTime == start) {

            result.ganttChart.back().endTime = end;
        }
        else {
            result.ganttChart.push_back({processId, start, end});
        }
    };

    while (completed < n) {

        // Add newly arrived processes.
        for (int i = 0; i < n; i++) {

            if (processes[i].arrivalTime == currentTime) {

                readyQueues[processes[i].priority].push_back(i);
            }
        }

        // Check if a higher-priority process has arrived.
        if (currentProcess != -1 && !readyQueues.empty()) {

            int highestReadyPriority = readyQueues.begin()->first;

            if (highestReadyPriority <
                processes[currentProcess].priority) {

                // Preempt the current process.
                readyQueues[processes[currentProcess].priority]
                    .push_front(currentProcess);

                currentProcess = -1;
            }
        }

        // Select the next process if the CPU is free.
        if (currentProcess == -1) {

            if (readyQueues.empty()) {

                addSegment(-1, currentTime, currentTime + 1);

                currentTime++;
                continue;
            }

            auto it = readyQueues.begin();

            currentProcess = it->second.front();

            it->second.pop_front();

            // Remove empty priority queues.
            if (it->second.empty()) {
                readyQueues.erase(it);
            }

            // Start a fresh quantum only when selecting a process
            // from the ready queue.
            remainingQuantum = TIME_QUANTUM;
        }

        // Execute for one time unit.
        processes[currentProcess].remainingTime--;

        remainingQuantum--;

        addSegment(
            processes[currentProcess].id,
            currentTime,
            currentTime + 1
        );

        currentTime++;

        // Process completed.
        if (processes[currentProcess].remainingTime == 0) {

            processes[currentProcess].completionTime = currentTime;

            completed++;

            currentProcess = -1;
        }

        // Time quantum expired.
        else if (remainingQuantum == 0) {

            readyQueues[processes[currentProcess].priority]
                .push_back(currentProcess);

            currentProcess = -1;
        }
    }

    // Calculate waiting and turnaround times.
    double totalWaitingTime = 0;

    for (const Process& p : processes) {

        int turnaroundTime =
            p.completionTime - p.arrivalTime;

        int waitingTime =
            turnaroundTime - p.burstTime;

        result.processes.push_back({
            p.id,
            p.arrivalTime,
            p.burstTime,
            p.priority,
            p.completionTime,
            waitingTime,
            turnaroundTime
        });

        totalWaitingTime += waitingTime;
    }

    result.averageWaitingTime = totalWaitingTime / n;

    return result;
}