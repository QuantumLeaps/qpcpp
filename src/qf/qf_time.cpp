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
#include "qp_pkg.hpp"       // QP package-scope interface
#include "qsafe.h"          // QP Functional Safety (FuSa) Subsystem
#ifdef Q_SPY                // QS software tracing enabled?
    #include "qs_port.hpp"  // QS port
    #include "qs_pkg.hpp"   // QS facilities for pre-defined trace records
#else
    #include "qs_dummy.hpp" // disable the QS software tracing
#endif // Q_SPY

//============================================================================
#if (QF_MAX_TICK_RATE > 0U)

// unnamed namespace for local definitions with internal linkage
namespace {
Q_DEFINE_THIS_MODULE("qf_time")
} // unnamed namespace

namespace QP {

//............................................................................
std::array<QTimeEvt, QF_MAX_TICK_RATE> QTimeEvt_head_;

//............................................................................
QTimeEvt::QTimeEvt(
    QActive * const act,
    QSignal const sig,
    std::uint_fast8_t const tickRate) noexcept
 :  QEvt(sig),        // signal for this time event
    m_next(nullptr),  // empty next link
    m_act(act),       // associated AO
    m_ctr(0U),        // time event disarmed
    m_interval(0U),   // not periodic
    m_nPosted(0U),    // no timeouts posted and not acknowledged
    m_nStale(0U),     // no stale timeouts: the first timeout is valid
    m_tickRate(static_cast<std::uint8_t>(tickRate)), // associated tickRate
    m_flags(0U)       // not linked
{
    // NOTE: the constructor does NOT enter a critical section, because
    // it might execute during the static initialization (before main())

    // the signal must not overlap the reserved signals
    Q_REQUIRE_LOCAL(300, sig >= Q_USER_SIG);

    // the tick rate must be in the configured range
    Q_REQUIRE_LOCAL(310, tickRate < QF_MAX_TICK_RATE);

    refCtr_ = 0U; // adjust from the QEvt(sig) ctor
}

//............................................................................
void QTimeEvt::armX(
    std::uint32_t const nTicks,
    std::uint32_t const interval) noexcept
{
    QF_CRIT_STAT
    QF_CRIT_ENTRY();

    // nTicks and interval parameters must fit in the configured dynamic range
#if (QF_TIMEEVT_CTR_SIZE == 2U)
    Q_REQUIRE_INCRIT(400, nTicks   <= 0xFFFFU);
    Q_REQUIRE_INCRIT(410, interval <= 0xFFFFU);
#endif

#ifndef Q_UNSAFE
    QTimeEvtCtr const ctr = m_ctr;
#endif

    // nTicks must be != 0 for arming a time event
    Q_REQUIRE_INCRIT(440, nTicks != 0U);

    std::uint8_t const tickRate = m_tickRate;

    // the time event must not be already armed
    Q_REQUIRE_INCRIT(450, ctr == 0U);

    // the AO associated with this time event must be valid
    Q_REQUIRE_INCRIT(460, m_act != nullptr);

    // the tick rate of this time event must be in range
    Q_REQUIRE_INCRIT(470, tickRate < QF_MAX_TICK_RATE);

    m_ctr = static_cast<QTimeEvtCtr>(nTicks);
    m_interval = static_cast<QTimeEvtCtr>(interval);

    // all timeouts posted earlier and not acknowledged yet become stale
    m_nStale = m_nPosted;

    // is the time event unlinked?
    // NOTE: For the duration of a single clock tick of the specified tick
    // rate a time event can be disarmed and yet still linked into the list
    // because un-linking is performed exclusively in QTimeEvt::tick().
    if (!QTE_flagIsSet(m_flags, QTE_FLAG_IS_LINKED)) {
        // The time event is initially inserted into the separate
        // "freshly armed" list based on QTimeEvt_head_[tickRate].m_act.
        // Only later, inside QTimeEvt::tick(), the "freshly armed"
        // list is appended to the main list of armed time events based on
        // QTimeEvt_head_[tickRate].m_next. Again, this is to keep any
        // changes to the main list exclusively inside QTimeEvt::tick().

        m_flags = QTE_flagSet(m_flags, QTE_FLAG_IS_LINKED); // mark as linked
        m_next = QTimeEvt_head_[tickRate].toTimeEvt();
        QTimeEvt_head_[tickRate].m_act = this;
    }

    QS_BEGIN_PRE(QS_QF_TIMEEVT_ARM,
            static_cast<QActive const *>(m_act)->m_prio)
        QS_TIME_PRE();        // timestamp
        QS_OBJ_PRE(this);     // this time event object
        QS_OBJ_PRE(m_act);    // the active object
        QS_TEC_PRE(nTicks);   // the # ticks
        QS_TEC_PRE(interval); // the interval
        QS_U8_PRE(tickRate);  // tick rate
    QS_END_PRE()

    QF_CRIT_EXIT();
}

//............................................................................
bool QTimeEvt::disarm() noexcept {
    QF_CRIT_STAT
    QF_CRIT_ENTRY();

    QTimeEvtCtr const ctr = m_ctr; // get member into temporary

#ifdef Q_SPY
    std::uint_fast8_t const qsId = static_cast<QActive *>(m_act)->m_prio;
#endif

    // was the time event actually armed?
    bool wasArmed = false;
    if (ctr != 0U) {
        wasArmed = true;
        m_ctr = 0U; // schedule removal from the list

        QS_BEGIN_PRE(QS_QF_TIMEEVT_DISARM, qsId)
            QS_TIME_PRE();            // timestamp
            QS_OBJ_PRE(this);         // this time event object
            QS_OBJ_PRE(m_act);        // the target AO
            QS_TEC_PRE(ctr);          // the # ticks
            QS_TEC_PRE(m_interval);   // the interval
            QS_U8_PRE(m_tickRate);    // tick rate
        QS_END_PRE()
    }
    else { // the time event was already disarmed automatically
        QS_BEGIN_PRE(QS_QF_TIMEEVT_DISARM_ATTEMPT, qsId)
            QS_TIME_PRE();            // timestamp
            QS_OBJ_PRE(this);         // this time event object
            QS_OBJ_PRE(m_act);        // the target AO
            QS_U8_PRE(m_tickRate);    // tick rate
        QS_END_PRE()
    }

    // all timeouts posted earlier and not acknowledged yet become stale
    m_nStale = m_nPosted;

    QF_CRIT_EXIT();

    return wasArmed;
}

//............................................................................
bool QTimeEvt::rearm(std::uint32_t const nTicks) noexcept {
    QF_CRIT_STAT
    QF_CRIT_ENTRY();

    // nTicks parameter must fit in the configured dynamic range
#if (QF_TIMEEVT_CTR_SIZE == 2U)
    Q_REQUIRE_INCRIT(600, nTicks <= 0xFFFFU);
#endif

    std::uint8_t const tickRate = m_tickRate;
    QTimeEvtCtr const ctr = m_ctr;

    // nTicks must be != 0 for arming a time event
    Q_REQUIRE_INCRIT(610, nTicks != 0U);

    // the AO associated with this time event must be valid
    Q_REQUIRE_INCRIT(620, m_act != nullptr);

    // the tick rate of this time event must be in range
    Q_REQUIRE_INCRIT(630, tickRate < QF_MAX_TICK_RATE);

#ifdef Q_SPY
    std::uint_fast8_t const qsId = static_cast<QActive *>(m_act)->m_prio;
#endif

    m_ctr = static_cast<QTimeEvtCtr>(nTicks);

    // all timeouts posted earlier and not acknowledged yet become stale
    m_nStale = m_nPosted;

    // was the time evt not running?
    bool wasArmed = false;
    if (ctr == 0U) {
        // NOTE: For the duration of a single clock tick of the specified
        // tick rate a time event can be disarmed and yet still linked into
        // the list, because unlinking is performed exclusively in the
        // QTimeEvt::tick() function.

        // is the time event unlinked?
        if (!QTE_flagIsSet(m_flags, QTE_FLAG_IS_LINKED)) {
            // The time event is initially inserted into the separate
            // "freshly armed" list based on QTimeEvt_head_[tickRate].m_act.
            // Only later, inside QTimeEvt::tick(), the "freshly armed"
            // list is appended to the main list of armed time events based on
            // QTimeEvt_head_[tickRate].m_next. Again, this is to keep any
            // changes to the main list exclusively inside QTimeEvt::tick().

            // mark as linked
            m_flags = QTE_flagSet(m_flags, QTE_FLAG_IS_LINKED);
            m_next = QTimeEvt_head_[tickRate].toTimeEvt();
            QTimeEvt_head_[tickRate].m_act = this;
        }
    }
    else { // the time event was armed
        wasArmed = true;
    }

    QS_BEGIN_PRE(QS_QF_TIMEEVT_REARM, qsId)
        QS_TIME_PRE();            // timestamp
        QS_OBJ_PRE(this);         // this time event object
        QS_OBJ_PRE(m_act);        // the target AO
        QS_TEC_PRE(nTicks);       // the # ticks
        QS_TEC_PRE(m_interval);   // the interval
        QS_2U8_PRE(tickRate, (wasArmed ? 1U : 0U));
    QS_END_PRE()

    QF_CRIT_EXIT();

    return wasArmed;
}

//............................................................................
bool QTimeEvt::wasDisarmed() noexcept {
    QF_CRIT_STAT
    QF_CRIT_ENTRY();

    // the stale timeouts are always the oldest of the posted timeouts
    Q_ASSERT_INCRIT(710, m_nStale <= m_nPosted);

    // is the timeout being processed (the oldest one) valid (not stale)?
    bool const wasDisarmed = (m_nStale == 0U);

    // acknowledge the timeout (SIDE EFFECT!): one less timeout is posted
    // and, if it was stale, one less timeout is stale
    if (m_nStale != 0U) {
        --m_nStale;
    }
    if (m_nPosted != 0U) {
        --m_nPosted;
    }

    QF_CRIT_EXIT();

    return wasDisarmed;
}

//............................................................................
void QTimeEvt::tick(
    std::uint_fast8_t const tickRate,
    void const * const sender) noexcept
{
#ifndef Q_SPY
    Q_UNUSED_PAR(sender);
#endif

    QF_CRIT_STAT
    QF_CRIT_ENTRY();

    // the tick rate of this time event must be in range
    Q_REQUIRE_INCRIT(800, tickRate < QF_MAX_TICK_RATE);

    QTimeEvt *prev = &QTimeEvt_head_[tickRate];
    ++prev->m_ctr;

    // detach the list of the time events armed before this tick (the
    // "freshly armed" list). The time events armed while this tick is being
    // processed (by ISRs or by preempting AOs) are linked into the new
    // "freshly armed" list and wait for the next tick.
    QTimeEvt *fresh = prev->toTimeEvt();
    prev->m_act = nullptr;

    QS_BEGIN_PRE(QS_QF_TICK, 0U)
        QS_TEC_PRE(prev->m_ctr); // tick ctr
        QS_U8_PRE(tickRate);     // tick rate
    QS_END_PRE()

    // scan the linked-list of time events at this tick rate...
    for (;;) {
        QTimeEvt *te = prev->m_next; // advance down the time evt. list

        if (te == nullptr) { // end of the list?
            // set 'te' to the list detached at the beginning of this tick
            te = fresh;
            if (te == nullptr) { // nothing (more) to append?
                break; // terminate the loop
            }
            fresh = nullptr; // append only once per tick

            prev->m_next = te;
        }

        QTimeEvtCtr ctr = te->m_ctr; // get member into temporary

        if (ctr == 0U) { // time event scheduled for removal?
            prev->m_next = te->m_next;

            // mark time event 'te' as NOT linked
            te->m_flags = QTE_flagClr(te->m_flags, QTE_FLAG_IS_LINKED);
            // do NOT advance the prev pointer
            QF_CRIT_EXIT(); // exit crit. section to reduce latency
        }
        else if (ctr == 1U) { // is time event about to expire?
            QActive * const act = te->toActive();
            prev = te->expire_(prev, act, tickRate);

#ifdef QXK_HPP_
            if (te->sig < Q_USER_SIG) {
                QXThread::timeout_(act);
                QF_CRIT_EXIT();
            }
            else {
                QF_CRIT_EXIT(); // exit crit. section before posting

                // act->post_() asserts internally if the queue overflows
                act->post_(te, sender);
            }
#else // not QXK
            QF_CRIT_EXIT(); // exit crit. section before posting

            // act->post_() asserts internally if the queue overflows
            act->post_(te, sender);
#endif
        }
        else { // time event keeps timing out
            --ctr; // decrement the tick counter
            te->m_ctr = ctr; // update the member original

            prev = te; // advance to this time event
            QF_CRIT_EXIT(); // exit crit. section to reduce latency
        }
        QF_CRIT_ENTRY(); // re-enter crit. section to continue the loop
    }
    QF_CRIT_EXIT();
}

//............................................................................
bool QTimeEvt::noActive(std::uint_fast8_t const tickRate) noexcept {
    // NOTE: this function must be called *inside* critical section
    Q_REQUIRE_INCRIT(900, tickRate < QF_MAX_TICK_RATE);

    QTimeEvt const &head = QTimeEvt_head_[tickRate];
    bool const noActive =
        (head.m_next == nullptr) && (head.m_act == nullptr);

    return noActive;
}

//............................................................................
// default ctor (used only for the time-event list heads QTimeEvt_head_[])
QTimeEvt::QTimeEvt() noexcept
  : QEvt(0U),          // signal for this time event
    m_next(nullptr),   // time event not linked
    m_act(nullptr),    // not associated with any AO
    m_ctr(0U),         // time event disarmed
    m_interval(0U),    // no periodic operation
    m_nPosted(0U),     // no timeouts posted and not acknowledged
    m_nStale(0U),      // no stale timeouts: the first timeout is valid
    m_tickRate(0U),    // default tick rate
    m_flags(0U)        // not linked
{}

//............................................................................
QTimeEvt *QTimeEvt::expire_(
    QTimeEvt * const prev_link,
    QActive const * const act,
    std::uint_fast8_t const tickRate) noexcept
{
    // NOTE: this helper function is called *inside* critical section
#ifndef Q_SPY
    Q_UNUSED_PAR(act);
    Q_UNUSED_PAR(tickRate);
#endif

    QTimeEvt *prev = prev_link;
    if (m_interval != 0U) { // periodic time evt?
        m_ctr = m_interval; // rearm the time event
        prev = this; // advance to this time event
    }
    else { // one-shot time event: automatically disarm
        m_ctr = 0U;
        prev->m_next = m_next;

        // mark this time event as NOT linked
        m_flags = QTE_flagClr(m_flags, QTE_FLAG_IS_LINKED);
        // do NOT advance the prev pointer

        QS_BEGIN_PRE(QS_QF_TIMEEVT_AUTO_DISARM, act->m_prio)
            QS_OBJ_PRE(this);     // this time event object
            QS_OBJ_PRE(act);      // the target AO
            QS_U8_PRE(tickRate);  // tick rate
        QS_END_PRE()
    }

    // the timeout is posted (by the caller), but not acknowledged yet
    // NOTE: the counter saturates. Its range is that of the native event
    // queue (QF_EQUEUE_CTR_SIZE), so this matters only for applications
    // that never acknowledge timeouts with QTimeEvt::wasDisarmed()
    if (m_nPosted < QTE_MAX_POSTED) {
        ++m_nPosted;
    }

    QS_BEGIN_PRE(QS_QF_TIMEEVT_POST, act->m_prio)
        QS_TIME_PRE();            // timestamp
        QS_OBJ_PRE(this);         // the time event object
        QS_SIG_PRE(sig);          // signal of this time event
        QS_OBJ_PRE(act);          // the target AO
        QS_U8_PRE(tickRate);      // tick rate
    QS_END_PRE()

    return prev;
}

} // namespace QP

#endif // (QF_MAX_TICK_RATE > 0U)
