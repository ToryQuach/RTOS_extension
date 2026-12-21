#include "scheduler.h"
#include "logger.h"

typedef enum {
    R_BUS = 0,
    R_MEM,
    R_COUNT
} resourceID_t;

#define RES_MASK(r)      (1U << (r))
#define SEC_TO_TICKS(s)  ((TickType_t)((s) * configTICK_RATE_HZ))

#define T1_PERIOD   SEC_TO_TICKS(8)
#define T1_DEADLINE SEC_TO_TICKS(8)
#define T1_OFFSET   SEC_TO_TICKS(0)

#define T2_PERIOD   SEC_TO_TICKS(4)
#define T2_DEADLINE SEC_TO_TICKS(4)
#define T2_OFFSET   SEC_TO_TICKS(1)

#define T3_PERIOD   SEC_TO_TICKS(2)
#define T3_DEADLINE SEC_TO_TICKS(2)
#define T3_OFFSET   SEC_TO_TICKS(2)

#if defined(__ARM_ARCH) || defined(__GNUC__)
  #define CPU_NOP() __asm volatile("nop")
#else
  #define CPU_NOP() ((void)0)
#endif

/* Burn CPU ticks directly so EDF/SRP preemption is observable */
static void burn_ticks(TickType_t ticks) {
    TickType_t start = xTaskGetTickCount();
    while ((xTaskGetTickCount() - start) < ticks) {
        CPU_NOP();
    }
}

static void task1(void) {
    /* Longest deadline; holds R_BUS across preemption window, then nests R_MEM */
    takeLock(R_BUS);
    burn_ticks(SEC_TO_TICKS(1));

    takeLock(R_MEM);
    burn_ticks(SEC_TO_TICKS(1));
    giveLock(R_MEM);

    burn_ticks(SEC_TO_TICKS(0.2));
    giveLock(R_BUS);

    LOG_INFO("TASK 1", "Done!");
}

static void task2(void) {
    /* Medium deadline; contends with task1 on R_MEM */
    burn_ticks(SEC_TO_TICKS(0.1));

    takeLock(R_MEM);
    burn_ticks(SEC_TO_TICKS(0.3));
    giveLock(R_MEM);

    LOG_INFO("TASK 2", "Done!");
}

static void task3(void) {
    /* Shortest deadline; contends with task1 on R_BUS */
    burn_ticks(SEC_TO_TICKS(0.1));

    takeLock(R_BUS);
    burn_ticks(SEC_TO_TICKS(0.2));
    giveLock(R_BUS);

    LOG_INFO("TASK 3", "Done!");
}

int main(void) {
    loggerInit(tskIDLE_PRIORITY + 3, 512);

    schedulerStart();

    registerTask(1, T1_PERIOD, T1_DEADLINE, T1_OFFSET, task1,
                 RES_MASK(R_BUS) | RES_MASK(R_MEM));
    registerTask(2, T2_PERIOD, T2_DEADLINE, T2_OFFSET, task2,
                 RES_MASK(R_MEM));
    registerTask(3, T3_PERIOD, T3_DEADLINE, T3_OFFSET, task3,
                 RES_MASK(R_BUS));

    vTaskStartScheduler();
    return 0;
}