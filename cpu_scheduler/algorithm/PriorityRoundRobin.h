#ifndef PRIORITY_ROUND_ROBIN_H
#define PRIORITY_ROUND_ROBIN_H

#include "../core/Process.h"
#include "../core/SchedulerResult.h"

#include <vector>

// Preemptive priority scheduling with Round Robin inside each priority level.
//
// Rules:
//  - A LOWER priority number means a HIGHER priority (same as PriorityPreemptive).
//  - The highest-priority ready process always runs.
//  - Processes with the same priority share the CPU in Round Robin.
//  - A higher-priority arrival preempts the running process, which returns to
//    the FRONT of its queue and gets a fresh quantum when it runs again.
//  - If a quantum ends exactly when a process arrives, the new process is
//    queued before the one whose quantum ended.
//
// Throws std::invalid_argument if quantum <= 0, or if a process has
// arrival < 0 or burst <= 0.
class PriorityRoundRobin {
public:
    static constexpr int TIME_QUANTUM = 2;

    static SchedulerResult schedule(const std::vector<Process>& processes,
                                    int quantum = TIME_QUANTUM);
};

#endif
