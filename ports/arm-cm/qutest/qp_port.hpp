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

// static assertion (C++11 Standard)
#define Q_ASSERT_STATIC(expr_)  static_assert((expr_), "QP static assert")

// QActive event queue type
#define QACTIVE_EQUEUE_TYPE  QEQueue
// QACTIVE_OS_OBJ_TYPE  not used in this port
// QACTIVE_THREAD_TYPE  not used in this port

// QF critical section (save-and-restore form; checks and error ids as in ARM Cortex-M)
#define QF_CRIT_STAT         QP::QF::QCritStatus critStat_;
#define QF_CRIT_ENTRY()      (critStat_ = QP::QF::critEntry())
#define QF_CRIT_EXIT()       (QP::QF::critExit(critStat_))
#define QF_CRIT_EST()        (static_cast<void>(QP::QF::critEntry()))

// QF "interrupt disabling/enabling" (checks and error ids as in ARM Cortex-M ports)
#define QF_INT_DISABLE()     (QP::QF::intDisable())
#define QF_INT_ENABLE()      (QP::QF::intEnable())

#ifdef QF_MEM_ISOLATE
    // Memory isolation requires the context-switch
    #define QF_ON_CONTEXT_SW   1U

    // Memory System setting
    #define QF_MEM_SYS() QF_onMemSys()

    // Memory Application setting
    #define QF_MEM_APP() QF_onMemApp()

    extern "C" void QF_onMemSys(void);
    extern "C" void QF_onMemApp(void);
#endif // QF_MEM_ISOLATE

// QF_LOG2 - built-in for ARMv7M+ architectures
#if (__ARM_ARCH > 6)
    #define QF_LOG2(n_) \
        (static_cast<std::uint_fast8_t>(32 - __builtin_clz((n_))))
#endif // (__ARM_ARCH > 6)

// include files -------------------------------------------------------------
#include "qp.hpp"        // QP platform-independent public interface

namespace QP {
namespace QF {
using QCritStatus = std::uint_fast8_t;
void intDisable(void);
void intEnable(void);
QCritStatus critEntry(void);
void critExit(QCritStatus critStat);
} // namespace QF
} // namespace QP

//============================================================================
// interface used only inside QF implementation, but not in applications

#ifdef QP_IMPL

// QUTest scheduler locking
#define QF_SCHED_STAT_ QP::QF::QSchedStatus lockStat_;
#define QF_SCHED_LOCK_(ceil_) (lockStat_ = QP::QF::schedLock((ceil_)))
#define QF_SCHED_UNLOCK_()    (QP::QF::schedUnlock(lockStat_))

namespace QP {
namespace QF {
using QSchedStatus = std::uint_fast8_t;
QSchedStatus schedLock(std::uint_fast8_t const ceiling);
void schedUnlock(QSchedStatus const prevCeil);
} // namespace QF
} // namespace QP

// native QEQueue operations
#define QACTIVE_EQUEUE_WAIT_(me_) (static_cast<void>(0))

// QUTest stub scheduler: mark the AO as ready to run (see qf_stub.cpp)
namespace QP {
namespace QF {
void readySetInsert_(std::uint_fast8_t const prio);
} // namespace QF
} // namespace QP
#define QACTIVE_EQUEUE_SIGNAL_(me_) \
    (QP::QF::readySetInsert_(static_cast<std::uint_fast8_t>((me_)->m_prio)))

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

#endif // QP_IMPL

#endif // QP_PORT_HPP_
