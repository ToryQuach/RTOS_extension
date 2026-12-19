/*
 * FreeRTOS Kernel <DEVELOPMENT BRANCH> (tuned for POSIX / WSL)
 * Copyright (C) 2021 Amazon.com, Inc. or its affiliates. All Rights Reserved.
 *
 * SPDX-License-Identifier: MIT
 *
 * https://www.FreeRTOS.org
 * https://github.com/FreeRTOS
 */

#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

/******************************************************************************/
/* Hardware description related definitions. **********************************/
/******************************************************************************/

#define configCPU_CLOCK_HZ                                ( ( unsigned long ) 20000000 )

/******************************************************************************/
/* Scheduling behaviour related definitions. **********************************/
/******************************************************************************/

#define configTICK_RATE_HZ                              100
#define configUSE_PREEMPTION                            1
#define configUSE_TIME_SLICING                          1
#define configUSE_PORT_OPTIMISED_TASK_SELECTION         0
#define configUSE_TICKLESS_IDLE                         0
#define configMAX_PRIORITIES                            10 

/* POSIX pthread stacks need more headroom than bare-metal MCU defaults. */
#define configMINIMAL_STACK_SIZE                        1024
#define configMAX_TASK_NAME_LEN                         16
#define configTICK_TYPE_WIDTH_IN_BITS                   TICK_TYPE_WIDTH_32_BITS
#define configIDLE_SHOULD_YIELD                         1
#define configTASK_NOTIFICATION_ARRAY_ENTRIES           1
#define configQUEUE_REGISTRY_SIZE                       0
#define configENABLE_BACKWARD_COMPATIBILITY             0
#define configNUM_THREAD_LOCAL_STORAGE_POINTERS         0
#define configUSE_MINI_LIST_ITEM                        1
#define configSTACK_DEPTH_TYPE                          size_t
#define configMESSAGE_BUFFER_LENGTH_TYPE                size_t
#define configHEAP_CLEAR_MEMORY_ON_FREE                 1
#define configSTATS_BUFFER_MAX_LENGTH                   0xFFFF
#define configUSE_NEWLIB_REENTRANT                      0

/******************************************************************************/
/* Software timer related definitions. ****************************************/
/******************************************************************************/

#define configUSE_TIMERS                                1
#define configTIMER_TASK_PRIORITY                       ( configMAX_PRIORITIES - 1 )
#define configTIMER_TASK_STACK_DEPTH                    ( configMINIMAL_STACK_SIZE * 2 )
#define configTIMER_QUEUE_LENGTH                        10

/******************************************************************************/
/* Event Group & Stream Buffer definitions. ***********************************/
/******************************************************************************/

#define configUSE_EVENT_GROUPS                          1
#define configUSE_STREAM_BUFFERS                        1

/******************************************************************************/
/* Memory allocation related definitions. *************************************/
/******************************************************************************/

#define configSUPPORT_STATIC_ALLOCATION                 1
#define configSUPPORT_DYNAMIC_ALLOCATION                1
#define configTOTAL_HEAP_SIZE                           ( 128 * 1024 )
#define configAPPLICATION_ALLOCATED_HEAP                0
#define configSTACK_ALLOCATION_FROM_SEPARATE_HEAP       0
#define configENABLE_HEAP_PROTECTOR                     0 

/* Kernel V11.0.0+: provides idle/timer static buffers. Remove on older kernels. */
#define configKERNEL_PROVIDED_STATIC_MEMORY             1

/******************************************************************************/
/* Hook and callback function related definitions. ****************************/
/******************************************************************************/

#define configUSE_IDLE_HOOK                             0
#define configUSE_TICK_HOOK                             0
#define configUSE_MALLOC_FAILED_HOOK                    0
#define configUSE_DAEMON_TASK_STARTUP_HOOK              0
#define configUSE_SB_COMPLETED_CALLBACK                 0
#define configCHECK_FOR_STACK_OVERFLOW                  0 

/******************************************************************************/
/* Run time and task stats gathering related definitions. *********************/
/******************************************************************************/

#define configGENERATE_RUN_TIME_STATS                   0
#define configUSE_TRACE_FACILITY                        0
#define configUSE_STATS_FORMATTING_FUNCTIONS            0

/******************************************************************************/
/* Co-routine related definitions. ********************************************/
/******************************************************************************/

#define configUSE_CO_ROUTINES                           0
#define configMAX_CO_ROUTINE_PRIORITIES                 1

/******************************************************************************/
/* Debugging assistance. ******************************************************/
/******************************************************************************/

#define configASSERT( x )                               \
    do {                                                \
        if( ( x ) == 0 )                                \
        {                                               \
            abort();                                    \
        }                                               \
    } while( 0 )

/******************************************************************************/
/* Unused / non-POSIX port guards. ********************************************/
/******************************************************************************/

#define configENABLE_TRUSTZONE                          0
#define configRUN_FREERTOS_SECURE_ONLY                  0
#define configENABLE_MPU                                0
#define configENABLE_FPU                                0
#define configENABLE_MVE                                0
#define configCHECK_HANDLER_INSTALLATION                0

/******************************************************************************/
/* SMP definitions (single-core POSIX port). **********************************/
/******************************************************************************/

#define configRUN_MULTIPLE_PRIORITIES                   0
#define configUSE_CORE_AFFINITY                         0
#define configTASK_DEFAULT_CORE_AFFINITY                tskNO_AFFINITY
#define configUSE_TASK_PREEMPTION_DISABLE               0
#define configUSE_PASSIVE_IDLE_HOOK                     0
#define configTIMER_SERVICE_TASK_CORE_AFFINITY          tskNO_AFFINITY
#define configIDLE_AFFINITY                             0

/******************************************************************************/
/* Feature & API inclusions. ************************************************/
/******************************************************************************/

#define configUSE_TASK_NOTIFICATIONS                    1
#define configUSE_MUTEXES                               1
#define configUSE_RECURSIVE_MUTEXES                     1
#define configUSE_COUNTING_SEMAPHORES                   1
#define configUSE_QUEUE_SETS                            0
#define configUSE_APPLICATION_TASK_TAG                  0
#define configUSE_POSIX_ERRNO                           1

#define INCLUDE_vTaskPrioritySet                        1
#define INCLUDE_uxTaskPriorityGet                       1
#define INCLUDE_vTaskDelete                             1
#define INCLUDE_vTaskSuspend                            1
#define INCLUDE_xTaskDelayUntil                         1
#define INCLUDE_vTaskDelay                              1
#define INCLUDE_xTaskGetSchedulerState                  1
#define INCLUDE_xTaskGetCurrentTaskHandle               1
#define INCLUDE_uxTaskGetStackHighWaterMark             0
#define INCLUDE_xTaskGetIdleTaskHandle                  0
#define INCLUDE_eTaskGetState                           0
#define INCLUDE_xTimerPendFunctionCall                  0
#define INCLUDE_xTaskAbortDelay                         0
#define INCLUDE_xTaskGetHandle                          0
#define INCLUDE_xTaskResumeFromISR                      1

#endif /* FREERTOS_CONFIG_H */