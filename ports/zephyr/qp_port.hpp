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

#include "qp_config.hpp"   // QP configuration from the application
#include <zephyr/kernel.h> // Zephyr kernel API

// no-return function specifier (C++11 Standard)
#define Q_NORETURN  [[ noreturn ]] void

// QActive event queue and thread types
#define QACTIVE_EQUEUE_TYPE  struct k_msgq
#define QACTIVE_THREAD_TYPE  struct k_thread
#define QACTIVE_OS_OBJ_TYPE  QZephyrCtr // see NOTE3

// QF critical section entry/exit for Zephyr, see NOTE1
#define QF_CRIT_STAT         k_spinlock_key_t key_;
#define QF_CRIT_ENTRY()      ((key_) = k_spin_lock(&QP::QF::spinlock))
#define QF_CRIT_EXIT()       k_spin_unlock(&QP::QF::spinlock, key_)
#define QF_CRIT_EST()        static_cast<void>(k_spin_lock(&QP::QF::spinlock))

// Q_PRINTK() macro to avoid conflicts with Zephyr's printk()
// when Q_SPY configuration is used
#ifndef Q_SPY
#define Q_PRINTK(fmt_, ...)  printk(fmt_, ##__VA_ARGS__)
#else
#define Q_PRINTK(dummy, ...) static_cast<void>(0)
#endif

// include files -------------------------------------------------------------
// slot accounting for the Zephyr queue of an Active Object, see NOTE3
struct QZephyrCtr {
    uint16_t m_nUsed; // # events in the queue plus # slots reserved by posters
    uint16_t m_len;   // length of the queue [events]
};

#include "qp.hpp"          // QP platform-independent public interface

namespace QP {
namespace QF {

// Zephyr spinlock for QF critical section
extern struct k_spinlock spinlock;

#if defined(QF_IDLE) || defined(Q_SPY)
void onIdle();
#endif

} // namespace QF
} // namespace QP

//============================================================================
// interface used only inside QF implementation, but not in applications
#ifdef QP_IMPL

// scheduler locking, see NOTE2
#define QF_SCHED_STAT_
#define QF_SCHED_LOCK_(dummy) do { \
    if (!k_is_in_isr()) { \
        k_sched_lock();   \
    }                     \
} while (false)

#define QF_SCHED_UNLOCK_() do { \
    if (!k_is_in_isr()) { \
        k_sched_unlock(); \
    }                     \
} while (false)

// QMPool operations
#define QF_EPOOL_TYPE_  QMPool
#define QF_EPOOL_INIT_(p_, poolSto_, poolSize_, evtSize_) \
    (p_).init((poolSto_), (poolSize_), (evtSize_))
#define QF_EPOOL_EVENT_SIZE_(p_)  ((p_).getBlockSize())
#define QF_EPOOL_GET_(p_, e_, m_, qsId_) \
    ((e_) = static_cast<QEvt *>((p_).get((m_), (qsId_))))
#define QF_EPOOL_PUT_(p_, e_, qsId_) ((p_).put((e_), (qsId_)))
#define QF_EPOOL_USE_(ePool_)     ((ePool_)->getUse())
#define QF_EPOOL_FREE_(ePool_)    ((ePool_)->getFree())
#define QF_EPOOL_MIN_(ePool_)     ((ePool_)->getMin())

#endif // QP_IMPL

//============================================================================
// NOTE1:
// This QP port to Zephyr assumes that Active Objects will use only the
// preemptive Zephyr priorities [0..(CONFIG_NUM_PREEMPT_PRIORITIES - 1U)].
// In this priority numbering, the QP AO priority p maps to the Zephyr
// priority (QF_MAX_ACTIVE - p). The highest QP priority QF_MAX_ACTIVE maps
// to Zephyr priority 0 (highest) and the QP priority 1 (lowest) maps to
// (QF_MAX_ACTIVE - 1). With the QF idle loop (QF_IDLE or Q_SPY), the lowest
// preemptive priority (CONFIG_NUM_PREEMPT_PRIORITIES - 1U) is reserved for
// the idle loop (see QActive::start() in qf_port.cpp).
//
// NOTE2:
// Zephyr does not support selective scheduler locking up to a given
// priority ceiling. Therefore, this port uses global Zephyr scheduler lock.
// CAUTION: In an SMP configuration (CONFIG_SMP), k_sched_lock() prevents
// preemption only on the calling CPU, so threads on the other CPUs keep
// running. The QF scheduler lock is then NOT a lock across the CPUs. The
// QF critical section (k_spin_lock()) remains safe on SMP.
//
// NOTE3:
// The Zephyr queue API is called outside the QF critical section, so the free
// slots reported by Zephyr can change between checking the margin and sending
// the event. Therefore the port counts the used slots itself: m_nUsed is
// incremented in the same critical section that checks the margin (which
// reserves the slot *before* the Zephyr call) and is decremented once for
// every received event and for every event refused by Zephyr.
//
// m_nUsed can exceed m_len for two reasons: posting without margin is always
// counted, and Zephyr hands an event directly to a waiting thread without
// using a slot, while m_nUsed counts the event until the thread runs. For
// that reason (m_len - m_nUsed) must not be used without checking.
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

#endif // QP_PORT_HPP_
