#ifndef PRIORITY_PREEMPTIVE_H
#define PRIORITY_PREEMPTIVE_H

#include "../core/Process.h"
#include "../core/SchedulerResult.h"

#include <vector>

class PriorityPreemptive {
public:
    static SchedulerResult schedule(const std::vector<Process>& processes);
};

#endif