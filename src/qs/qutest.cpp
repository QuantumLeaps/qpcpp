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
// only build when Q_UTEST is defined
#ifdef Q_UTEST

#define QP_IMPL         // this is QP implementation
#include "qp_port.hpp"  // QP port
#include "qp_pkg.hpp"   // QP package-scope interface
#include "qsafe.h"      // QP Functional Safety (FuSa) Subsystem
#include "qs_port.hpp"  // QS port
#include "qs_pkg.hpp"   // QS package-scope internal interface

//============================================================================
//! @cond INTERNAL

// unnamed namespace for local definitions with internal linkage
namespace {
Q_DEFINE_THIS_MODULE("qutest")
} // unnamed namespace

//----------------------------------------------------------------------------
extern "C" {

Q_NORETURN Q_onError(
    char const * const module,
    int_t const id)
{
    // NOTE: called in a critical section
    QP::QS::assertion_pre_(module, id, 0U);
    QP::QS::onReset();   // reset to prevent the code from continuing
    for (;;) { // onReset() should not return, but to ensure no-return
    }
}

} // extern "C"

//----------------------------------------------------------------------------
namespace QP {

QS::TestAttr QS::tstPriv_;

//............................................................................
void QS::test_pause_() {
    beginRec_(static_cast<std::uint_fast8_t>(QS_TEST_PAUSED));
    endRec_();
    onTestLoop();
}

//............................................................................
std::uint32_t QS::getTestProbe_(QSpyFunPtr const api) noexcept {
    std::uint32_t data = 0U;

    // one short critical section per Test-Probe entry
    QS_CRIT_STAT
    for (std::uint8_t i = 0U;
         i < static_cast<std::uint8_t>(tstPriv_.tpBuf.size());
         ++i)
    {
        QS_CRIT_ENTRY();
        bool done = (i >= tstPriv_.tpNum); // no more Test-Probes?
        if (done) {
            // end of the Test-Probes (no Test-Probe for this API)
        }
        else if (tstPriv_.tpBuf[i].addr == reinterpret_cast<QSFun>(api)) {
            data = tstPriv_.tpBuf[i].data;

            QS::beginRec_(static_cast<std::uint_fast8_t>(QS_TEST_PROBE_GET));
                QS_TIME_PRE();    // timestamp
                QS_FUN_PRE(api);  // the calling API
                QS_U32_PRE(data); // the Test-Probe data
            QS::endRec_();

            QS_REC_DONE(); // user callback (if defined)

            --tstPriv_.tpNum; // one less Test-Probe
            // move all remaining entries in the buffer up by one
            for (std::uint_fast8_t j = i; j < tstPriv_.tpNum; ++j) {
                tstPriv_.tpBuf[j] = tstPriv_.tpBuf[j + 1U];
            }
            done = true; // Test-Probe retrieved
        }
        else {
            // keep searching
        }
        QS_CRIT_EXIT();

        if (done) {
            break;
        }
    }

    return data;
}

//............................................................................
QSTimeCtr QS::onGetTime() {
    return (++tstPriv_.testTime);
}

//............................................................................
void QS::processTestEvts_() {
    QS_TEST_PROBE_DEF(&QS::processTestEvts_)

    // return immediately (do nothing) for Test Probe != 0
    QS_TEST_PROBE(return;)

    QF_CRIT_STAT
    for (;;) {
        QF_CRIT_ENTRY();
        if (tstPriv_.readySet.isEmpty()) { // nothing to process?
            QF_CRIT_EXIT();
            break;
        }
        std::uint_fast8_t const p = tstPriv_.readySet.findMax();
        QActive * const a = QActive_registry_[p];
        QF_CRIT_EXIT();

        QEvt const * const e = a->get_(); // queue not empty
        a->dispatch(e, a->getPrio()); // virtual call
#if (QF_MAX_EPOOL > 0U)
        QF::gc(e); // check if the event is garbage, and collect it if so
#endif
        QF_CRIT_ENTRY();
        if (a->m_eQueue.isEmpty()) { // empty queue?
            tstPriv_.readySet.remove(p);
        }
        QF_CRIT_EXIT();
    }
}
//............................................................................
void QS::testPost_(
    void const * const sender,
    QActive * const recipient,
    QEvt const * const e,
    bool const status)
{
    bool const isOn = QS_LOC_CHECK_(recipient->getPrio());
    if (isOn) { // local filter for the recipient set?
        QS::onTestPost(sender, recipient, e, status); // QUTest callback
    }
}

//============================================================================
#if (QF_MAX_TICK_RATE > 0U)

//............................................................................
void QTimeEvt::tick1_(
    std::uint_fast8_t const tickRate,
    void const * const sender)
{
    QS_CRIT_STAT
    QS_CRIT_ENTRY();

    // the tick rate must be in range
    Q_REQUIRE_INCRIT(400, tickRate < QTimeEvt_head_.size());

    QTimeEvt *prev = &QTimeEvt_head_[tickRate];
    prev->m_ctr = (prev->m_ctr + 1U);

    QS_BEGIN_PRE(QS_QF_TICK, 0U)
        QS_TEC_PRE(prev->m_ctr); // tick ctr
        QS_U8_PRE(tickRate);     // tick rate
    QS_END_PRE()
    QS_CRIT_EXIT();

    // is current Time Event object provided?
    QTimeEvt *te = static_cast<QTimeEvt *>(QS::getCurrObj(QS_OBJ_TE));
    if (te != nullptr) {
        QS_CRIT_ENTRY();

        // the time event must be armed
        Q_ASSERT_INCRIT(410, te->m_ctr != 0U);

        QActive * const act = static_cast<QActive *>(te->m_act);

        // the recipient AO must be provided
        Q_ASSERT_INCRIT(420, act != nullptr);

        // periodic time evt?
        if (te->m_interval != 0U) {
            te->m_ctr = te->m_interval; // rearm the time event
        }
        else { // one-shot time event: automatically disarm
            te->m_ctr = 0U; // auto-disarm
            // mark time event 'te' as NOT linked
            te->m_flags = QTE_flagClr(te->m_flags, QTE_FLAG_IS_LINKED);

            QS_BEGIN_PRE(QS_QF_TIMEEVT_AUTO_DISARM, act->m_prio)
                QS_OBJ_PRE(te);      // this time event object
                QS_OBJ_PRE(act);     // the target AO
                QS_U8_PRE(tickRate); // tick rate
            QS_END_PRE()
        }

        // the timeout is posted, but not acknowledged yet
        // NOTE: the counter saturates. Its range is that of the native event
        // queue (QF_EQUEUE_CTR_SIZE), so this matters only for applications
        // that never acknowledge timeouts with QTimeEvt::wasDisarmed()
        if (te->m_nPosted < QTE_MAX_POSTED) {
            ++te->m_nPosted;
        }

        QS_BEGIN_PRE(QS_QF_TIMEEVT_POST, act->m_prio)
            QS_TIME_PRE();            // timestamp
            QS_OBJ_PRE(te);           // the time event object
            QS_SIG_PRE(te->sig);      // signal of this time event
            QS_OBJ_PRE(act);          // the target AO
            QS_U8_PRE(tickRate);      // tick rate
        QS_END_PRE()
        QS_CRIT_EXIT(); // exit critical section before posting

        // asserts if queue overflows
        static_cast<void>(act->POST(te, sender));
    }

    QS_CRIT_ENTRY();
    // update the linked list of time events
    for (;;) {
        te = prev->m_next; // advance down the time evt. list

        // end of the list?
        if (te == nullptr) {

            // any new time events armed since the last run of tick()?
            if (QTimeEvt_head_[tickRate].m_act != nullptr) {

                // sanity check
                Q_ASSERT_INCRIT(430, prev != nullptr);
                prev->m_next = QTimeEvt_head_[tickRate].toTimeEvt();
                QTimeEvt_head_[tickRate].m_act = nullptr;
                te = prev->m_next; // switch to the new list
            }
            else {
                break; // all currently armed time evts. processed
            }
        }

        // time event scheduled for removal?
        if (te->m_ctr == 0U) {
            prev->m_next = te->m_next;

            // mark time event 'te' as NOT linked
            te->m_flags = QTE_flagClr(te->m_flags, QTE_FLAG_IS_LINKED);
            // do NOT advance the prev pointer

            QS_CRIT_EXIT(); // exit crit. section to reduce latency
        }
        else {
            prev = te; // advance to this time event

            QS_CRIT_EXIT(); // exit crit. section to reduce latency
        }
        QS_CRIT_ENTRY(); // re-enter crit. section to continue
    }

    QS_CRIT_EXIT();
}

#endif // (QF_MAX_TICK_RATE > 0U)

//! @endcond

//============================================================================
QHsmDummy::QHsmDummy()
  : QAsm()
{
    m_state.fun = &dummyHandler; // dummy signature
}

//............................................................................
//! @private @memberof QHsmDummy
QState QHsmDummy::dummyHandler(
    void * const me,
    QEvt const * const e) noexcept
{
    Q_UNUSED_PAR(me);
    Q_UNUSED_PAR(e);

    QF_CRIT_STAT
    QF_CRIT_ENTRY();
    Q_ERROR_INCRIT(610);
    QF_CRIT_EXIT();
    return 0U;
}

//............................................................................
void QHsmDummy::init(
    void const * const e,
    std::uint_fast8_t const qsId)
{
    Q_UNUSED_PAR(e);

    QS_CRIT_STAT

    // find out if QS dictionary needed
    bool need_dict = false;
    QS_CRIT_ENTRY();
    if (!QS::isFlagSet(0U)) { // dictionary not produced yet?
        QS::flagSet(0U); // mark the QHsm_top dictionary as produced
        need_dict = true;
    }
    QS_CRIT_EXIT();

    // produce QS dictionary for QP::QHsm::top outside critical section
    if (need_dict) {
        QS_FUN_DICTIONARY(&QP::QHsm::top);
    }

    QS_CRIT_ENTRY();
    QS_BEGIN_PRE(QS_QEP_STATE_INIT, qsId)
        QS_OBJ_PRE(this);        // this state machine object
        QS_FUN_PRE(&QP::QHsm::top); // the source state
        QS_FUN_PRE(nullptr);        // the target of the initial tran.
    QS_END_PRE()
    QS_CRIT_EXIT();
}
//............................................................................
void QHsmDummy::dispatch(
    QEvt const * const e,
    std::uint_fast8_t const qsId)
{
    QS_CRIT_STAT
    QS_CRIT_ENTRY();
    QS_BEGIN_PRE(QS_QEP_DISPATCH, qsId)
        QS_TIME_PRE();             // time stamp
        QS_SIG_PRE(e->sig);        // the signal of the event
        QS_OBJ_PRE(this);          // this state machine object
        QS_FUN_PRE(nullptr);       // the current state
    QS_END_PRE()
    QS_CRIT_EXIT();
}
//............................................................................
bool QHsmDummy::isIn(QStateHandler const stateHndl) {
    Q_UNUSED_PAR(stateHndl);
    return false;
}
//............................................................................
QStateHandler QHsmDummy::getStateHandler() const noexcept {
    return m_state.fun; // public "getter" to the state handler (function)
}

//============================================================================
QActiveDummy::QActiveDummy()
  : QActive(nullptr)
{
    m_state.fun = &QHsmDummy::dummyHandler; // dummy signature
}
//............................................................................
void QActiveDummy::init(
    void const * const e,
    std::uint_fast8_t const qsId)
{
    Q_UNUSED_PAR(e);
    Q_UNUSED_PAR(qsId);

    QS_CRIT_STAT

    // find out if QS dictionary needed
    bool need_dict = false;
    QS_CRIT_ENTRY();
    if ((QS::priv_.flags & 0x01U) == 0U) {
        QS::priv_.flags |= 0x01U;
        need_dict = true;
    }
    QS_CRIT_EXIT();

    // produce QS dictionary for QP::QHsm::top outside critical section
    if (need_dict) {
        QS_FUN_DICTIONARY(&QP::QHsm::top);
    }

    QS_CRIT_ENTRY();
    QS_BEGIN_PRE(QS_QEP_STATE_INIT, m_prio)
        QS_OBJ_PRE(this);        // this state machine object
        QS_FUN_PRE(&QP::QHsm::top); // the source state
        QS_FUN_PRE(nullptr);        // the target of the initial tran.
    QS_END_PRE()
    QS_CRIT_EXIT();
}
//............................................................................
void QActiveDummy::dispatch(
    QEvt const * const e,
    std::uint_fast8_t const qsId)
{
    Q_UNUSED_PAR(qsId);

    QS_CRIT_STAT
    QS_CRIT_ENTRY();
    QS_BEGIN_PRE(QS_QEP_DISPATCH, getPrio())
        QS_TIME_PRE();           // time stamp
        QS_SIG_PRE(e->sig);      // the signal of the event
        QS_OBJ_PRE(this);        // this state machine object
        QS_FUN_PRE(nullptr);     // the current state
    QS_END_PRE()
    QS_CRIT_EXIT();
}
//............................................................................
bool QActiveDummy::fakePost(
    QEvt const * const e,
    std::uint_fast16_t const margin,
    void const * const sender) noexcept
{
    QF_CRIT_STAT
    QF_CRIT_ENTRY();

    // the dummy AO always accepts the event (it is not really posted)
    constexpr bool status {true};

    // is it a mutable event?
    if (e->poolNum_ != 0U) {
        QEvt_refCtr_inc_(e);
    }

    QS_BEGIN_PRE(QS_QF_ACTIVE_POST, m_prio)
        QS_TIME_PRE();      // timestamp
        QS_OBJ_PRE(sender); // the sender object
        QS_SIG_PRE(e->sig); // the signal of the event
        QS_OBJ_PRE(this);   // this active object
        QS_2U8_PRE(e->poolNum_, e->refCtr_);
        QS_EQC_PRE(0U);     // # free entries
        QS_EQC_PRE(margin); // margin requested
    QS_END_PRE()

    QF_CRIT_EXIT();

    // callback to examine the posted event under the same conditions
    // as producing the #QS_QF_ACTIVE_POST trace record, which are:
    // the local filter for this AO ('m_prio') is set
    if (QS_LOC_CHECK_(m_prio)) {
        QS::onTestPost(sender, this, e, status);
    }

    // recycle the event immediately, because it was not really posted
#if (QF_MAX_EPOOL > 0U)
    QF::gc(e);
#endif

    return status; // the event is "posted" correctly
}
//............................................................................
void QActiveDummy::fakePostLIFO(QEvt const * const e) noexcept {
    QF_CRIT_STAT
    QF_CRIT_ENTRY();

    // is it a mutable event?
    if (e->poolNum_ != 0U) {
        QEvt_refCtr_inc_(e);
    }

    QS_BEGIN_PRE(QS_QF_ACTIVE_POST_LIFO, m_prio)
        QS_TIME_PRE();      // timestamp
        QS_SIG_PRE(e->sig); // the signal of this event
        QS_OBJ_PRE(this);   // this active object
        QS_2U8_PRE(e->poolNum_, e->refCtr_);
        QS_EQC_PRE(0U);     // # free entries
        QS_EQC_PRE(0U);     // min # free entries
    QS_END_PRE()

    QF_CRIT_EXIT();

    // callback to examine the posted event under the same conditions
    // as producing the #QS_QF_ACTIVE_POST trace record, which are:
    // the local filter for this AO ('m_prio') is set
    if (QS_LOC_CHECK_(m_prio)) {
        QS::onTestPost(nullptr, this, e, true);
    }
    // recycle the event immediately, because it was not really posted
#if (QF_MAX_EPOOL > 0U)
    QF::gc(e);
#endif
}
//............................................................................
QStateHandler QActiveDummy::getStateHandler() const noexcept {
    // NOTE: this function does NOT apply critical section, so it can
    // be safely called from an already established critical section.
    return m_state.fun; // public "getter" to the state handler (function)
}

} // namespace QP

#endif // Q_UTEST
