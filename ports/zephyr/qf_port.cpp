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

// true after QF::run() started the AO threads, see NOTE4
static bool QF_isRunning_;

//----------------------------------------------------------------------------
static void thread_main(void *p1, void *p2, void *p3);  // prototype
static void thread_main(void *p1, void *p2, void *p3) { // Zephyr signature
    Q_UNUSED_PAR(p2);
    Q_UNUSED_PAR(p3);

    // run the thread routine (typically endless loop)
    QP::QActive::evtLoop_(reinterpret_cast<QP::QActive *>(p1));
}

//............................................................................
// # free slots for QS, not counting the slots reserved by other posters.
// NOTE: m_nUsed can exceed m_len, see NOTE3 in qp_port.hpp
#ifdef Q_SPY
static QP::QEQueueCtr nFree_(QZephyrCtr const & ctr) {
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

    // all events in the RTOS queue must be counted, see NOTE3 in qp_port.hpp
    Q_INVARIANT_INCRIT(110,
        m_eQueue.used_msgs <= m_osObject.m_nUsed);
    // the queue length must agree with the RTOS
    Q_INVARIANT_INCRIT(120, m_osObject.m_len == m_eQueue.max_msgs);

#ifdef Q_SPY
    QEQueueCtr const nFree = nFree_(m_osObject); // # free slots before posting
#endif

    // NOTE: the sum must not be replaced by (m_len - m_nUsed), see NOTE3
    bool status = ((margin == QF::NO_MARGIN)
        || ((m_osObject.m_nUsed + static_cast<std::uint32_t>(margin))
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
        status = (k_msgq_put(&m_eQueue,
            static_cast<void const *>(&evtPtr), K_NO_WAIT) == 0);

        QF_CRIT_ENTRY(); // re-enter crit.sec.

        if (!status) { // refused by Zephyr?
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

    // the posted event must be be valid (which includes not NULL)
    Q_REQUIRE_INCRIT(200, e != nullptr);

    // all events in the RTOS queue must be counted, see NOTE3 in qp_port.hpp
    Q_INVARIANT_INCRIT(210,
        m_eQueue.used_msgs <= m_osObject.m_nUsed);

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
    int const err = k_msgq_put_front(&m_eQueue,
        static_cast<void const *>(&evtPtr));

    QF_CRIT_ENTRY();
    if (err != 0) { // refused by Zephyr?
        --m_osObject.m_nUsed; // give the reserved slot back
    }
    // LIFO posting to the RTOS queue must succeed, see NOTE3
    Q_ASSERT_INCRIT(230, err == 0);
    QF_CRIT_EXIT();
}
//............................................................................
QEvt const *QActive::get_() noexcept {
    // wait for an event (forever)
    QEvtPtr evtPtr;
    int const err = k_msgq_get(&m_eQueue,
        static_cast<void *>(&evtPtr), K_FOREVER);

    QF_CRIT_STAT
    QF_CRIT_ENTRY();

#ifndef Q_UNSAFE
    Q_ASSERT_INCRIT(310, err == 0); // queue-get must succeed
#else
    Q_UNUSED_PAR(err);
#endif

    // the received event and all events still in the RTOS queue must be
    // counted, see NOTE3 in qp_port.hpp
    Q_INVARIANT_INCRIT(320,
        m_eQueue.used_msgs < m_osObject.m_nUsed);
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
    // extract data temporarily saved in QActive::setAttr()
    std::uint32_t const opt = m_eQueue.used_msgs;
#ifdef CONFIG_THREAD_NAME
    char const *name = static_cast<char const *>(m_thread.init_data);
#endif

    // initialize the Zephyr message queue
    k_msgq_init(&m_eQueue, reinterpret_cast<char *>(qSto),
                sizeof(QEvtPtr), static_cast<uint32_t>(qLen));

    QF_CRIT_STAT
    QF_CRIT_ENTRY();
    // the queue length must fit in 16 bits with room for m_nUsed > m_len
    Q_REQUIRE_INCRIT(420, qLen <= 0xFF00U);

    // must precede the top-most initial tran., which can post to this AO
    m_osObject.m_nUsed = 0U;
    m_osObject.m_len   = static_cast<std::uint16_t>(qLen);
    QF_CRIT_EXIT();

    m_prio  = static_cast<std::uint8_t>(prioSpec & 0xFFU); // QF-priority
    m_pthre = 0U; // preemption-threshold (not used for AO registration)
    register_(); // make QF aware of this AO

    init(par, m_prio); // top-most initial tran. (virtual call)
    QS_FLUSH(); // flush the trace buffer to the host

    // Zephyr priority, see NOTE1
    int zephyr_prio = (static_cast<int>(prioSpec) >> 8U);
    if (zephyr_prio == 0) {
        zephyr_prio = static_cast<int>(QF_MAX_ACTIVE) - static_cast<int>(m_prio);

        // the implicit Zephyr priority must be preemptive, see NOTE1
        Q_REQUIRE_LOCAL(400, zephyr_prio < CONFIG_NUM_PREEMPT_PRIORITIES);
#if defined(QF_IDLE) || defined(Q_SPY)
        // and must not share the priority of the QF idle loop, see NOTE1
        Q_REQUIRE_LOCAL(410,
            zephyr_prio < (CONFIG_NUM_PREEMPT_PRIORITIES - 1));
#endif
    }

    // create a Zephyr thread for the AO...
    k_thread_create(&m_thread,
                    static_cast<k_thread_stack_t *>(stkSto),
                    static_cast<size_t>(stkSize),
                    &thread_main,
                    static_cast<void *>(this), // p1
                    nullptr,    // p2
                    nullptr,    // p3
                    zephyr_prio,// Zephyr priority
                    opt,        // thread options
                    QF_isRunning_ // QF running?
                        ? K_NO_WAIT // start the thread immediately
                        : K_FOREVER); // start the thread in QF::run(), NOTE4

#ifdef CONFIG_THREAD_NAME
    // set the Zephyr thread name, if initialized, or the default name "AO"
    k_thread_name_set(&m_thread, (name != nullptr) ? name : "AO");
#endif
}
//............................................................................
void QActive::setAttr(std::uint32_t attr1, void const *attr2) {
    // see NOTE2
    m_eQueue.used_msgs = attr1; // will be used for thread options
#ifdef CONFIG_THREAD_NAME
    m_thread.init_data = const_cast<void *>(attr2);
#else
    Q_UNUSED_PAR(attr2);
#endif
}
//............................................................................
void QActive::evtLoop_(QActive *act) {
    // the event-loop
    for (;;) { // for-ever
        QEvt const * const e = act->get_(); // BLOCK for event
        act->dispatch(e, act->m_prio); // virtual call
#if (QF_MAX_EPOOL > 0U)
        QF::gc(e); // check if the event is garbage, and collect it if so
#endif
    }
#ifdef QACTIVE_CAN_STOP
    //QActive_unregister_(act); // remove this object from the framewrok
#endif
}

//============================================================================
namespace QF {

// Zephyr spinlock for QF critical section
struct k_spinlock spinlock = (struct k_spinlock){};

//............................................................................
void QF_INIT_CFGCHK_() {
    QF_isRunning_ = false; // AO threads start in QF::run(), see NOTE4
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

    { // start the AO threads created before QF::run(), see NOTE4
        QF_CRIT_STAT
        QF_CRIT_ENTRY();
        QF_isRunning_ = true; // AOs started from now on start immediately
        QF_CRIT_EXIT();
        k_sched_lock(); // start all AO threads at once (on this CPU)
        for (std::uint_fast8_t p = 1U; p <= QF_MAX_ACTIVE; ++p) {
            QActive * const a = QActive_registry_[p];
            if (a != nullptr) {
                k_thread_start(&a->m_thread);
            }
        }
        k_sched_unlock();
    }

#if defined(QF_IDLE) || defined(Q_SPY)

#if (CONFIG_NUM_PREEMPT_PRIORITIES > 0)
    // lower the priority of the main thread to the level of idle thread
    k_thread_priority_set(k_current_get(),
        CONFIG_NUM_PREEMPT_PRIORITIES - 1);
#endif

    for (;;) { // idle thread
        onIdle(); // idle processing
    }

#else // QF idle thread not configured
    return 0; // return from the main Zephyr thread
#endif
}
//............................................................................
void stop() {
    onCleanup(); // cleanup callback
}

} // namespace QF
} // namespace QP

//============================================================================
// NOTE1:
// The Zephyr priority of the AO thread can be specified in two ways:
//
// A. Implicitly based on the AO's priority (Zephyr uses the reverse
//    priority numbering scheme than QP). This option is chosen, when
//    the higher-byte of the prioSpec parameter is set to zero.
//
// B. Explicitly as the higher-byte of the prioSpec parameter.
//    This option is chosen when the prioSpec parameter is not-zero.
//    For example, QP::QF::prioSpec(10U, -1U) will explicitly specify AO priority
//    as 10 and Zephyr priority as -1.
//
// The implicit Zephyr priority must be one of the preemptive priorities
// [0..(CONFIG_NUM_PREEMPT_PRIORITIES - 1)]. When the QF idle loop is used
// (QF_IDLE or Q_SPY), the lowest preemptive priority is taken by the idle
// loop, which never blocks. An AO at that priority would never run, so it is
// rejected (assertion 410). The examples avoid this by defining
// QF_MAX_ACTIVE as (CONFIG_NUM_PREEMPT_PRIORITIES - 1) in qp_config.hpp.
//
// CAUTION: The explicit Zephyr priority is NOT sanity-checked, so it is the
// responsibility of the application to ensure that it is consistent with the
// QP priority. An example of inconsistent setting would be assigning Zephyr
// priorities that would result in a different relative prioritization of AOs
// than indicated by the QP priorities assigned to the AOs.
//
// NOTE2:
// In the Zephyr port, the generic function QActive::setAttr() is used to set
// the options for the Zephyr thread as follows (see also QActive::start()):
// - attr1 - will be used for thread options in k_thread_create()
// - attr2 - will be used for thread name in k_thread_name_set()
// CAUTION: QActive::setAttr() needs to be called *before* QActive_start() for
// the given AO.
//
// NOTE3:
// The event posting to Zephyr message queue occurs OUTSIDE critical section,
// which means that interrupts and other threads can preempt the event posting
// after checking the margin, but before actually posting the event to the
// queue. To guarantee the margin anyway, the slot is reserved by incrementing
// m_nUsed inside the critical section that checks the margin (see also NOTE3 in
// qp_port.hpp). A poster running in between sees the slot as already used.
//
// Posting with QF::NO_MARGIN always counts, and it can take a slot that was
// reserved, but not used yet, by a preempted posting with margin. In that case
// Zephyr refuses the posting with margin, which is a legal outcome. Posting
// with QF::NO_MARGIN fails only when the Zephyr queue is really full.
//
// A thread aborted between reserving the slot and calling Zephyr never
// gives the slot back. Posting with margin is then refused too early, but
// never too late.
//
// NOTE4:
// The AO threads created during the initial transient (from QF::init() till
// QF::run()) are created *suspended* (delay K_FOREVER) and are started only
// in QF::run(), after QF::onStartup(). This ensures that these threads start
// running only after the control is passed to the framework, also on SMP
// (CONFIG_SMP), where locking the Zephyr scheduler would hold back only the
// threads on the calling CPU. AOs started after QF::run() (e.g., from other
// AOs) start immediately.
//
