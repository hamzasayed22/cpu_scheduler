#include "PriorityPreemptive.h"
#include <algorithm>
#include <climits>

SchedulerResult PriorityPreemptive::schedule(
    const std::vector<Process>& inputProcesses) {

    SchedulerResult result;

    if (inputProcesses.empty())
        return result;

    std::vector<Process> processes = inputProcesses;

    int n = processes.size();
    int completed = 0;
    int currentTime = 0;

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

        int selected = -1;
        int highestPriority = INT_MAX;

        for (int i = 0; i < n; i++) {

            if (processes[i].remainingTime <= 0 ||
                processes[i].arrivalTime > currentTime)
                continue;

            if (processes[i].priority < highestPriority) {

                highestPriority = processes[i].priority;
                selected = i;
            }
            else if (processes[i].priority == highestPriority &&
                     selected != -1) {
                if (processes[i].arrivalTime <
                    processes[selected].arrivalTime) {

                    selected = i;
                }
            }
        }
        if (selected == -1) {

            addSegment(-1, currentTime, currentTime + 1);

            currentTime++;
            continue;
        }
        processes[selected].remainingTime--;

        addSegment(
            processes[selected].id,
            currentTime,
            currentTime + 1
        );

        currentTime++;
        if (processes[selected].remainingTime == 0) {

            processes[selected].completionTime = currentTime;

            completed++;
        }
    }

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