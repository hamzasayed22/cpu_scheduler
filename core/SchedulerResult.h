#ifndef SCHEDULER_RESULT_H
#define SCHEDULER_RESULT_H

#include <vector>

struct GanttSegment {
    int processId;  
    int startTime;
    int endTime;
};
struct ProcessResult {
    int processId;
    int arrivalTime;
    int burstTime;
    int priority;
    int completionTime;
    int waitingTime;
    int turnaroundTime;
};
struct SchedulerResult {
    std::vector<GanttSegment> ganttChart;
    std::vector<ProcessResult> processes;
    double averageWaitingTime = 0.0;
};

#endif