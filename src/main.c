#include "scheduler.h"
#include "logger.h"

#define R_BUS            0
#define SEC_TO_TICKS(s)  ((TickType_t)((s) * configTICK_RATE_HZ))

/* Counts only ticks seen while running, so time spent preempted is not counted. */
static void burn(TickType_t ticks) {
    TickType_t last = xTaskGetTickCount();
    while (ticks > 0) {
        TickType_t now = xTaskGetTickCount();
        if (now != last) { last = now; --ticks; }
    }
}

#define LOG_AT(who, what) LOG_INFO(who, "%s at %lu", what, (unsigned long)xTaskGetTickCount())

/* Periodic: short deadline, needs R_BUS */
static void taskA(void) {
    LOG_AT("A", "start");
    LOG_AT("A", "lock");
    takeLock(R_BUS);
    burn(SEC_TO_TICKS(0.3));
    giveLock(R_BUS);
    burn(SEC_TO_TICKS(0.7));
    LOG_AT("A", "done");
}

/* Periodic: long deadline, holds R_BUS across A's release */
static void taskB(void) {
    LOG_AT("B", "start");
    LOG_AT("B", "lock");
    takeLock(R_BUS);
    burn(SEC_TO_TICKS(1.5));
    LOG_AT("B", "unlock");
    giveLock(R_BUS);
    burn(SEC_TO_TICKS(0.5));
    LOG_AT("B", "done");
}

/* Aperiodic jobs: no locks */
static void longJob(void) {
    LOG_AT("LONG", "start");
    burn(SEC_TO_TICKS(1.5));
    LOG_AT("LONG", "done");
}

static void shortJob(void) {
    LOG_AT("SHORT", "start");
    burn(SEC_TO_TICKS(0.2));
    LOG_AT("SHORT", "done");
}

static void submit(vFunc_t job) {
    if (!registerJob(job)) LOG_INFO("GEN", "job rejected");
}

/* Sends the aperiodic jobs, repeating every 16 s */
static void generator(void *arg) {
    (void)arg;
    TickType_t wake = 0;
    for (;;) {
        vTaskDelayUntil(&wake, SEC_TO_TICKS(4.2));
        submit(longJob);                    /* longer than Q */
        vTaskDelayUntil(&wake, SEC_TO_TICKS(5.8));
        submit(shortJob);                   /* two back to back */
        submit(shortJob);
        vTaskDelayUntil(&wake, SEC_TO_TICKS(6));
    }
}

int main(void) {
    loggerInit(tskIDLE_PRIORITY + 3, 512);
    schedulerStart();

    /*           ID  period           deadline         offset           func   resources */
    registerTask(1,  SEC_TO_TICKS(4), SEC_TO_TICKS(4), SEC_TO_TICKS(1), taskA, 1U << R_BUS);
    registerTask(2,  SEC_TO_TICKS(8), SEC_TO_TICKS(8), 0,               taskB, 1U << R_BUS);

    xTaskCreate(generator, "gen", 1024, NULL, 4, NULL);

    vTaskStartScheduler();
    return 0;
}