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
#define QP_IMPL             // this is QP implementation
#include "qp_port.hpp"      // QP port
#include "qp_pkg.hpp"       // QP package-scope internal interface
#include "qsafe.h"          // QP Functional Safety (FuSa) Subsystem
#ifdef Q_SPY                // QS software tracing enabled?
    #include "qs_port.hpp"  // QS port
    #include "qs_pkg.hpp"   // QS facilities for pre-defined trace records
#else
    #include "qs_dummy.hpp" // disable the QS software tracing
#endif // Q_SPY

// protection against including this source file in a wrong project
#ifndef QV_HPP_
    #error Source file included in a project NOT based on the QV kernel
#endif // QV_HPP_

// unnamed namespace for local definitions with internal linkage
namespace {
Q_DEFINE_THIS_MODULE("qv")
} // unnamed namespace

//============================================================================
namespace QP {

QV QV::priv_;

//............................................................................
QV::QV() noexcept
 :  readySet()
{}

//----------------------------------------------------------------------------
namespace QF {

//............................................................................
void QF_INIT_CFGCHK_() {
#ifdef QV_INIT
    QV_INIT(); // port-specific initialization of the QV kernel
#endif
}
//............................................................................
int_t run() {
    QS_FLUSH(); // flush the trace buffer produced during the startup

    QF_INT_DISABLE();
#ifdef Q_SPY
    // produce the QS_QF_RUN trace record
    QS::beginRec_(static_cast<std::uint_fast8_t>(QS_QF_RUN));
    QS::endRec_();
#endif // Q_SPY

#ifdef QV_START
    QV_START(); // port-specific startup of the QV kernel
#endif

#if (defined QF_ON_CONTEXT_SW) || (defined Q_SPY)
    std::uint_fast8_t pprev = 0U; // previous prio.

#ifdef QF_ON_CONTEXT_SW
    // officially switch to the idle context
    QF_onContextSw(nullptr, nullptr);
#endif // def QF_ON_CONTEXT_SW

#endif // (defined QF_ON_CONTEXT_SW) || (defined Q_SPY)

    // Application callback: configure and enable individual interrupts.
    // NOTE: called with interrupts disabled and returns also
    // with interrupts disabled
    onStartup();

    for (;;) { // QV event-loop...
        if (QV::priv_.readySet.notEmpty()) { // any AOs ready to run?
            // find the maximum prio. AO ready to run
            std::uint_fast8_t const p = QV::priv_.readySet.findMax();
            QActive * const a = QActive_registry_[p];

            // the AO must be registered at prio. p
            Q_ASSERT_INCRIT(330, a != nullptr);

#if (defined QF_ON_CONTEXT_SW) || (defined Q_SPY)
            if (p != pprev) { // changing threads?

                QS_BEGIN_PRE(QS_SCHED_NEXT, p)
                    QS_TIME_PRE(); // timestamp
                    QS_2U8_PRE(static_cast<std::uint8_t>(p),
                               static_cast<std::uint8_t>(pprev));
                QS_END_PRE()

#ifdef QF_ON_CONTEXT_SW
                QF_onContextSw(((pprev != 0U)
                               ? QActive_registry_[pprev]
                               : nullptr), a);
#endif // QF_ON_CONTEXT_SW

                pprev = p; // update previous prio.
            }
#endif // (defined QF_ON_CONTEXT_SW) || (defined Q_SPY)

            QF_INT_ENABLE();

            QEvt const * const e = a->get_(); // queue not empty
            // dispatch e to the AO's state machine (virtual call)
            a->dispatch(e, p);
#if (QF_MAX_EPOOL > 0U)
            QF::gc(e); // check if the event is garbage, and collect it if so
#endif
            QF_INT_DISABLE();

            if (a->m_eQueue.isEmpty()) { // empty queue?
                QV::priv_.readySet.remove(p);
            }
        }
        else { // no AO ready to run --> idle
#if (defined QF_ON_CONTEXT_SW) || (defined Q_SPY)
            if (pprev != 0U) {
                QS_BEGIN_PRE(QS_SCHED_IDLE, pprev)
                    QS_TIME_PRE();    // timestamp
                    QS_U8_PRE(static_cast<std::uint8_t>(pprev));
                QS_END_PRE()

#ifdef QF_ON_CONTEXT_SW
                QF_onContextSw(QActive_registry_[pprev], nullptr);
#endif // QF_ON_CONTEXT_SW

                pprev = 0U; // update previous prio.
            }
#endif // (defined QF_ON_CONTEXT_SW) || (defined Q_SPY)

            // QV::onIdle() must be called with interrupts DISABLED because
            // the determination of the idle condition can change at any time
            // by an interrupt posting events to a queue.
            //
            // NOTE: QV::onIdle() MUST enable interrupts internally, ideally
            // atomically with putting the CPU into a power-saving mode.
            QV::onIdle();

            QF_INT_DISABLE(); // disable interrupts before looping back
        }
    }
}

} // namespace QF

//----------------------------------------------------------------------------
void QActive::start(
    QPrioSpec const prioSpec,
    QEvtPtr * const qSto,
    std::uint_fast16_t const qLen,
    void * const stkSto,
    std::uint_fast16_t const stkSize,
    void const * const par)
{
    Q_UNUSED_PAR(stkSto);  // not needed in QV
    Q_UNUSED_PAR(stkSize); // not needed in QV

    QF_CRIT_STAT
    QF_CRIT_ENTRY();

    // the AO must be constructed (the state is set by the constructor)
    Q_REQUIRE_INCRIT(900, m_state.fun != nullptr);

    // stack storage must NOT be provided for the AO (QV does not need it)
    Q_REQUIRE_INCRIT(910, stkSto == nullptr);
    QF_CRIT_EXIT();

    m_prio  = static_cast<std::uint8_t>(prioSpec & 0xFFU); // QF-prio.
    m_pthre = 0U; // not used
    register_(); // make QF aware of this AO

    m_eQueue.init(qSto, qLen);

    this->init(par, m_prio); // top-most initial tran. (virtual call)
}

} // namespace QP
