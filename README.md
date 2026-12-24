# FreeRTOS extension

## Summary
- In this repo, I extend freeRTOS's scheduler with EDF, SRP, CBS, and multiprocessor support. 
- Went with a event-based scheduler where on new events, the scheduler is notified and acts accordingly.

## ROADMAP
- [x] Earliest Deadline First   (EDF)
- [x] Stack Resource Policy     (SRP)
- [x] Constant Bandwidth Server (CBS)
- [ ] Multiprocessor support

## DEV LOG
### LOG 1:
- I've managed to implement the base scheduler with FreeRTOS tasks, queue, and timers
- EDF is implemented by using a linear array where the scheduler would traverse throught the array and find the task with the earliest deadline.
- Regrets:
    - Wanted to use priority queue to get to O(log(n)) but was to complicated to implement on top of this

### LOG 2:
- Added logging system to see the execution of the scheduler more clearly

### LOG 3:
- Managed to implement SRP
- How it works is we traverse through the task list, if task is ready, we check if it passes the SRP gate check, if it does we then pass it through ESF
- Regrets:
    - Initially implemented a stack for global ceiling in order to not have to recompute it but it causes too many problems, so opt for linear pass to a new global ceiling everytime
    - Should stick to certain datatype instead of jumping around which causes too many headaches due to mismatch types

### LOG 4:
- Implemented CBS
- How it works is the cbs perminantly registered under our scheduler at slot 0, it can only be released by the server timer and not by the dispatcher timer. when it is released, would be counted as a normal task and can be preempted by EDF and SRP. For the budget, instead of reducing its budget one by one, opted for removing all the used budget at once at the end of a job execution.
- Regrets:
    - Was experimentign with whether the server should be indepent from the centralized scheduler which causes a lot of confusion and costs some time. Ended up goes with the centralized scheduler implementation.