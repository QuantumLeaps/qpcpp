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
    #include "qs_pkg.hpp"   // QS package-scope internal interface
#else
    #include "qs_dummy.hpp" // disable the QS software tracing
#endif // Q_SPY

//============================================================================
namespace { // anonymous namespace with local definitions

Q_DEFINE_THIS_MODULE("qf_port")

//----------------------------------------------------------------------------
static void thread_main(ULONG thread_input);  // prototype
static void thread_main(ULONG thread_input) { // ThreadX signature
    QP::QActive::evtLoop_(reinterpret_cast<QP::QActive *>(thread_input));
}

//............................................................................
// # free slots for QS, not counting the slots reserved by other posters.
// NOTE: m_nUsed can exceed m_len, see NOTE4 in qp_port.hpp
#ifdef Q_SPY
static QP::QEQueueCtr nFree_(QThreadXCtr const & ctr) {
    return (ctr.m_nUsed < ctr.m_len)
        ? static_cast<QP::QEQueueCtr>(ctr.m_len - ctr.m_nUsed)
        : static_cast<QP::QEQueueCtr>(0U);
}
#endif // Q_SPY

} // anonymous namespace

//============================================================================
namespace QP {

// Active Object customization...

//............................................................................
bool QActive::postx_(
    QEvt const * const e,
    std::uint_fast16_t const margin,
    void const * const sender) noexcept
{
#ifndef Q_SPY
    Q_UNUSED_PAR(sender);
#endif

    QF_CRIT_STAT
    QF_CRIT_ENTRY();

    // the event to post must not be NULL
    Q_REQUIRE_INCRIT(100, e != nullptr);

    // all events in the RTOS queue must be counted, see NOTE4 in qp_port.hpp
    Q_INVARIANT_INCRIT(110,
        m_eQueue.tx_queue_enqueued <= m_osObject.m_nUsed);
    // the queue length must agree with the RTOS
    Q_INVARIANT_INCRIT(120, m_osObject.m_len == m_eQueue.tx_queue_capacity);

#ifdef Q_SPY
    QEQueueCtr const nFree = nFree_(m_osObject); // # free slots before posting
#endif

    // NOTE: the sum must not be replaced by (m_len - m_nUsed), see NOTE3
    bool status = ((margin == QF::NO_MARGIN)
        || ((m_osObject.m_nUsed + static_cast<ULONG>(margin))
            < m_osObject.m_len));
    if (status) { // should try to post the event?
        ++m_osObject.m_nUsed; // reserve the slot *before* the RTOS call

#if (QF_MAX_EPOOL > 0U)
        if (e->poolNum_ != 0U) { // is it a mutable event?
            QEvt_refCtr_inc_(e); // increment the reference counter
        }
#endif // (QF_MAX_EPOOL > 0U)

        // assume that event posting will be successful, see NOTE3
        QS_BEGIN_PRE(QS_QF_ACTIVE_POST, m_prio)
            QS_TIME_PRE();      // timestamp
            QS_OBJ_PRE(sender); // the sender object
            QS_SIG_PRE(e->sig); // the signal of the event
            QS_OBJ_PRE(this);   // this active object (recipient)
            QS_2U8_PRE(e->poolNum_, e->refCtr_); // pool-Num & ref-Count
            QS_EQC_PRE(nFree);  // # free entries available
            QS_EQC_PRE(0U);     // min # free entries (unknown)
        QS_END_PRE()

        QF_CRIT_EXIT(); // exit crit.sect. before calling RTOS API

        // post the following evtPtr to the RTOS queue, see NOTE3
        QEvtPtr const evtPtr = {
            e
        };
        status = (tx_queue_send(&m_eQueue,
            const_cast<QEvtPtr *>(&evtPtr), TX_NO_WAIT) == TX_SUCCESS);

        QF_CRIT_ENTRY(); // re-enter crit.sec.

        if (!status) { // refused by ThreadX?
            --m_osObject.m_nUsed; // give the reserved slot back
        }
    }

    if (!status) { // event NOT posted?
        // posting is allowed to fail only when margin != QF_NO_MARGIN
        Q_ASSERT_INCRIT(130, margin != QF::NO_MARGIN);

        QS_BEGIN_PRE(QS_QF_ACTIVE_POST_ATTEMPT, m_prio)
            QS_TIME_PRE();      // timestamp
            QS_OBJ_PRE(sender); // the sender object
            QS_SIG_PRE(e->sig); // the signal of the event
            QS_OBJ_PRE(this);   // this active object (recipient)
            QS_2U8_PRE(e->poolNum_, e->refCtr_); // pool-Num & ref-Count
            QS_EQC_PRE(nFree);  // # free entries
            QS_EQC_PRE(margin); // margin requested
        QS_END_PRE()

        QF_CRIT_EXIT();

#if (QF_MAX_EPOOL > 0U)
        QF::gc(e); // recycle the event to avoid a leak
#endif
    }
    else {
        QF_CRIT_EXIT();
    }

    return status;
}
//............................................................................
void QActive::postLIFO(QEvt const * const e) noexcept {
    QF_CRIT_STAT
    QF_CRIT_ENTRY();

    // the posted event must be valid (which includes not NULL)
    Q_REQUIRE_INCRIT(200, e != nullptr);

    // all events in the RTOS queue must be counted, see NOTE4 in qp_port.hpp
    Q_INVARIANT_INCRIT(210,
        m_eQueue.tx_queue_enqueued <= m_osObject.m_nUsed);

#if (QF_MAX_EPOOL > 0U)
    if (e->poolNum_ != 0U) { // is it a mutable event?
        QEvt_refCtr_inc_(e); // increment the reference counter
    }
#endif // (QF_MAX_EPOOL > 0U)

    QS_BEGIN_PRE(QS_QF_ACTIVE_POST_LIFO, m_prio)
        QS_TIME_PRE();       // timestamp
        QS_SIG_PRE(e->sig);  // the signal of this event
        QS_OBJ_PRE(this);    // this active object
        QS_2U8_PRE(e->poolNum_, e->refCtr_); // pool-Num & ref-Count
        QS_EQC_PRE(nFree_(m_osObject)); // # free entries
        QS_EQC_PRE(0U);      // min # free entries (unknown)
    QS_END_PRE()

    ++m_osObject.m_nUsed; // reserve the slot *before* the RTOS call

    QF_CRIT_EXIT(); // exit crit.sect. before calling RTOS API

    // post the following evtPtr to the RTOS queue, see NOTE3
    QEvtPtr const evtPtr = {
        e
    };
    UINT const err = tx_queue_front_send(&m_eQueue,
        const_cast<QEvtPtr *>(&evtPtr), TX_NO_WAIT);

    QF_CRIT_ENTRY();
    if (err != TX_SUCCESS) { // refused by ThreadX?
        --m_osObject.m_nUsed; // give the reserved slot back
    }
    // LIFO posting to the RTOS queue must succeed, see NOTE3
    Q_ASSERT_INCRIT(230, err == TX_SUCCESS);
    QF_CRIT_EXIT();
}
//............................................................................
QEvt const *QActive::get_() noexcept {
    // wait for an event (forever)
    QEvtPtr evtPtr;
    UINT const err = tx_queue_receive(&m_eQueue,
        static_cast<QEvtPtr *>(&evtPtr), TX_WAIT_FOREVER);

    QF_CRIT_STAT
    QF_CRIT_ENTRY();

#ifndef Q_UNSAFE
    Q_ASSERT_INCRIT(310, err == TX_SUCCESS); // queue-get must succeed
#else
    Q_UNUSED_PAR(err);
#endif

    // the received event and all events still in the RTOS queue must be
    // counted, see NOTE4 in qp_port.hpp
    Q_INVARIANT_INCRIT(320,
        m_eQueue.tx_queue_enqueued < m_osObject.m_nUsed);
    --m_osObject.m_nUsed; // release the slot of the received event

    QS_BEGIN_PRE(QS_QF_ACTIVE_GET, m_prio)
        QS_TIME_PRE();       // timestamp
        QS_SIG_PRE(evtPtr.e->sig); // the signal of this event
        QS_OBJ_PRE(this);    // this active object
        QS_2U8_PRE(evtPtr.e->poolNum_, evtPtr.e->refCtr_);
        QS_EQC_PRE(nFree_(m_osObject)); // # free entries
    QS_END_PRE()

    QF_CRIT_EXIT();

    return evtPtr.e;
}
//............................................................................
std::uint16_t QActive::getQueueUse(std::uint_fast8_t const prio) noexcept {
    Q_UNUSED_PAR(prio);
    return 0U; // current use level in a queue not supported in this RTOS
}
//............................................................................
std::uint16_t QActive::getQueueFree(std::uint_fast8_t const prio) noexcept {
    Q_UNUSED_PAR(prio);
    return 0U; // current use level in a queue not supported in this RTOS
}
//............................................................................
std::uint16_t QActive::getQueueMin(std::uint_fast8_t const prio) noexcept {
    Q_UNUSED_PAR(prio);
    return 0U; // minimum free entries in a queue not supported in this RTOS
}

//............................................................................
void QActive::start(
    QPrioSpec const prioSpec,
    QEvtPtr * const qSto, std::uint_fast16_t const qLen,
    void * const stkSto, std::uint_fast16_t const stkSize,
    void const * const par)
{
    // create the ThreadX message queue for the AO
    UINT err = tx_queue_create(&m_eQueue,
        m_thread.tx_thread_name,
        TX_1_ULONG,
        static_cast<VOID *>(qSto),
        static_cast<ULONG>(qLen * sizeof(QEvtPtr)));

    QF_CRIT_STAT
    QF_CRIT_ENTRY();
    // the ThreadX queue must be created correctly
    Q_ASSERT_INCRIT(400, err == TX_SUCCESS);

    // the queue length must fit in 16 bits with room for m_nUsed > m_len
    Q_REQUIRE_INCRIT(420, qLen <= 0xFF00U);

    // must precede the top-most initial tran., which can post to this AO
    m_osObject.m_nUsed = 0U;
    m_osObject.m_len   = static_cast<USHORT>(qLen);
    QF_CRIT_EXIT();


    m_prio  = static_cast<std::uint8_t>(prioSpec & 0xFFU); // QF-priority
    m_pthre = static_cast<std::uint8_t>(prioSpec >> 8U); // QF preemption-thre.
    register_(); // make QF aware of this AO

    init(par, m_prio); // top-most initial tran. (virtual call)
    QS_FLUSH(); // flush the trace buffer to the host

    // ThreadX priority, see NOTE1
    UINT tx_prio = QF_TO_TX_PRIO_MAP(m_prio);
    UINT tx_pt   = QF_TO_TX_PRIO_MAP(m_pthre);
    err = tx_thread_create(
        &m_thread, // ThreadX thread control block
        m_thread.tx_thread_name, // unique thread name
        &thread_main,            // thread function
        reinterpret_cast<ULONG>(this), // thread parameter
        stkSto,                  // stack start
        stkSize,                 // stack size in bytes
        tx_prio,                 // ThreadX priority
        tx_pt,                   // ThreadX preempt-threshold, see NOTE1
        TX_NO_TIME_SLICE,
        TX_AUTO_START);

    QF_CRIT_ENTRY();
    // ThreadX task must be created correctly
    Q_ASSERT_INCRIT(490, err == TX_SUCCESS);
    QF_CRIT_EXIT();

#ifdef Q_UNSAFE
    Q_UNUSED_PAR(err);
#endif
}
//............................................................................
void QActive::setAttr(std::uint32_t const attr1, void const *attr2) {
    // NOTE: this function must be called before QActive::start(),
    // which implies that m_thread.tx_thread_name must not be used yet;
    QF_CRIT_STAT
    QF_CRIT_ENTRY();
    Q_REQUIRE_INCRIT(500, m_thread.tx_thread_name == nullptr);

    switch (attr1) {
        case THREAD_NAME_ATTR:
            // temporarily store the name, cast 'const' away
            m_thread.tx_thread_name = static_cast<char *>(
                                          const_cast<void *>(attr2));
            break;
        // ...
        default:
            break;
    }
    QF_CRIT_EXIT();
}
//............................................................................
void QActive::evtLoop_(QActive *act) {
    // the event-loop...
    for (;;) { // for-ever
        QEvt const * const e = act->get_(); // BLOCK for event
        act->dispatch(e, act->m_prio); // dispatch to the AO's SM (virtual)
#if (QF_MAX_EPOOL > 0U)
        QF::gc(e); // check if the event is garbage, and collect it if so
#endif
    }
}

//============================================================================
namespace QF {

//............................................................................
void QF_INIT_CFGCHK_() {
    // nothing to do for ThreadX
}
//............................................................................
int_t run() {
    onStartup(); // QF callback

    // produce the QS_QF_RUN trace record
#ifdef Q_SPY
    QS_CRIT_STAT
    QS_CRIT_ENTRY();
    QS_BEGIN_PRE(QS_QF_RUN, 0U)
    QS_END_PRE()
    QS_CRIT_EXIT();
#endif // Q_SPY

    return 0; // return success
}
//............................................................................
void stop() {
    onCleanup(); // cleanup callback
}

} // namespace QF

//............................................................................
void QFSchedLock::lock(std::uint_fast8_t prio) {

    m_lockHolder = tx_thread_identify();

    QF_CRIT_STAT
    QF_CRIT_ENTRY();
    // must be in thread context, so current TX thread must be valid
    Q_REQUIRE_INCRIT(800, m_lockHolder != nullptr);
    QF_CRIT_EXIT();

    // change the preemption threshold of the current thread
    UINT const err = tx_thread_preemption_change(m_lockHolder,
                     QF_TO_TX_PRIO_MAP(prio),
                     &m_prevThre);

    if (err == TX_SUCCESS) {
        m_lockPrio = prio;

        QS_CRIT_ENTRY();
        QS_BEGIN_PRE(QS_SCHED_LOCK, 0U)
            QS_TIME_PRE(); // timestamp
            QS_2U8_PRE(TX_TO_QF_PRIO_MAP(m_prevThre),
                        prio); // new lock prio
        QS_END_PRE()
        QS_CRIT_EXIT();
    }
    else if (err == TX_THRESH_ERROR) {
        // threshold was greater than (lower prio) than the current prio
        m_lockPrio = 0U; // threshold not changed
    }
    else {
        // no other errors are tolerated
        QF_CRIT_ENTRY();
        Q_ERROR_INCRIT(810);
        //QF_CRIT_EXIT();
    }
}
//............................................................................
void QFSchedLock::unlock(void) const {

    QF_CRIT_STAT
    QF_CRIT_ENTRY();
    // the lock holder must be valid and the scheduler must be locked
    Q_REQUIRE_INCRIT(900, (m_lockHolder != nullptr)
                          && (m_lockPrio != 0U));

    QS_BEGIN_PRE(QS_SCHED_UNLOCK, 0U)
        QS_TIME_PRE(); // timestamp
        QS_2U8_PRE(m_lockPrio, // prev lock prio
                    TX_TO_QF_PRIO_MAP(m_prevThre)); // new lock prio
    QS_END_PRE()
    QF_CRIT_EXIT();

    // restore the preemption threshold of the lock holder
    UINT old_thre;
    UINT const err = tx_thread_preemption_change(m_lockHolder, m_prevThre,
                                              &old_thre);
    QF_CRIT_ENTRY();
    Q_ASSERT_INCRIT(910, err == TX_SUCCESS);
    QF_CRIT_EXIT();
}

} // namespace QP

//============================================================================
// NOTE1:
// When QF preemption threshold is NOT specified (upper byte of prio is 0),
// QActive::register_() will set m_pthre equal to m_prio, which means
// that tx_pt == tx_prio. In that case the call to ThreadX tx_thread_create()
// will disable the ThreadX preemption-threshold for this thread.
//
// NOTE3:
// The event posting to ThreadX message queue occurs OUTSIDE critical section,
// which means that interrupts and other threads can preempt the event posting
// after checking the margin, but before actually posting the event to the
// queue. To guarantee the margin anyway, the slot is reserved by incrementing
// m_nUsed inside the critical section that checks the margin (see also NOTE4 in
// qp_port.hpp). A poster running in between sees the slot as already used.
//
// Posting with QF::NO_MARGIN always counts, and it can take a slot that was
// reserved, but not used yet, by a preempted posting with margin. In that case
// ThreadX refuses the posting with margin, which is a legal outcome. Posting
// with QF::NO_MARGIN fails only when the ThreadX queue is really full.
//
// A thread terminated between reserving the slot and calling ThreadX never
// gives the slot back. Posting with margin is then refused too early, but
// never too late.
//
