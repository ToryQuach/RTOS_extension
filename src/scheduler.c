#include "scheduler.h"
#include "logger.h"
#include "queue.h"
#include "timers.h"

static const char* TAG = "SCHEDULER";

/* ---------- Config ---------- */

// Table and queue sizes
#define MAX_TASK                10
#define MAX_JOB                 10
#define MAX_EVENT               32
#define MAX_SHARED_RESOURCE     10

// FreeRTOS tasks
#define SCHEDULER_STACK_DEPTH   4096
#define TASK_STACK_DEPTH        1024
#define SCHEDULER_PRIORITY      5
#define TASK_DEFAULT_PRIORITY   3
#define TIMER_DEFAULT_PERIOD    5

// Constant Bandwidth Server
#define SERVER_IDX              0   /* slot in taskArr */
#define SERVER_TASK_ID          0
#define SERVER_MAX_BUDGET       2
#define SERVER_PERIOD           10

// SRP
#define MIN_PREEMPTION_LEVEL    UINT32_MAX

#ifndef min
#define min(a, b) (((a) < (b)) ? (a) : (b))
#endif

/* ---------- State (owned by the scheduler task once started) ---------- */

static bool started = false;

// Scheduler
static TaskHandle_t  schedulerHandle;
static QueueHandle_t eventQueueHandle;
static TimerHandle_t timerHandle;

// Tasks (EDF)
static task_t taskArr[MAX_TASK];
static int taskCount         = 0;
static int nextTaskToRelease = -1;
static int curRunningTask    = -1;

// Shared resources (SRP)
static resource_t resArr[MAX_SHARED_RESOURCE];
static uint32_t globalCeiling;

// Constant Bandwidth Server
static QueueHandle_t serverJobQueueHandle;
static TimerHandle_t serverTimerHandle;
static uint32_t   serverCurBudget  = 0;
static uint32_t   serverPendingJob = 0;
static TickType_t since            = 0;

/* ---------- Scheduling: SRP + EDF ---------- */

// Update the global ceilling
static uint32_t updateSystemCeiling(void){
    uint32_t c = MIN_PREEMPTION_LEVEL;

    for (int i = 0; i < MAX_SHARED_RESOURCE; ++i)
        if (resArr[i].locked)
            c = min(c, resArr[i].ceiling);

    globalCeiling = c;
    return c;        
}

// SRP and EDF job selection
static int srpAndEdfJobSelect(void){
    int best = -1;

    taskENTER_CRITICAL();

    updateSystemCeiling();
    
    taskEXIT_CRITICAL();
    
    for (int i = 0; i < taskCount; ++i){
        task_t* t = &taskArr[i];

        if (t->state == sUNREADY) continue;

        // SRP gate
        if (t->state == sRELEASED && t->relDeadline >= globalCeiling) continue;

        if (best == -1 || t->absDeadline < taskArr[best].absDeadline)
            best = i;
    }

    return best;
}

static void getNextJob(void){
    // Get next edf job
    int best = srpAndEdfJobSelect();

    if (best == -1 || best == curRunningTask) return;

    task_t* t = &taskArr[best];
    bool firstRun = (t->state == sRELEASED);
    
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

/* ---------- Periodic tasks ---------- */

// Pick the unready task with the earliest release and arm the one-shot timer for it.
static void getNextTaskToRelease(void){
    // Get task by the earliest next release time
    int best = -1;
    for (int i = SERVER_IDX + 1; i < taskCount; ++i){ // Skip the server: jobs release it, not time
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

static void onJobRelease(void){
    if (nextTaskToRelease != -1 && taskArr[nextTaskToRelease].nextRelease <= xTaskGetTickCount()){
        taskArr[nextTaskToRelease].state = sRELEASED;
        LOG_DEBUG(TAG, "task %u released",
                  taskArr[nextTaskToRelease].ID);
    } else {
        LOG_DEBUG(TAG, "timer fired but no task due");
    }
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

    // check if server task
    if (curRunningTask == SERVER_IDX){
        --serverPendingJob;
        t->state = (serverPendingJob > 0) ? sRELEASED : sUNREADY;
    } else {
        t->nextRelease += t->period;
        t->absDeadline += t->period;
        t->state = sUNREADY;
    }
    curRunningTask = -1;
}

/* ---------- Constant Bandwidth Server ---------- */

static void onAperiodicArrived(void){
    if (serverPendingJob++ > 0) return;

    task_t* s = &taskArr[SERVER_IDX];
    TickType_t now = xTaskGetTickCount();
    if (s->absDeadline <= now || serverCurBudget * SERVER_PERIOD >= (s->absDeadline - now) * SERVER_MAX_BUDGET){
        s->absDeadline = now + SERVER_PERIOD;
        serverCurBudget = SERVER_MAX_BUDGET;
    }
    s->state = sRELEASED;
}

static void chargeBudget(void){
    TickType_t now = xTaskGetTickCount();

    // Remove all of the used budget at once instead of remove it every tick
    if (curRunningTask == SERVER_IDX)
        serverCurBudget -= min(serverCurBudget, now - since); 

    // Reset server budget if reaches 0
    if (serverCurBudget == 0){ 
        serverCurBudget = SERVER_MAX_BUDGET;
        taskArr[SERVER_IDX].absDeadline += SERVER_PERIOD;
    }
}

static void armBudgetTimer(void){
    since = xTaskGetTickCount();
    
    // Re-arm timer to charge budget at the end of its job
    if (curRunningTask == SERVER_IDX)
        xTimerChangePeriod(serverTimerHandle, serverCurBudget, 0);
    else
        xTimerStop(serverTimerHandle, 0);
}

/* ---------- FreeRTOS tasks ---------- */

static void schedulerTask(void* arg){
    (void)arg;

    event_t e;
    while (true)
    {
        if (xQueueReceive(eventQueueHandle, &e, portMAX_DELAY) != pdTRUE) continue;

        chargeBudget();

        switch(e){
            case eTASK_REGISTERED:
                getNextTaskToRelease();
                break;
            case eJOB_RELEASED:
                onJobRelease();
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

            case eAPERIODIC_ARRIVED:
                onAperiodicArrived();
                getNextJob();
                break;
            
            case eBUDGET_CHARGED:
                getNextJob();
                break;
        }

        armBudgetTimer();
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

// Server Task
static void serverTask(void){
    job_t j;
    if (xQueueReceive(serverJobQueueHandle, &j, 0) == pdTRUE)
        j.func();
}

/* ---------- Timer callbacks ---------- */

// Release a new job everytime timer runs out
static void releaseTimerCallback(TimerHandle_t xTimer){
    (void)xTimer;

    LOG_DEBUG(TAG, "Release timer fired");
    
    event_t e = eJOB_RELEASED;
    if (xQueueSend(eventQueueHandle, &e, 0) != pdTRUE)
        LOG_ERROR(TAG, "Failed to send release event");
}

// Charge the server budget when timer runs out
static void serverTimerCallback(TimerHandle_t xTimer){
    (void)xTimer;

    LOG_DEBUG(TAG, "Server timer fired");

    event_t e = eBUDGET_CHARGED;
    if (xQueueSend(eventQueueHandle, &e, 0) != pdTRUE)
        LOG_ERROR(TAG, "Failed to send budget charged event");
}

/* ---------- Public API: lifecycle ---------- */

bool schedulerStart(void){
    if (started) return false;
    
    // Create event queue
    eventQueueHandle = xQueueCreate(MAX_EVENT, sizeof(event_t));
    if (eventQueueHandle == NULL){
        LOG_ERROR(TAG, "failed to create event queue");
        schedulerStop();
        return false;
    }
    
    // Create timer
    timerHandle = xTimerCreate("Task Release Timer", TIMER_DEFAULT_PERIOD, pdFALSE, (void*)0, releaseTimerCallback);
    if (timerHandle == NULL){
        LOG_ERROR(TAG, "failed to create release timer");
        schedulerStop();
        return false;
    }
    
    // Create server charging timer
    serverTimerHandle = xTimerCreate("Server Timer", SERVER_PERIOD, pdFALSE, (void*)1, serverTimerCallback);
    if (serverTimerHandle == NULL){
        LOG_ERROR(TAG, "failed to create server timer");
        schedulerStop();
        return false;
    }
    
    // Initialize for SRP
    for (int i = 0; i < MAX_SHARED_RESOURCE; ++i){
        resArr[i].locked  = false;
        resArr[i].ceiling = MIN_PREEMPTION_LEVEL;
        resArr[i].owner   = NULL;
    }
    globalCeiling = MIN_PREEMPTION_LEVEL;

    // Create server job queue
    serverJobQueueHandle = xQueueCreate(MAX_JOB, sizeof(job_t));
    if (serverJobQueueHandle == NULL){
        LOG_ERROR(TAG, "failed to create server job queue");
        schedulerStop();
        return false;
    }

    // Create scheduler task
    if (xTaskCreate(schedulerTask, "Scheduler Task", SCHEDULER_STACK_DEPTH, NULL, SCHEDULER_PRIORITY, &schedulerHandle) != pdPASS){
        LOG_ERROR(TAG, "failed to create scheduler task");
        schedulerStop();
        return false;
    }

    started = true;
    
    // Register server task as the first task
    if (registerTask(SERVER_TASK_ID, SERVER_PERIOD, SERVER_PERIOD, 0, serverTask, 0x00000000) == false){
        LOG_ERROR(TAG, "failed to create server task");
        schedulerStop();
        return false;
    }
    
    
    LOG_DEBUG(TAG, "Scheduler Started!");
    return true;
}

void schedulerStop(void){
    // if (!started) return;

    if (timerHandle != NULL){
        xTimerDelete(timerHandle, portMAX_DELAY);
        timerHandle = NULL;
    }

    if (serverTimerHandle != NULL){
        xTimerDelete(serverTimerHandle, portMAX_DELAY);
        serverTimerHandle = NULL;
    }

    for (int i = 0; i < taskCount; ++i)
        if (taskArr[i].handle != NULL){
            vTaskDelete(taskArr[i].handle);
            taskArr[i].handle = NULL;
        }

    if (schedulerHandle != NULL){
        vTaskDelete(schedulerHandle);
        schedulerHandle = NULL;
    }

    if (serverJobQueueHandle != NULL){
        vQueueDelete(serverJobQueueHandle);
        serverJobQueueHandle = NULL;
    };

    if (eventQueueHandle != NULL){
        vQueueDelete(eventQueueHandle);
        eventQueueHandle = NULL; 
    }

    taskCount = 0;
    curRunningTask = nextTaskToRelease = -1;
    
    serverCurBudget    = 0;
    serverPendingJob   = 0;

    started = false;

    LOG_DEBUG(TAG, "Scheduler stopped!");
}

/* ---------- Public API: work ---------- */

bool registerTask(uint8_t ID, TickType_t period, TickType_t relDeadline, TickType_t offset, vFunc_t func, uint32_t resBitMask){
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

    taskENTER_CRITICAL();
    // Update the share resource table 
    for (int i = 0; i < MAX_SHARED_RESOURCE; ++i){
        if ((resBitMask >> i) & 1)
            resArr[i].ceiling = min(resArr[i].ceiling, (uint32_t)relDeadline);
    }
    
    ++taskCount;
    taskEXIT_CRITICAL();


    event_t e = eTASK_REGISTERED;
    if (xQueueSend(eventQueueHandle, &e, 0) != pdTRUE)
        LOG_WARN(TAG, "event queue full, registration event dropped for task %u", ID);

    LOG_DEBUG(TAG, "registered task %u (period=%lu, deadline=%lu, offset=%lu)",
              ID, (unsigned long)period, (unsigned long)relDeadline, (unsigned long)offset);
    return true;
}

bool registerJob(vFunc_t func){
    if (func == NULL || serverPendingJob >= MAX_JOB) return false;

    job_t job = {
        .arrivalTime = xTaskGetTickCount(),
        .func = func
    };
    
    if (xQueueSend(serverJobQueueHandle, &job, 10) != pdPASS)
        return false;

    event_t e = eAPERIODIC_ARRIVED;
    if (xQueueSend(eventQueueHandle, &e, portMAX_DELAY) != pdTRUE)
        LOG_WARN(TAG, "event queeu full, registration event dropped for task %u", SERVER_TASK_ID);

    LOG_DEBUG(TAG, "registered job");
    return true;
}

/* ---------- Public API: resources ---------- */

void takeLock(uint32_t ID){
    taskENTER_CRITICAL();
    if (!started){
        taskEXIT_CRITICAL();
        LOG_ERROR(TAG, "takeLock(%u) before scheduler started", ID);
        return;
    }

    if (ID >= MAX_SHARED_RESOURCE){
        taskEXIT_CRITICAL();
        LOG_WARN(TAG, "ID %u is out of resource ID range", ID);
        return;
    }



    if (resArr[ID].locked){
        taskEXIT_CRITICAL();
        LOG_ERROR(TAG, "resource %u is already locked", ID);
        return;
    }

    resArr[ID].locked = true;
    resArr[ID].owner  = xTaskGetCurrentTaskHandle();

    updateSystemCeiling();

    LOG_DEBUG(TAG, "resource %u is locked", ID);
    taskEXIT_CRITICAL();
}

void giveLock(uint32_t ID){
    taskENTER_CRITICAL();
    if (!started){
        taskEXIT_CRITICAL();
        LOG_ERROR(TAG, "giveLock(%u) before scheduler started", ID);
        return;
    }

    if (ID >= MAX_SHARED_RESOURCE){
        taskEXIT_CRITICAL();
        LOG_WARN(TAG, "ID %u is out of resource ID range", ID);
        return;
    }
    
    if (!resArr[ID].locked || resArr[ID].owner != xTaskGetCurrentTaskHandle()){
        taskEXIT_CRITICAL();
        LOG_ERROR(TAG, "resource %u is not held by caller", ID);
        return;
    }

    resArr[ID].locked = false;
    resArr[ID].owner = NULL;

    updateSystemCeiling();
    taskEXIT_CRITICAL();
    
    LOG_DEBUG(TAG, "resource %u is unlocked", ID);
    
    event_t e = eRES_UNLOCKED;
    if (xQueueSend(eventQueueHandle, &e, portMAX_DELAY) != pdTRUE)
        LOG_WARN(TAG, "event queue full, unlock event dropped");
}