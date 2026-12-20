# FreeRTOS extension

## Summary
In this repo, I extend freeRTOS's scheduler with EDF, SRP, CBS, and multiprocessor support.

## ROADMAP
- [x] Earliest Deadline First   (EDF)
- [ ] Stack Resource Policy     (SRP)
- [ ] Constant Bandwidth Server (CBS)
- [ ] Multiprocessor support

## DEV LOG
### LOG 1:
- I've managed to implement the base scheduler with FreeRTOS tasks, queue, and timers
- EDF is implemented by using a linear array where the scheduler would traverse throught the array and find the task with the earliest deadline.
- Regrets: Wanted to use priority queue to get to O(log(n)) but was to complicated to implement on top of this

### LOG 2:
- Added logging system to see the execution of the scheduler more clearly