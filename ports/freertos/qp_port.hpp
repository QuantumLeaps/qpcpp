//============================================================================
// QP/C++ Real-Time Event Framework (RTEF)
//
// Copyright (C) 2005 Quantum Leaps, LLC. All rights reserved.
//
//                    Q u a n t u m  L e a P s
//                    ------------------------
//                    Modern Embedded Software
//
// SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-QL-commercial
//
// This software is dual-licensed under the terms of the open-source GNU
// General Public License, version 3 or later (GPL-3.0-or-later), or,
// alternatively, under the terms of one of the closed-source Quantum Leaps
// commercial licenses.
//
// Redistributions in source code must retain this top-level comment block.
//
// NOTE:
// The GPL does NOT permit distributing this code as part of proprietary
// (closed-source) programs. For such use, please contact Quantum Leaps for
// a commercial license, which is an alternative to the GPL designed
// explicitly for closed-source distribution.
//
// Quantum Leaps contact information:
// <www.state-machine.com/licensing>
// <info@state-machine.com>
//============================================================================
#ifndef QP_PORT_HPP_
#define QP_PORT_HPP_

#include "qp_config.hpp"  // QP configuration from the application

// no-return function specifier (C++11 Standard)
#define Q_NORETURN  [[ noreturn ]] void

// QActive customization for FreeRTOS
#define QACTIVE_EQUEUE_TYPE     QueueHandle_t
#define QACTIVE_OS_OBJ_TYPE     OsObject
#define QACTIVE_THREAD_TYPE     TaskHandle_t

// FreeRTOS requires the "FromISR" API in QP/C++
#define QF_ISR_API              1

// QF interrupt disabling/enabling (task level)
#define QF_INT_DISABLE()        taskDISABLE_INTERRUPTS()
#define QF_INT_ENABLE()         taskENABLE_INTERRUPTS()

#ifndef ESP_PLATFORM

// QF critical section for FreeRTOS (task level), see NOTE2
#define QF_CRIT_STAT
#define QF_CRIT_ENTRY()         taskENTER_CRITICAL()
#define QF_CRIT_EXIT()          taskEXIT_CRITICAL()
#define QF_CRIT_EST()           taskENTER_CRITICAL()

// include files -------------------------------------------------------------
#include "FreeRTOS.h"  // FreeRTOS master include file, see NOTE3
#include "task.h"      // FreeRTOS task management
#include "queue.h"     // FreeRTOS queue management

#else // ESP-IDF FreeRTOS (up to 2 cores), see NOTE5

// QF critical section for ESP-IDF (task level) with the QF spinlock
#define QF_CRIT_STAT
#define QF_CRIT_ENTRY()         taskENTER_CRITICAL(&QF_spinlock)
#define QF_CRIT_EXIT()          taskEXIT_CRITICAL(&QF_spinlock)
#define QF_CRIT_EST()           taskENTER_CRITICAL(&QF_spinlock)

// include files -------------------------------------------------------------
#include "freertos/FreeRTOS.h" // FreeRTOS master include file
#include "freertos/task.h"     // FreeRTOS task management
#include "freertos/queue.h"    // FreeRTOS queue management

#ifdef CONFIG_FREERTOS_SMP
    #error QP port to ESP-IDF supports only the ESP-IDF FreeRTOS kernel
#endif

// the spinlock of all QF critical sections, on all cores, see NOTE5
extern portMUX_TYPE QF_spinlock;

#endif // ESP_PLATFORM

struct OsObject {
    StaticQueue_t m_queue;
    StaticTask_t  m_task;

    // slot accounting for the FreeRTOS queue of the AO, see NOTE4
    uint16_t m_nUsed; // # events in queue + # slots reserved by posters
    uint16_t m_len;   // length of the queue [events]
#ifdef ESP_PLATFORM
    uint8_t m_core;   // core of the AO task + 1 (0: any core), see NOTE5
#endif
};

#include "qp.hpp"      // QP platform-independent public interface

// the "FromISR" versions of the QF APIs, see NOTE3
#ifdef Q_SPY
    #define PUBLISH_FROM_ISR(e_, pxHigherPrioTaskWoken_, sender_) \
        publishFromISR((e_), (pxHigherPrioTaskWoken_), (sender_))

    #define POST_FROM_ISR(e_, pxHigherPrioTaskWoken_, sender_) \
        postFromISR((e_), QP::QF::NO_MARGIN, \
                     (pxHigherPrioTaskWoken_), (sender_))

    #define POST_X_FROM_ISR(e_, margin_, pxHigherPrioTaskWoken_, sender_) \
        postFromISR((e_), (margin_), (pxHigherPrioTaskWoken_), (sender_))

    #if (QF_MAX_TICK_RATE > 0U)
    #define TICK_X_FROM_ISR(tickRate_, pxHigherPrioTaskWoken_, sender_) \
        tickFromISR((tickRate_), (pxHigherPrioTaskWoken_), (sender_))
    #endif // (QF_MAX_TICK_RATE > 0U)
#else
    #define PUBLISH_FROM_ISR(e_, pxHigherPrioTaskWoken_, dummy) \
        publishFromISR((e_), (pxHigherPrioTaskWoken_), nullptr)

    #define POST_FROM_ISR(e_, pxHigherPrioTaskWoken_, dummy) \
        postFromISR((e_), QP::QF::NO_MARGIN, (pxHigherPrioTaskWoken_), \
                     nullptr)

    #define POST_X_FROM_ISR(e_, margin_, pxHigherPrioTaskWoken_, dummy) \
        postFromISR((e_), (margin_), (pxHigherPrioTaskWoken_), nullptr)

    #if (QF_MAX_TICK_RATE > 0U)
    #define TICK_X_FROM_ISR(tickRate_, pxHigherPrioTaskWoken_, dummy) \
        tickFromISR((tickRate_), (pxHigherPrioTaskWoken_), nullptr)
    #endif // (QF_MAX_TICK_RATE > 0U)
#endif

#if (QF_MAX_TICK_RATE > 0U)
#define TICK_FROM_ISR(pxHigherPrioTaskWoken_, sender_) \
    TICK_X_FROM_ISR(0U, (pxHigherPrioTaskWoken_), (sender_))
#endif // (QF_MAX_TICK_RATE > 0U)

#ifdef QEVT_DYN_CTOR
    #define Q_NEW_FROM_ISR(evtT_, sig_, ...) \
        (new(QP::QF::newXfromISR_(sizeof(evtT_), QP::QF::NO_MARGIN, (sig_))) \
            evtT_(__VA_ARGS__))

    #define Q_NEW_X_FROM_ISR(e_, evtT_, margin_, sig_, ...) do {        \
        (e_) = static_cast<evtT_ *>(                                    \
                  QP::QF::newXfromISR_(static_cast<std::uint_fast16_t>( \
                      sizeof(evtT_)), (margin_), (sig_)));              \
        if ((e_) != nullptr) {                                          \
            new((e_)) evtT_(__VA_ARGS__);                               \
        }                                                               \
     } while (false)

#else // QEvt is a POD (Plain Old Datatype)
    #define Q_NEW_FROM_ISR(evtT_, sig_)                         \
        (static_cast<evtT_ *>(QP::QF::newXfromISR_(             \
                static_cast<std::uint_fast16_t>(sizeof(evtT_)), \
                QP::QF::NO_MARGIN, (sig_))))

    #define Q_NEW_X_FROM_ISR(e_, evtT_, margin_, sig_)          \
        ((e_) = static_cast<evtT_ *>(                           \
        QP::QF::newXfromISR_(sizeof(evtT_), (margin_), (sig_))))
#endif

namespace QP {

enum FreeRTOS_TaskAttrs {
    TASK_NAME_ATTR
#ifdef ESP_PLATFORM
    , TASK_CORE_ATTR // attr2: core number (0 or 1) or tskNO_AFFINITY
#endif
};

} // namespace QP

#ifndef ESP_PLATFORM // ESP-IDF provides its own hooks

// FreeRTOS hooks prototypes (not provided by FreeRTOS)
extern "C" {
#if (configUSE_IDLE_HOOK > 0)
    void vApplicationIdleHook(void);
#endif
#if (configUSE_TICK_HOOK > 0)
    void vApplicationTickHook(void);
#endif
#if (configCHECK_FOR_STACK_OVERFLOW > 0)
    void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName);
#endif
#if (configSUPPORT_STATIC_ALLOCATION > 0)
    void vApplicationGetIdleTaskMemory(StaticTask_t **ppxIdleTaskTCBBuffer,
                                       StackType_t **ppxIdleTaskStackBuffer,
                                       uint32_t *pulIdleTaskStackSize);
#endif
} // extern "C"

#endif // ndef ESP_PLATFORM

//============================================================================
// interface used only inside QF, but not in applications

#ifdef QP_IMPL
    #define FREERTOS_TASK_PRIO(qp_prio_) \
        ((UBaseType_t)((qp_prio_) + tskIDLE_PRIORITY))

    // FreeRTOS scheduler locking for QF_publish_() (task context only)
    #define QF_SCHED_STAT_
    #define QF_SCHED_LOCK_(prio_) (vTaskSuspendAll())
    #define QF_SCHED_UNLOCK_()    ((void)xTaskResumeAll())

    // QMPool operations
    #define QF_EPOOL_TYPE_ QMPool
    #define QF_EPOOL_INIT_(p_, poolSto_, poolSize_, evtSize_) \
            (p_).init((poolSto_), (poolSize_), (evtSize_))
    #define QF_EPOOL_EVENT_SIZE_(p_) ((p_).getBlockSize())
    #define QF_EPOOL_GET_(p_, e_, m_, qsId_) \
            ((e_) = static_cast<QEvt *>((p_).get((m_), (qsId_))))
    #define QF_EPOOL_PUT_(p_, e_, qsId_) ((p_).put((e_), (qsId_)))
    #define QF_EPOOL_USE_(ePool_)   ((ePool_)->getUse())
    #define QF_EPOOL_FREE_(ePool_)  ((ePool_)->getFree())
    #define QF_EPOOL_MIN_(ePool_)   ((ePool_)->getMin())

#endif // def QP_IMPL

//============================================================================
// NOTE2:
// The critical section definition applies only to the FreeRTOS "task level"
// APIs. The "FromISR" APIs are defined separately.
//
// NOTE3:
// The design of FreeRTOS requires using different APIs inside the ISRs
// (the "FromISR" variant) than at the task level. Accordingly, this port
// provides the "FromISR" variants for QP functions and "FROM_ISR" variants
// for QP macros to be used inside ISRs. ONLY THESE "FROM_ISR" VARIANTS
// ARE ALLOWED INSIDE ISRs AND CALLING THE TASK-LEVEL APIs IS AN ERROR.
//
// NOTE4:
// The FreeRTOS queue API is called outside the QF critical section, so the
// free slots reported by FreeRTOS can change between checking the margin and
// sending the event. Therefore the port counts the used slots itself: m_nUsed
// is incremented in the same critical section that checks the margin (which
// reserves the slot *before* the FreeRTOS call) and is decremented once for
// every received event and for every event refused by FreeRTOS. This applies
// to the task-level and to the "FromISR" APIs, which share the counter.
//
// m_nUsed can exceed m_len, because posting without margin is always counted
// and because a received event is counted until the AO task enters the
// critical section in QActive::get_(). For that reason (m_len - m_nUsed) must
// not be used without checking.
// Both members are 16-bit, which is the largest range of the native QEQueue
// (QEQueueCtr), regardless of QF_EQUEUE_CTR_SIZE. QActive::start()
// limits the queue length, so that m_nUsed cannot overflow.
//
// m_nUsed must never be smaller than the number of events in the RTOS queue,
// which is checked by assertions at every post and get. m_nUsed can be larger,
// because of the slots reserved by posters, so equality cannot be checked.
// Applications must not access the RTOS queue of an AO directly: events sent
// that way trip the assertions, but events removed that way (e.g., flushing
// the queue) are not detected and make posting with margin fail too early.
//
// NOTE5:
// ESP-IDF (detected by the macro ESP_PLATFORM, which ESP-IDF defines for all
// its builds) comes with its own FreeRTOS kernel, which runs tasks on up to
// two cores at the same time. Masking the interrupts stops only the local
// core. Therefore, on ESP-IDF, all QF critical sections, in tasks and in
// ISRs, take the one spinlock QF_spinlock, so that the slot accounting
// (NOTE4), the event pools, time events and subscriber lists are consistent
// across the cores. On a single-core chip (e.g., ESP32-C6) the spinlock
// costs nearly nothing. The other FreeRTOS kernel of ESP-IDF, the
// "Amazon SMP" option (CONFIG_FREERTOS_SMP), is not supported.
//
// Limitations on ESP-IDF:
// - QF_SCHED_LOCK_() (vTaskSuspendAll()) stops the task switching only on
//   the calling core. During QActive::publish_() a subscriber on the other
//   core can process the event before the remaining subscribers got it. The
//   event itself is protected by its reference counter.
// - The tasks of the AOs run on any core, unless QActive::setAttr() with
//   TASK_CORE_ATTR pins the AO to one core (before QActive::start()).
// - The AO tasks start only in QF::run() (the ESP-IDF scheduler runs
//   already when app_main() is called). QF::run() returns and app_main()
//   can end.
// - The QP code is in flash, so the "FromISR" APIs must not be called from
//   interrupts registered with ESP_INTR_FLAG_IRAM.
// - ESP-IDF fixes configMAX_PRIORITIES at 25, so QF_MAX_ACTIVE must not
//   exceed 25 (checked at compile time). The AO tasks get the FreeRTOS
//   priority QP-priority + tskIDLE_PRIORITY by default; ESP-IDF runs its own
//   tasks at high priorities (e.g., esp_timer 22, IPC 24), which keep
//   preempting AOs with lower FreeRTOS priorities.

#endif // QP_PORT_HPP_

