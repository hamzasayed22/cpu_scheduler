#include "PriorityRoundRobin.h"

#include <algorithm>
#include <deque>
#include <map>
#include <numeric>
#include <stdexcept>
#include <string>

namespace {

constexpr int IDLE = -1;       // process id used for CPU idle time
constexpr int NO_PROCESS = -1; // "no process is running"

void validateInput(const std::vector<Process>& processes, int quantum) {
    if (quantum <= 0)
        throw std::invalid_argument("Time quantum must be positive.");

    for (const Process& p : processes) {
        if (p.arrivalTime < 0 || p.burstTime <= 0) {
            throw std::invalid_argument(
                "Process P" + std::to_string(p.id) +
                ": arrival time must be >= 0 and burst time must be > 0.");
        }
    }
}

// Runs one simulation. Processes are referred to by their index.
class Simulation {
public:
    Simulation(const std::vector<Process>& input, int quantum)
        : processes_(input),
          quantum_(quantum),
          arrivalOrder_(input.size()) {

        std::iota(arrivalOrder_.begin(), arrivalOrder_.end(), 0);
        std::stable_sort(arrivalOrder_.begin(), arrivalOrder_.end(),
                         [this](int a, int b) {
                             return processes_[a].arrivalTime <
                                    processes_[b].arrivalTime;
                         });
    }

    SchedulerResult run() {
        while (completed_ < processCount())
            step();

        return buildResult();
    }

private:
    // Ready queues by priority. std::map keeps keys sorted, so begin() is
    // always the highest priority (smallest number).
    using ReadyQueues = std::map<int, std::deque<int>>;

    std::vector<Process> processes_;
    int quantum_;
    std::vector<int> arrivalOrder_;  // process indices sorted by arrival
    size_t nextArrival_ = 0;         // position inside arrivalOrder_

    ReadyQueues ready_;
    SchedulerResult result_;

    int time_ = 0;
    int completed_ = 0;
    int current_ = NO_PROCESS;
    int quantumLeft_ = 0;

    int processCount() const { return static_cast<int>(processes_.size()); }

    bool hasPendingArrivals() const {
        return nextArrival_ < arrivalOrder_.size();
    }

    int nextArrivalTime() const {
        return processes_[arrivalOrder_[nextArrival_]].arrivalTime;
    }

    // One scheduling decision: admit, maybe preempt, pick, then run.
    void step() {
        admitArrivals();
        preemptIfHigherPriorityWaiting();

        if (current_ == NO_PROCESS && !dispatchNext()) {
            idleUntilNextArrival();
            return;
        }

        runCurrentProcess();
    }

    // Move every process that has arrived into its ready queue.
    void admitArrivals() {
        while (hasPendingArrivals() && nextArrivalTime() <= time_) {
            int index = arrivalOrder_[nextArrival_++];
            ready_[processes_[index].priority].push_back(index);
        }
    }

    void preemptIfHigherPriorityWaiting() {
        if (current_ == NO_PROCESS || ready_.empty())
            return;

        int currentPriority = processes_[current_].priority;

        if (ready_.begin()->first < currentPriority) {
            ready_[currentPriority].push_front(current_);
            current_ = NO_PROCESS;
        }
    }

    // Take the next process from the highest-priority queue.
    // Returns false if nothing is ready.
    bool dispatchNext() {
        if (ready_.empty())
            return false;

        auto queue = ready_.begin();
        current_ = queue->second.front();
        queue->second.pop_front();

        if (queue->second.empty())
            ready_.erase(queue);

        quantumLeft_ = quantum_;
        return true;
    }

    // Nothing is ready: jump straight to the next arrival.
    void idleUntilNextArrival() {
        int arrival = nextArrivalTime();
        addSegment(IDLE, time_, arrival);
        time_ = arrival;
    }

    void runCurrentProcess() {
        Process& process = processes_[current_];
        int slice = nextSliceLength(process);

        addSegment(process.id, time_, time_ + slice);

        time_ += slice;
        process.remainingTime -= slice;
        quantumLeft_ -= slice;

        // Arrivals at this instant are queued before the current process
        // is (possibly) put back at the end of its queue.
        admitArrivals();

        if (process.remainingTime == 0)
            finishCurrentProcess();
        else if (quantumLeft_ == 0)
            requeueCurrentProcess();
    }

    // Run until the process ends, its quantum ends, or a new process
    // arrives (so preemption is checked on time).
    int nextSliceLength(const Process& process) const {
        int slice = std::min(process.remainingTime, quantumLeft_);

        if (hasPendingArrivals())
            slice = std::min(slice, nextArrivalTime() - time_);

        return slice;
    }

    void finishCurrentProcess() {
        processes_[current_].completionTime = time_;
        completed_++;
        current_ = NO_PROCESS;
    }

    void requeueCurrentProcess() {
        ready_[processes_[current_].priority].push_back(current_);
        current_ = NO_PROCESS;
    }

    // Extend the previous segment if it is the same process, else add one.
    void addSegment(int processId, int start, int end) {
        auto& chart = result_.ganttChart;

        if (!chart.empty() && chart.back().processId == processId &&
            chart.back().endTime == start) {
            chart.back().endTime = end;
        } else {
            chart.push_back({processId, start, end});
        }
    }

    SchedulerResult buildResult() {
        double totalWaitingTime = 0;

        for (const Process& p : processes_) {
            int turnaround = p.completionTime - p.arrivalTime;
            int waiting = turnaround - p.burstTime;

            result_.processes.push_back({
                p.id, p.arrivalTime, p.burstTime, p.priority,
                p.completionTime, waiting, turnaround
            });

            totalWaitingTime += waiting;
        }

        result_.averageWaitingTime = totalWaitingTime / processCount();
        return result_;
    }
};

}  // namespace

SchedulerResult PriorityRoundRobin::schedule(
    const std::vector<Process>& processes, int quantum) {

    if (processes.empty())
        return SchedulerResult{};

    validateInput(processes, quantum);

    return Simulation(processes, quantum).run();
}
