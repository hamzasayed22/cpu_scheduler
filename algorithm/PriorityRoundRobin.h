
#ifndef PRIORITY_ROUND_ROBIN_H
#define PRIORITY_ROUND_ROBIN_H

#include "../core/Process.h"
#include "../core/SchedulerResult.h"

#include <vector>

class PriorityRoundRobin {
public:
    static constexpr int TIME_QUANTUM = 2;

    static SchedulerResult schedule(
        const std::vector<Process>& processes,
        int quantum = TIME_QUANTUM
    );
};

#endif // PRIORITY_ROUND_ROBIN_H
