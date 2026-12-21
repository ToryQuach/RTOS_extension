#include "scheduler.h"
#include "logger.h"
#include "stack.h"
#include "queue.h"
#include "timers.h"

static const char* TAG = "SCHEDULER";

/* ---------- Config ---------- */

#define MAX_TASK                10
#define MAX_EVENT               10
#define MAX_SHARED_RESOURCE     10
#define MIN_PREEMPTION_LEVEL    UINT32_MAX
#define SCHEDULER_STACK_DEPTH   4096
#define SCHEDULER_PRIORITY      5
#define TASK_STACK_DEPTH        1024
#define TASK_DEFAULT_PRIORITY   3
#define TIMER_DEFAULT_PERIOD    5

#ifndef min
#define min(a, b) (((a) < (b)) ? (a) : (b))
#endif

/* ---------- State (owned by the scheduler task once started) ---------- */

static bool started = false;

static task_t  taskArr[MAX_TASK];
static int taskCount = 0;

static uint32_t resCelArr[MAX_SHARED_RESOURCE];
static stack_t resGlobalCel;

static int nextTaskToRelease = -1;
static int curRunningTask    = -1;

static TaskHandle_t  schedulerHandle;
static QueueHandle_t eventQueueHandle;
static TimerHandle_t timerHandle;

/* ---------- Scheduling logic (scheduler task only) ---------- */

// Pick the unready task with the earliest release and arm the one-shot timer for it.
static void getNextTaskToRelease(void){
    // Get task by the earliest next release time
    int best = -1;
    for (int i = 0; i < taskCount; ++i){
        if (taskArr[i].state != sUNREADY) continue;

        if (best == -1 || taskArr[i].nextRelease < taskArr[best].nextRelease)
            best = i;
    }

    nextTaskToRelease = best;
    if (best == -1){
        xTimerStop(timerHandle, 0);
        return;
    }

    // Re-arms the timer to wait until time to release next job
    TickType_t now = xTaskGetTickCount();
    TickType_t delay = (taskArr[best].nextRelease > now) ? taskArr[best].nextRelease - now : 1;
    xTimerChangePeriod(timerHandle, delay, 10);

    LOG_DEBUG(TAG, "Next release: %lu, now: %lu",
          (unsigned long)taskArr[best].nextRelease,
          (unsigned long)xTaskGetTickCount());
}

// EDF job selection
static int edfJobSelect(bool startedOnly){
    int best = -1;
    for (int i = 0; i < taskCount; ++i){
        task_t* t = &taskArr[i];

        if (t->state == sUNREADY) continue;

        if (!startedOnly || t->state != sRELEASED){
            if (best == -1 || t->absDeadline < taskArr[best].absDeadline)
                best = i;
        }
    }

    return best;
}

static void getNextJob(void){
    // Get next edf job
    int best = edfJobSelect(false);

    if (best == -1 || best == curRunningTask) return;

    task_t* t = &taskArr[best];
    bool firstRun = (t->state == sRELEASED);
    
    // SRP Gate
    if (firstRun){
        bool srpBlocked = false;
    
        // Check if the newly released job have higher static preemption level than the globa ceiling
        taskENTER_CRITICAL();
        if ((uint32_t)t->relDeadline >= stackPeek(&resGlobalCel))
            srpBlocked = true;
        taskEXIT_CRITICAL();
    
        // If srp blocked, get the next best job
        if (srpBlocked){
            LOG_DEBUG(TAG, "task %u is blocked by SRP", t->ID);

            best = edfJobSelect(true);
            if (best == -1){
                LOG_ERROR(TAG, "lock is leaked or corrupted ceiling");
                return;
            }

            if (best == curRunningTask) return;

            t = &taskArr[best];
            firstRun = false;
        }
    }

    // Run the next selected job
    if (curRunningTask != -1){
        task_t* old = &taskArr[curRunningTask];
        LOG_DEBUG(TAG, "task %u preempted by task %u (deadline %lu < %lu)",
                  old->ID, t->ID,
                  (unsigned long)t->absDeadline, (unsigned long)old->absDeadline);
        old->state = sPREEMPTED;
        vTaskSuspend(old->handle);
    }

    t->state = sRUNNING;
    curRunningTask = best;

    LOG_DEBUG(TAG, "task %u %s (deadline %lu)",
              t->ID,
              firstRun ? "started" : "resumed", (unsigned long)t->absDeadline);

    if (firstRun)
        xTaskNotifyGive(t->handle);   /* fresh job: blocked on notify */
    else
        vTaskResume(t->handle);       /* preempted job: suspended mid-func */
}

static void onJobComplete(void){
    task_t* t = &taskArr[curRunningTask];
    TickType_t now = xTaskGetTickCount();

    if (now > t->absDeadline)
        LOG_WARN(TAG, "task %u MISSED deadline %lu by %lu ticks",
                 t->ID,
                 (unsigned long)t->absDeadline, (unsigned long)(now - t->absDeadline));
    else
        LOG_DEBUG(TAG, "task %u completed (slack %lu)",
                  t->ID, (unsigned long)(t->absDeadline - now));

    t->nextRelease += t->period;
    t->absDeadline += t->period;
    t->state = sUNREADY;

    curRunningTask = -1;
}

/* ---------- FreeRTOS entry points ---------- */

static void schedulerTask(void* arg){
    (void)arg;

    event_t e;
    while (true)
    {
        if (xQueueReceive(eventQueueHandle, &e, portMAX_DELAY) != pdTRUE) continue;

        switch(e){
            case eTASK_REGISTERED:
                getNextTaskToRelease();
                 break;
            case eJOB_RELEASED:
                if (nextTaskToRelease != -1 && taskArr[nextTaskToRelease].nextRelease <= xTaskGetTickCount()){
                    taskArr[nextTaskToRelease].state = sRELEASED;
                    LOG_DEBUG(TAG, "task %u released",
                              taskArr[nextTaskToRelease].ID);
                } else {
                    LOG_DEBUG(TAG, "timer fired but no task due");
                }
                getNextTaskToRelease();
                getNextJob();
                break;
            case eJOB_COMPLETED:
                if (curRunningTask == -1){
                    LOG_WARN(TAG, "completion event with no running job");
                    break;
                }

                onJobComplete();
                getNextTaskToRelease();
                getNextJob();
                break;
            
            case eRES_UNLOCKED:
                getNextJob();
                break;
        }
    }
}

// Every task have its own FreeRTOS task
static void taskTask(void* arg){
    task_t* t = (task_t*)arg;

    while (true){
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        t->func();

        event_t e = eJOB_COMPLETED;
        xQueueSend(eventQueueHandle, &e, portMAX_DELAY);
    }
}

// Release a new job everytime timer runs out
static void timerCallback(TimerHandle_t xTimer){
    (void)xTimer;

    LOG_DEBUG(TAG, "Release timer fired");
    event_t e = eJOB_RELEASED;

    if (xQueueSend(eventQueueHandle, &e, 0) != pdTRUE)
        LOG_ERROR(TAG, "Failed to send release event");
}

/* ---------- Public API ---------- */

bool schedulerStart(void){
    if (started) return false;

    // Create event queue
    eventQueueHandle = xQueueCreate(MAX_EVENT, sizeof(event_t));
    if (eventQueueHandle == NULL){
        LOG_ERROR(TAG, "failed to create event queue");
        return false;
    }

    // Create timer
    timerHandle = xTimerCreate("Timer", TIMER_DEFAULT_PERIOD, pdFALSE, (void*)0, timerCallback);
    if (timerHandle == NULL){
        LOG_ERROR(TAG, "failed to create release timer");
        vQueueDelete(eventQueueHandle);
        return false;
    }

    // Initialize resCelArr
    for (int i = 0; i < MAX_SHARED_RESOURCE; ++i)
        resCelArr[i] = MIN_PREEMPTION_LEVEL;

    stackInitialize(&resGlobalCel);
    stackPush(&resGlobalCel, (uint32_t)MIN_PREEMPTION_LEVEL);

    // Create scheduler task
    if (xTaskCreate(schedulerTask, "Scheduler Task", SCHEDULER_STACK_DEPTH, NULL, SCHEDULER_PRIORITY, &schedulerHandle) != pdPASS){
        LOG_ERROR(TAG, "failed to create scheduler task");
        vQueueDelete(eventQueueHandle);
        xTimerDelete(timerHandle, portMAX_DELAY);

        return false;
    }

    LOG_DEBUG(TAG, "Scheduler Started!");
    started = true;
    return true;
}

void schedulerStop(void){
    if (!started) return;

    xTimerDelete(timerHandle, portMAX_DELAY);   /* first: no more events */

    for (int i = 0; i < taskCount; ++i)
        vTaskDelete(taskArr[i].handle);

    vTaskDelete(schedulerHandle);
    vQueueDelete(eventQueueHandle);

    taskCount = 0;
    curRunningTask = nextTaskToRelease = -1;
    started = false;

    LOG_DEBUG(TAG, "Scheduler stopped!");
}

bool registerTask(uint8_t ID, TickType_t period, TickType_t relDeadline, TickType_t offset, taskFunc func, uint32_t resBitMask){
    if (!started){
        LOG_ERROR(TAG, "registerTask(%u) before scheduler started", ID);
        return false;
    }

    if (taskCount >= MAX_TASK){
        LOG_ERROR(TAG, "registerTask(%u) failed: task table full (%d)", ID, MAX_TASK);
        return false;
    }

    // Create the new task
    taskArr[taskCount] = (task_t){
        .ID = ID,
        .period = period,
        .relDeadline = relDeadline,
        .nextRelease = offset,
        .func = func,
        .handle = NULL,
        .absDeadline = offset + relDeadline,
        .state = sUNREADY
    };

    // Create the task's rtos task
    char name[2] = {(char)('0' + ID), 0};
    if (xTaskCreate(taskTask, name, TASK_STACK_DEPTH, &taskArr[taskCount], TASK_DEFAULT_PRIORITY, &taskArr[taskCount].handle) != pdPASS){
        LOG_ERROR(TAG, "registerTask(%u) failed: xTaskCreate out of memory", ID);
        return false;
    }

    // Update the share resource table 
    for (int i = 0; i < MAX_SHARED_RESOURCE; ++i){
        if ((resBitMask >> i) & 1)
            resCelArr[i] = min(resCelArr[i], (uint32_t)relDeadline);
    }

    ++taskCount;

    event_t e = eTASK_REGISTERED;
    if (xQueueSend(eventQueueHandle, &e, 0) != pdTRUE)
        LOG_WARN(TAG, "event queue full, registration event dropped for task %u", ID);

    LOG_DEBUG(TAG, "registered task %u (period=%lu, deadline=%lu, offset=%lu)",
              ID, (unsigned long)period, (unsigned long)relDeadline, (unsigned long)offset);
    return true;
}

void takeLock(uint32_t ID){
    if (!started){
        LOG_ERROR(TAG, "takeLock(%u) before scheduler started", ID);
        return;
    }

    if (ID >= MAX_SHARED_RESOURCE){
        LOG_WARN(TAG, "ID %u is out of resource ID range", ID);
        return;
    }

    bool isPushed = false;

    taskENTER_CRITICAL();
    if (!stackIsFull(&resGlobalCel)){
        stackPush(&resGlobalCel, min(stackPeek(&resGlobalCel), resCelArr[ID]));
        isPushed = true;
    }
    taskEXIT_CRITICAL();

    if (!isPushed){
        LOG_ERROR(TAG, "resource %u failed to be locked", ID);
        configASSERT(isPushed);
        return;
    }

    LOG_DEBUG(TAG, "resource %u is locked", ID);
}

void giveLock(uint32_t ID){
    if (!started){
        LOG_ERROR(TAG, "giveLock(%u) before scheduler started", ID);
        return;
    }

    if (ID >= MAX_SHARED_RESOURCE){
        LOG_WARN(TAG, "ID %u is out of resource ID range", ID);
        return;
    }

    bool isPopped = false;

    taskENTER_CRITICAL();
    if (stackSize(&resGlobalCel) > 1){
        stackPop(&resGlobalCel);
        isPopped = true;
    }
    taskEXIT_CRITICAL();

    if (!isPopped){
        LOG_ERROR(TAG, "resource %u was never locked", ID);
        return;
    }

    event_t e = eRES_UNLOCKED;
    if (xQueueSend(eventQueueHandle, &e, portMAX_DELAY) != pdTRUE)
        LOG_WARN(TAG, "event queue full, unlock event dropped");

    LOG_DEBUG(TAG, "resource %u is unlocked", ID);
}