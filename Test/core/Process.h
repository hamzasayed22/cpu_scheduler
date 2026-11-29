#ifndef PROCESS_H
#define PROCESS_H

#include <string>

struct Process {
    int id;
    int arrivalTime;
    int burstTime;
    int priority;

    int remainingTime;
    int waitingTime;
    int completionTime;

    Process(int id, int arrival, int burst, int priority)
        : id(id),
          arrivalTime(arrival),
          burstTime(burst),
          priority(priority),
          remainingTime(burst),
          waitingTime(0),
          completionTime(0) {}
};

#endif