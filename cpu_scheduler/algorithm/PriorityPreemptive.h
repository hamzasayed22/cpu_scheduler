#ifndef PRIORITY_ROUND_ROBIN_H
#define PRIORITY_ROUND_ROBIN_H

#include "../core/Process.h"
#include "../core/SchedulerResult.h"

#include <vector>

// Priority scheduling (preemptive) combined with Round Robin.
//
//  * The ready process with the HIGHEST priority always runs.
//    Convention: a LOWER number means a HIGHER priority (1 is more urgent
//    than 5). This is the same convention used by PriorityPreemptive.
//  * Processes that share the same priority run Round Robin
//    with the given time quantum (default: 2).
//  * A newly arrived process with a higher priority preempts the running one.
//    The preempted process goes back to the FRONT of its priority queue and
//    gets a fresh quantum when it runs again.
//  * When a quantum expires at the same instant a new process arrives, the
//    new process is queued BEFORE the expired one (standard RR convention).
//
// Throws std::invalid_argument if a process has arrival < 0 or burst <= 0,
// or if quantum <= 0.
class PriorityRoundRobin {
public:
    static constexpr int TIME_QUANTUM = 2;

    static SchedulerResult schedule(const std::vector<Process>& processes,
                                    int quantum = TIME_QUANTUM);
};

#endif
