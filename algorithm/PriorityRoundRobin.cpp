#include "PriorityRoundRobin.h"

#include <algorithm>
#include <deque>
#include <map>
#include <stdexcept>

SchedulerResult PriorityRoundRobin::schedule(
    const std::vector<Process>& inputProcesses,
    int quantum
) {
    SchedulerResult result;

    if (inputProcesses.empty()) {
        return result;
    }

    if (quantum <= 0) {
        throw std::invalid_argument("Time quantum must be positive.");
    }

    std::vector<Process> processes = inputProcesses;

    int n = processes.size();
    int completed = 0;
    int currentTime = 0;

    std::map<int, std::deque<int>> readyQueues;

    int currentProcess = -1;
    int remainingQuantum = quantum;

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

        // Add newly arrived processes to their priority queues.
        for (int i = 0; i < n; i++) {
            if (processes[i].arrivalTime == currentTime) {
                readyQueues[processes[i].priority].push_back(i);
            }
        }

        // Preempt the current process if a higher-priority process arrives.
        if (currentProcess != -1 && !readyQueues.empty()) {
            int highestReadyPriority = readyQueues.begin()->first;

            if (highestReadyPriority < processes[currentProcess].priority) {
                readyQueues[processes[currentProcess].priority]
                    .push_front(currentProcess);

                currentProcess = -1;
            }
        }

        // Select the next process when the CPU is idle.
        if (currentProcess == -1) {

            if (readyQueues.empty()) {
                addSegment(-1, currentTime, currentTime + 1);

                currentTime++;
                continue;
            }

            auto it = readyQueues.begin();

            currentProcess = it->second.front();
            it->second.pop_front();

            if (it->second.empty()) {
                readyQueues.erase(it);
            }

            remainingQuantum = quantum;
        }

        // Execute the current process for one time unit.
        processes[currentProcess].remainingTime--;
        remainingQuantum--;

        addSegment(
            processes[currentProcess].id,
            currentTime,
            currentTime + 1
        );

        currentTime++;

        // Check whether the process has completed.
        if (processes[currentProcess].remainingTime == 0) {
            processes[currentProcess].completionTime = currentTime;

            completed++;
            currentProcess = -1;
        }
        // Move the process to the end of its priority queue when its quantum expires.
        else if (remainingQuantum == 0) {
            readyQueues[processes[currentProcess].priority]
                .push_back(currentProcess);

            currentProcess = -1;
        }
    }

    // Calculate waiting time and turnaround time for each process.
    double totalWaitingTime = 0;

    for (const Process& p : processes) {
        int turnaroundTime = p.completionTime - p.arrivalTime;
        int waitingTime = turnaroundTime - p.burstTime;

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