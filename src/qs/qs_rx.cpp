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
#define QP_IMPL         // this is QP implementation
#include "qp_port.hpp"  // QP port
#include "qp_pkg.hpp"   // QP package-scope interface
#include "qs_port.hpp"  // QS port
#include "qs_pkg.hpp"   // QS package-scope interface
#include "qsafe.h"      // QP Functional Safety (FuSa) Subsystem

//============================================================================
//! @cond INTERNAL

namespace { // unnamed local namespace

Q_DEFINE_THIS_MODULE("qs_rx")

// enumerated states of the QS-RX state machine
enum RxState : std::uint8_t {
    ERROR_STATE,
    WAIT4_SEQ,
    WAIT4_REC,
    WAIT4_INFO_FRAME,
    WAIT4_CMD_ID,
    WAIT4_CMD_PARAMS,
    WAIT4_CMD_FRAME,
    WAIT4_RESET_FRAME,
    WAIT4_TICK_RATE,
    WAIT4_TICK_FRAME,
    WAIT4_PPF_OFFS,
    WAIT4_PPF_SIZE,
    WAIT4_PPF_NUM,
    WAIT4_PPF_DATA,
    WAIT4_PPF_FRAME,
    WAIT4_FILTER_LEN,
    WAIT4_FILTER_DATA,
    WAIT4_FILTER_FRAME,
    WAIT4_OBJ_KIND,
    WAIT4_OBJ_ADDR,
    WAIT4_OBJ_FRAME,
    WAIT4_QUERY_KIND,
    WAIT4_QUERY_FRAME,
    WAIT4_EVT_PRIO,
    WAIT4_EVT_SIG,
    WAIT4_EVT_LEN,
    WAIT4_EVT_PAR,
    WAIT4_EVT_FRAME,

#ifdef Q_UTEST
    WAIT4_TEST_SETUP_FRAME,
    WAIT4_TEST_TEARDOWN_FRAME,
    WAIT4_TEST_PROBE_DATA,
    WAIT4_TEST_PROBE_ADDR,
    WAIT4_TEST_PROBE_FRAME,
    WAIT4_TEST_CONTINUE_FRAME,
#endif // Q_UTEST
};

//............................................................................
struct CmdVar {
    std::uint32_t param[3];
    std::uint8_t  idx;
    std::uint8_t  cmdId;
};

struct TickVar {
    std::uint_fast8_t rate;
};

struct PPFVar { // Peek/Poke/Fill
    std::uint32_t data;
    std::uint16_t offs;
    std::uint8_t  size;
    std::uint8_t  num;
    std::uint8_t  idx;
    QP::QS_RxRecords recId;
};

struct FltVar {
    std::uint8_t data[16];
    std::uint8_t idx;
    QP::QS_RxRecords recId;
};

struct ObjVar {
    QP::QSObj    addr;
    std::uint8_t idx;
    std::uint8_t kind; // see qs.hpp, enum QS_ObjKind
    QP::QS_RxRecords recId;
};

struct EvtVar {
    QP::QEvt     *e;
    std::uint8_t *p;
    QP::QSignal   sig;
    std::uint16_t len;
    std::uint8_t  prio;
    std::uint8_t  idx;
};

// internal helper functions...
void rxParseData_(std::uint8_t const b) noexcept;
void rxParseRec_ (std::uint8_t const b) noexcept;
void rxHandleGoodFrame_(std::uint8_t const state);
void rxHandleBadFrame_ (std::uint8_t const state) noexcept;
void rxReportAck_ (QP::QS_RxRecords const recId) noexcept;
void rxReportDone_(QP::QS_RxRecords const recId) noexcept;
void rxReportError_(std::uint8_t const code) noexcept;
void queryCurrObj_(QP::QS_ObjKind const obj_kind) noexcept;

bool rxParseMisc_(std::uint8_t const b) noexcept;
bool rxParseCmd_(std::uint8_t const b) noexcept;
bool rxParseFilter_(std::uint8_t const b) noexcept;
bool rxParseObj_(std::uint8_t const b) noexcept;
bool rxParsePPF_(std::uint8_t const b) noexcept;
#if (QF_MAX_EPOOL > 0U)
bool rxParseEvt_(std::uint8_t const b) noexcept;
#endif
#ifdef Q_UTEST
bool rxParseQUTest_(std::uint8_t const b) noexcept;
#endif
void rxPoke_() noexcept;

void rxHandleGoodInfo_();
void rxHandleGoodCmd_();
void rxHandleGoodTick_();
void rxHandleGoodPPF_();
void rxHandleGoodFilter_();
void rxHandleGoodObj_();
void rxHandleGoodEvt_();
#ifdef Q_UTEST
void rxHandleGoodTestSetup_();
void rxHandleGoodTestProbe_();
#endif

struct QueryData {
    void const *obj;
    void const *ptr;
    QP::QStateHandler fun;
    std::uint8_t id;
    std::uint32_t val1;
    std::uint32_t val2;
    std::uint32_t val3;
    std::uint32_t val4;
};

void queryCurrObjOut_(QP::QS_ObjKind const obj_kind,
    QueryData const * const data);
bool queryCurrAO_(QueryData * const data);
#if (QF_MAX_EPOOL > 0U)
bool queryCurrEP_(QueryData * const data);
#endif

void tran_(RxState const target) noexcept;

} // unnamed namespace

//============================================================================
namespace QP {

struct RxAttr {
    void         *currObj[QS_OBJ_SM_AO];
    std::uint8_t  currId[4];
    std::uint8_t *buf;
    QP::QSCtr     end;
    QP::QSCtr     head;
    QP::QSCtr     tail;
    std::uint8_t  state;
    std::uint8_t  esc;
    std::uint8_t  seq;
    std::uint8_t  chksum;
    union Variant {
        CmdVar   cmd;
        TickVar  tick;
        PPFVar   ppf;
        FltVar   flt;
        ObjVar   obj;
        EvtVar   evt;
#ifdef Q_UTEST
        QP::QS::TProbe tp;
#endif // Q_UTEST
    } var;
};

//! @endcond
//----------------------------------------------------------------------------

RxAttr l_rxPriv_;
RxAttr &QS::rxPriv_ {l_rxPriv_};

//............................................................................
void QS::rxInitBuf(
    std::uint8_t * const sto,
    std::uint16_t const stoSize) noexcept
{
    QS_CRIT_STAT
    QS_CRIT_ENTRY();
    // the QS-RX buffer must be provided (and not be too small)
    Q_REQUIRE_INCRIT(100, (sto != nullptr) && (stoSize > 8U));
#if (QS_CTR_SIZE < 2U)
    // the size of the QS-RX buffer must fit in QSCtr
    Q_REQUIRE_INCRIT(101, stoSize <= static_cast<std::uint16_t>(
            static_cast<QSCtr>(~static_cast<QSCtr>(0U))));
#endif
    QS_CRIT_EXIT();

    rxPriv_.buf = &sto[0];
    rxPriv_.end = static_cast<QSCtr>(stoSize);

    // generate object dictionary for the "QS_RX" source of trace records
    beginRec_(static_cast<std::uint_fast8_t>(QS_OBJ_DICT));
        QS_OBJ_PRE(&rxPriv_);
        QS_STR_PRE("QS_RX");
    endRec_();
    // no QS_REC_DONE(), because QS is not running yet

#ifdef Q_UTEST
    tstPriv_.inTestLoop = false;
#endif // Q_UTEST

    tran_(WAIT4_SEQ); // initial transition in the QS-RX state machine
}

//............................................................................
void QS::rxParse() {
    QSCtr tail = rxPriv_.tail; // move member into temporary
    while (rxPriv_.head != tail) { // QS-RX buffer NOT empty?
        std::uint8_t b = rxPriv_.buf[tail]; // get byte at the tail
        ++tail;
        if (tail == rxPriv_.end) { // tail at the end?
            tail = 0U; // wrap tail around
        }
        rxPriv_.tail = tail; // update the original

        if (QP::QS::rxPriv_.esc != 0U) { // escaped byte arrived?
            QP::QS::rxPriv_.esc = 0U; // don't escape the next byte
            b ^= QS_ESC_XOR; // escape the byte

            QP::QS::rxPriv_.chksum += b; // update after escaping
            rxParseData_(b); // parse one byte in the QS-RX state machine
        }
        else if (b == QS_ESC) { // escape byte?
            QP::QS::rxPriv_.esc = 1U; // remember to escape *next* byte
        }
        else if (b == QS_FRAME) {
            // get ready for the next frame
            b = QP::QS::rxPriv_.state; // save the current state in b
            QP::QS::rxPriv_.esc = 0U; // don't escape the next byte
            tran_(WAIT4_SEQ);


            // validate the complete frame
            if (QP::QS::rxPriv_.chksum == QS_GOOD_CHKSUM) {
                QP::QS::rxPriv_.chksum = 0U;
                rxHandleGoodFrame_(b);
            }
            else { // bad checksum
                QP::QS::rxPriv_.chksum = 0U;
                rxReportError_(0x41U);
                rxHandleBadFrame_(b);
            }
        }
        else { // none of the special bytes
            QP::QS::rxPriv_.chksum += b;
            rxParseData_(b); // parse one byte in the state machine
        }

        // the parsing might have consumed more bytes (e.g., QS_TEST_PAUSE()
        // called from a QS-RX callback), so take the current tail
        tail = rxPriv_.tail;
    }
}
//............................................................................
void QS::rxParseBuf(std::uint16_t const len) {
    rxPriv_.tail = 0U; // start parsing from the beginning of the buffer
    rxPriv_.head = len; // parse only the requested number of bytes
    rxParse(); // parse the received bytes
}
//............................................................................
bool QS::rxPut(std::uint8_t const b) noexcept {
    // NOTE: does not need critical section
    // But requires system-level memory access (QF_MEM_SYS()).

    QSCtr head = rxPriv_.head + 1U;
    if (head == rxPriv_.end) { // end reached?
        head = 0U; // wrap around
    }
    bool success = false; // assume buffer full
    if (head != rxPriv_.tail) { // buffer NOT full?
        rxPriv_.buf[rxPriv_.head] = b;
        rxPriv_.head = head; // update the head to a *valid* index
        success = true; // byte placed in the buffer
    }
    return success;
}
//............................................................................
std::uint16_t QS::rxGetFree() noexcept {
    // NOTE: Must be called IN critical section.
    // Also requires system-level memory access (QF_MEM_SYS()).

    QSCtr const head = rxPriv_.head;
    std::uint16_t nFree = 0U;
    if (head == rxPriv_.tail) { // buffer empty?
        nFree = static_cast<std::uint16_t>(rxPriv_.end - 1U);
    }
    else if (head < rxPriv_.tail) { // head "behind" the tail?
        nFree = static_cast<std::uint16_t>(rxPriv_.tail - (head + 1U));
    }
    else { // must be head "after" the tail
        nFree = static_cast<std::uint16_t>((head + 1U) - rxPriv_.tail);
        nFree = static_cast<std::uint16_t>(rxPriv_.end - nFree);
    }
    return nFree;
}

//............................................................................
bool QS::setCurrObj(std::uint8_t const obj_kind,
                    void * const obj_ptr) noexcept
{
    bool status = true;
    switch (obj_kind) {
        case QS_OBJ_SM: // intentionally fall through
        case QS_OBJ_AO: // intentionally fall through
        case QS_OBJ_MP: // intentionally fall through
        case QS_OBJ_EQ: // intentionally fall through
        case QS_OBJ_TE: // intentionally fall through
        case QS_OBJ_AP: rxPriv_.currObj[obj_kind] = obj_ptr; break;
        case QS_OBJ_SM_AO:
            rxPriv_.currObj[QS_OBJ_SM] = obj_ptr;
            rxPriv_.currObj[QS_OBJ_AO] = obj_ptr;
            rxPriv_.currId[0] = 0U;
            break;
        default: status = false; break; // wrong obj_kind
    }
    return status;
}
//............................................................................
void *QS::getCurrObj(std::uint8_t const obj_kind) noexcept {
    void *obj_ptr = nullptr;
    switch (obj_kind) {
        case QS_OBJ_SM: // intentionally fall through
        case QS_OBJ_AO: // intentionally fall through
        case QS_OBJ_MP: // intentionally fall through
        case QS_OBJ_EQ: // intentionally fall through
        case QS_OBJ_TE: // intentionally fall through
        case QS_OBJ_AP:    obj_ptr = rxPriv_.currObj[obj_kind];  break;
        case QS_OBJ_SM_AO: obj_ptr = rxPriv_.currObj[QS_OBJ_SM]; break;
        default: // empty
            break;
    }
    return obj_ptr;
}
//............................................................................
bool QS::setCurrId(std::uint8_t const obj_kind,
    std::uint8_t const obj_id) noexcept
{
    bool status = true; // assume successful setting
    switch (obj_kind) {
        case QS_OBJ_AO:
            rxPriv_.currId[0] = obj_id;
            // invalidate the current-obj pointer for the AO
            rxPriv_.currObj[QS_OBJ_AO] = nullptr;
            break;
        case QS_OBJ_EP:
            rxPriv_.currId[1] = obj_id;
            break;
        default: // no other object kinds support the current Id (currId)
            status = false; // wrong obj_kind
            break;
    }
    return status;
}
//............................................................................
std::uint8_t QS::getCurrId(std::uint8_t const obj_kind) noexcept {
    std::uint8_t obj_id = 0U; // assume no current ID provided
    switch (obj_kind) {
        case QS_OBJ_AO:
            obj_id = rxPriv_.currId[0]; // current ID for Active Object
            break;
        case QS_OBJ_EP:
            obj_id = rxPriv_.currId[1]; // current ID for Event Pool
            break;
        default: // no other object kinds support the current Id (currId)
            break;
    }
    return obj_id;
}

} // namespace QP

//============================================================================
//! @cond INTERNAL
namespace { // unnamed local namespace

void tran_(RxState const target) noexcept {
    // transition the QS-RX state machine to the target state
    QP::QS::rxPriv_.state = static_cast<std::uint8_t>(target);
}

//............................................................................
void rxParseData_(std::uint8_t const b) noexcept {
    // the following subroutines parse one byte
    // according to the current state of the QS-RX state machine
    if (rxParseMisc_(b)) {
        // states: WAIT4_SEQ, WAIT4_REC, WAIT4_TICK_RATE, WAIT4_QUERY_KIND
    }
    else if (rxParseCmd_(b)) {
        // states: WAIT4_CMD_ID, WAIT4_CMD_PARAMS, WAIT4_CMD_FRAME
    }
    else if (rxParseFilter_(b)) {
        // states: WAIT4_FILTER_LEN, WAIT4_FILTER_DATA, WAIT4_FILTER_FRAME
    }
    else if (rxParseObj_(b)) {
        // states: WAIT4_OBJ_KIND, WAIT4_OBJ_ADDR, WAIT4_OBJ_FRAME
    }
    else if (rxParsePPF_(b)) { // peek/poke/fill
        // states: WAIT4_PPF_OFFS, WAIT4_PPF_SIZE, WAIT4_PPF_NUM,
        // WAIT4_PPF_DATA, WAIT4_PPF_FRAME
    }
#if (QF_MAX_EPOOL > 0U)
    else if (rxParseEvt_(b)) {
        // states: WAIT4_EVT_PRIO, WAIT4_EVT_SIG, WAIT4_EVT_LEN,
        // WAIT4_EVT_PAR, WAIT4_EVT_FRAME
    }
#endif
#ifdef Q_UTEST
    else if (rxParseQUTest_(b)) {
        // states:
    }
#endif
    else { // state machine in an unknown state
        rxReportError_(0x45U);
        tran_(ERROR_STATE); // transition to ERROR
    }
}
//............................................................................
void rxParseRec_(std::uint8_t const b) noexcept {
    switch (b) {
        case QP::QS_RX_INFO: // target info request
            tran_(WAIT4_INFO_FRAME);
            break;
        case QP::QS_RX_COMMAND:
            tran_(WAIT4_CMD_ID);
            break;
        case QP::QS_RX_RESET:
            tran_(WAIT4_RESET_FRAME);
            break;
        case QP::QS_RX_TICK:
            tran_(WAIT4_TICK_RATE);
            break;
        case QP::QS_RX_PEEK: // intentionally fall-through
        case QP::QS_RX_POKE: // intentionally fall-through
        case QP::QS_RX_FILL:
            // peek/poke/fill are similar and are handled
            // by the same part of the QS-RX state machine
            // store (Peek/Poke/Fill)
            QP::QS::rxPriv_.var.ppf.recId = static_cast<QP::QS_RxRecords>(b);

            // peek/poke/fill require the current AP-obj to be provided
            if (QP::QS::rxPriv_.currObj[QP::QS_OBJ_AP] != nullptr) {
                QP::QS::rxPriv_.var.ppf.offs = 0U;
                QP::QS::rxPriv_.var.ppf.idx  = 0U;
                tran_(WAIT4_PPF_OFFS);
            }
            else { // current AP-obj not provided -- abort
                rxReportError_(b);
                tran_(ERROR_STATE);
            }
            break;
        case QP::QS_RX_GLB_FILTER: // intentionally fall-through
        case QP::QS_RX_LOC_FILTER:
            // global and local filters are similar and are handled
            // by the same part of the QS-RX state machine
            QP::QS::rxPriv_.var.flt.recId = static_cast<QP::QS_RxRecords>(b);
            tran_(WAIT4_FILTER_LEN);
            break;
        case QP::QS_RX_AO_FILTER: // intentionally fall-through
        case QP::QS_RX_CURR_OBJ:
            // the legacy AO-filter and current obj are similar and are
            // handled by the same part of the QS-RX state machine
            QP::QS::rxPriv_.var.obj.recId = static_cast<QP::QS_RxRecords>(b);
            tran_(WAIT4_OBJ_KIND);
            break;
        case QP::QS_RX_QUERY_CURR:
            QP::QS::rxPriv_.var.obj.recId = QP::QS_RX_QUERY_CURR;
            tran_(WAIT4_QUERY_KIND);
            break;
        case QP::QS_RX_EVENT:
#if (QF_MAX_EPOOL > 0U)
            tran_(WAIT4_EVT_PRIO);
#else // no event pools to allocate the event from
            rxReportError_(static_cast<std::uint8_t>(QP::QS_RX_EVENT));
            tran_(ERROR_STATE);
#endif // (QF_MAX_EPOOL > 0U)
            break;

#ifdef Q_UTEST
        case QP::QS_RX_TEST_SETUP:
            tran_(WAIT4_TEST_SETUP_FRAME);
            break;
        case QP::QS_RX_TEST_TEARDOWN:
            tran_(WAIT4_TEST_TEARDOWN_FRAME);
            break;
        case QP::QS_RX_TEST_CONTINUE:
            tran_(WAIT4_TEST_CONTINUE_FRAME);
            break;
        case QP::QS_RX_TEST_PROBE:
            if (QP::QS::tstPriv_.tpNum <
                static_cast<std::uint8_t>(QP::QS::tstPriv_.tpBuf.size()))
            {
                QP::QS::rxPriv_.var.tp.data = 0U;
                QP::QS::rxPriv_.var.tp.idx  = 0U;
                tran_(WAIT4_TEST_PROBE_DATA);
            }
            else { // number of Test-Probes exceeded
                rxReportError_(QP::QS_RX_TEST_PROBE);
                tran_(ERROR_STATE);
            }
            break;
#endif // Q_UTEST

        default:
            rxReportError_(0x43U);
            tran_(ERROR_STATE);
            break;
    }
}
//............................................................................
bool rxParseMisc_(std::uint8_t const b) noexcept {
    bool handled = true; // assume that the byte will be handled
    switch (QP::QS::rxPriv_.state) {
        case WAIT4_SEQ: {
            ++QP::QS::rxPriv_.seq;
            if (QP::QS::rxPriv_.seq != b) {
                rxReportError_(0x42U);
                QP::QS::rxPriv_.seq = b; // update the sequence
            }
            tran_(WAIT4_REC);
            break;
        }
        case WAIT4_REC: {
            rxParseRec_(b);
            break;
        }
        case WAIT4_TICK_RATE: {
            QP::QS::rxPriv_.var.tick.rate = static_cast<std::uint_fast8_t>(b);
            tran_(WAIT4_TICK_FRAME);
            break;
        }
        case WAIT4_QUERY_KIND: {
            QP::QS::rxPriv_.var.obj.kind = b;
            tran_(WAIT4_QUERY_FRAME);
            break;
        }
        case WAIT4_INFO_FRAME:  // intentionally fall through
        case WAIT4_RESET_FRAME: // intentionally fall through
        case WAIT4_QUERY_FRAME: // intentionally fall through
        case WAIT4_TICK_FRAME:  // intentionally fall through
        case ERROR_STATE: {
            // keep ignoring the data until a good frame is collected
            break;
        }
        default: // different QS-RX state
            handled = false; // not handled
            break;
    }
    return handled;
}
//............................................................................
bool rxParseCmd_(std::uint8_t const b) noexcept {
    bool handled = true; // assume that the byte will be handled
    switch (QP::QS::rxPriv_.state) {
        case WAIT4_CMD_ID: {
            QP::QS::rxPriv_.var.cmd.cmdId    = b;
            QP::QS::rxPriv_.var.cmd.idx      = 0U; // counts *bits*
            QP::QS::rxPriv_.var.cmd.param[0] = 0U;
            QP::QS::rxPriv_.var.cmd.param[1] = 0U;
            QP::QS::rxPriv_.var.cmd.param[2] = 0U;
            tran_(WAIT4_CMD_PARAMS);
            break;
        }
        case WAIT4_CMD_PARAMS: {
            QP::QS::rxPriv_.var.cmd.param[QP::QS::rxPriv_.var.cmd.idx >> 5U] |=
                (static_cast<std::uint32_t>(b)
                    << (QP::QS::rxPriv_.var.cmd.idx & 0x1FU));
            QP::QS::rxPriv_.var.cmd.idx += 8U; // 8 more bits
            // is the expected number of bits for 3 4-byte params reached?
            if (QP::QS::rxPriv_.var.cmd.idx == (8U * 3U * 4U)) {
                tran_(WAIT4_CMD_FRAME);
            }
            break;
        }
        case WAIT4_CMD_FRAME: {
            // keep ignoring the data until a frame is collected
            break;
        }
        default: // different QS-RX state
            handled = false; // not handled
            break;
    }
    return handled;
}
//............................................................................
bool rxParseFilter_(std::uint8_t const b) noexcept {
    bool handled = true; // assume that the byte will be handled
    switch (QP::QS::rxPriv_.state) {
        case WAIT4_FILTER_LEN: {
            // the filter length (# bytes) must match the expected size
            if (b == sizeof(QP::QS::rxPriv_.var.flt.data)) {
                QP::QS::rxPriv_.var.flt.idx = 0U;
                tran_(WAIT4_FILTER_DATA);
            }
            else { // unexpected filter length
                rxReportError_(static_cast<std::uint8_t>(
                    QP::QS::rxPriv_.var.flt.recId));
                tran_(ERROR_STATE);
            }
            break;
        }
        case WAIT4_FILTER_DATA: {
            // receive the filter data one byte at a time
            QP::QS::rxPriv_.var.flt.data[QP::QS::rxPriv_.var.flt.idx] = b;
            ++QP::QS::rxPriv_.var.flt.idx;
            // is the expected # bytes reached?
            if (QP::QS::rxPriv_.var.flt.idx
                == sizeof(QP::QS::rxPriv_.var.flt.data))
            {
                tran_(WAIT4_FILTER_FRAME);
            }
            break;
        }
        case WAIT4_FILTER_FRAME: {
            // keep ignoring the data until a frame is collected
            break;
        }
        default: // different QS-RX state
            handled = false; // not handled
            break;
    }
    return handled;
}
//............................................................................
bool rxParseObj_(std::uint8_t const b) noexcept {
    bool handled = true; // assume that the byte will be handled
    switch (QP::QS::rxPriv_.state) {
        case WAIT4_OBJ_KIND: {
            QP::QS::rxPriv_.var.obj.kind = b;
            QP::QS::rxPriv_.var.obj.addr = 0U;
            QP::QS::rxPriv_.var.obj.idx  = 0U; // counts *bits* in the obj address
            tran_(WAIT4_OBJ_ADDR);
            break;
        }
        case WAIT4_OBJ_ADDR: {
            QP::QS::rxPriv_.var.obj.addr |=
               (static_cast<QP::QSObj>(b) << QP::QS::rxPriv_.var.obj.idx);
            QP::QS::rxPriv_.var.obj.idx += 8U; // 8 more bits of address
            // do we have the complete obj address?
            if (QP::QS::rxPriv_.var.obj.idx == (8U * QS_OBJ_PTR_SIZE)) {
                tran_(WAIT4_OBJ_FRAME);
            }
            break;
        }
        case WAIT4_OBJ_FRAME: {
            // keep ignoring the data until a frame is collected
            break;
        }
        default: // different QS-RX state
            handled = false; // not handled
            break;
    }
    return handled;
}
//............................................................................
bool rxParsePPF_(std::uint8_t const b) noexcept {
    // PPF is for peek/poke/fill
    bool handled = true; // assume that the byte will be handled
    switch (QP::QS::rxPriv_.state) {
        case WAIT4_PPF_OFFS: {
            if (QP::QS::rxPriv_.var.ppf.idx == 0U) { // need 1st byte of offset?
                QP::QS::rxPriv_.var.ppf.offs = static_cast<std::uint16_t>(b);
                QP::QS::rxPriv_.var.ppf.idx  = 1U;
            }
            else { // already have the 1st byte
                QP::QS::rxPriv_.var.ppf.offs |=
                    static_cast<std::uint16_t>(
                        static_cast<std::uint16_t>(b) << 8U);
                tran_(WAIT4_PPF_SIZE);
            }
            break;
        }
        case WAIT4_PPF_SIZE: {
            // any of the supported sizes?
            if ((b == 1U) || (b == 2U) || (b == 4U)) {
                QP::QS::rxPriv_.var.ppf.size = b;
                tran_(WAIT4_PPF_NUM);
            }
            else {
                rxReportError_(static_cast<std::uint8_t>(
                    QP::QS::rxPriv_.var.ppf.recId));
                tran_(ERROR_STATE);
            }
            break;
        }
        case WAIT4_PPF_NUM: {
            if (b > 0U) { // valid number of elements?
                QP::QS::rxPriv_.var.ppf.num  = b;
                QP::QS::rxPriv_.var.ppf.data = 0U;
                QP::QS::rxPriv_.var.ppf.idx  = 0U;
                tran_((QP::QS::rxPriv_.var.ppf.recId == QP::QS_RX_PEEK)
                      ? WAIT4_PPF_FRAME
                      : WAIT4_PPF_DATA);
            }
            else { // invalid number of elements
                rxReportError_(static_cast<std::uint8_t>(
                    QP::QS::rxPriv_.var.ppf.recId));
                tran_(ERROR_STATE);
            }
            break;
        }
        case WAIT4_PPF_DATA: {
            QP::QS::rxPriv_.var.ppf.data |= (static_cast<std::uint32_t>(b)
                << QP::QS::rxPriv_.var.ppf.idx);
            QP::QS::rxPriv_.var.ppf.idx += 8U; // idx counts BITS

            // did we receive all data bits corresponding to the
            // size of the element?
            if ((QP::QS::rxPriv_.var.ppf.idx >> 3U)
                == QP::QS::rxPriv_.var.ppf.size)
            {
                // is this for QS_RX_POKE command?
                if (QP::QS::rxPriv_.var.ppf.recId == QP::QS_RX_POKE) {
                    // more elements to come after this one?
                    if (QP::QS::rxPriv_.var.ppf.num > 1U) {
                        rxPoke_(); // poke the received element
                        --QP::QS::rxPriv_.var.ppf.num;
                    }
                    else { // the last (or the only) element
                        // NOTE: the last element is poked only after the
                        // checksum of the whole frame has been verified,
                        // see rxHandleGoodPPF_()
                        tran_(WAIT4_PPF_FRAME);
                    }
                }
                else { // must be QS_RX_FILL
                    tran_(WAIT4_PPF_FRAME);
                }
            }
            break;
        }
        case WAIT4_PPF_FRAME: {
            // keep ignoring the data until a frame is collected
            break;
        }
        default: // different QS-RX state
            handled = false; // not handled
            break;
    }
    return handled;
}
//............................................................................
#if (QF_MAX_EPOOL > 0U)
bool rxParseEvt_(std::uint8_t const b) noexcept {
    bool handled = true; // assume that the byte will be handled
    switch (QP::QS::rxPriv_.state) {
        case WAIT4_EVT_PRIO: {
            // "event prio" is used as the AO prio. for posting the event
            // or special cases for: event publishing, dispatching,
            // and initializing (initial event).
            QP::QS::rxPriv_.var.evt.prio = b;
            QP::QS::rxPriv_.var.evt.sig  = 0U;
            QP::QS::rxPriv_.var.evt.idx  = 0U; // counts *bits* for evt.sig
            tran_(WAIT4_EVT_SIG);
            break;
        }
        case WAIT4_EVT_SIG: {
            QP::QS::rxPriv_.var.evt.sig |=
                (static_cast<std::uint32_t>(b) << QP::QS::rxPriv_.var.evt.idx);
            QP::QS::rxPriv_.var.evt.idx += 8U;
            if (QP::QS::rxPriv_.var.evt.idx == 16U) { // 16-bit signal received?
                QP::QS::rxPriv_.var.evt.len = 0U; // parameter length [bytes]
                QP::QS::rxPriv_.var.evt.idx = 0U; // count *bits* in evt.len
                tran_(WAIT4_EVT_LEN);
            }
            break;
        }
        case WAIT4_EVT_LEN: {
            QP::QS::rxPriv_.var.evt.len |=
                (static_cast<std::uint32_t>(b) << QP::QS::rxPriv_.var.evt.idx);
            QP::QS::rxPriv_.var.evt.idx += 8U;
            if (QP::QS::rxPriv_.var.evt.idx == 16U) { // 16-bit len received?
                if ((QP::QS::rxPriv_.var.evt.len + sizeof(QP::QEvt))
                    <= QP::QF::poolGetMaxBlockSize())
                { // would that event fit in the Event Pools?
                    // report Ack before generating any other QS records
                    rxReportAck_(QP::QS_RX_EVENT);

                    // dynamically allocate the event
                    QP::QS::rxPriv_.var.evt.e = QP::QF::newX_(
                        static_cast<std::uint_fast16_t>(
                            QP::QS::rxPriv_.var.evt.len + sizeof(QP::QEvt)),
                        0U, // margin
                        QP::QS::rxPriv_.var.evt.sig);
                    if (QP::QS::rxPriv_.var.evt.e != nullptr) { // allocated?
                        // point evt.p to the event *parameters*
                        QP::QS::rxPriv_.var.evt.p =
                            reinterpret_cast<std::uint8_t*>(
                                QP::QS::rxPriv_.var.evt.e);
                        QP::QS::rxPriv_.var.evt.p =
                            &QP::QS::rxPriv_.var.evt.p[sizeof(QP::QEvt)];

                        if (QP::QS::rxPriv_.var.evt.len > 0U) { // any params?
                            tran_(WAIT4_EVT_PAR);
                        }
                        else {
                            tran_(WAIT4_EVT_FRAME);
                        }
                    }
                    else { // event allocation failed
                        rxReportError_(static_cast<std::uint8_t>(
                            QP::QS_RX_EVENT));
                        tran_(ERROR_STATE);
                    }
                }
                else { // event won't fit in any Event Pools
                    rxReportError_(static_cast<std::uint8_t>(
                        QP::QS_RX_EVENT));
                    tran_(ERROR_STATE);
                }
            }
            break;
        }
        case WAIT4_EVT_PAR: { // event parameters
            // collect event parameters one byte at a time
            *QP::QS::rxPriv_.var.evt.p = b;
            ++QP::QS::rxPriv_.var.evt.p;
            --QP::QS::rxPriv_.var.evt.len;
            if (QP::QS::rxPriv_.var.evt.len == 0U) {
                tran_(WAIT4_EVT_FRAME);
            }
            break;
        }
        case WAIT4_EVT_FRAME: {
            // keep ignoring the data until a frame is collected
            break;
        }
        default: // different QS-RX state
            handled = false; // not handled
            break;
    }
    return handled;
}
#endif // (QF_MAX_EPOOL > 0U)
//............................................................................
void rxPoke_() noexcept {
    QS_CRIT_STAT
    QS_CRIT_ENTRY(); // Q_ERROR_INCRIT() below requires a critical section

    // poke the memory according to the received data
    std::uint8_t * ptr = // data to poke
        static_cast<std::uint8_t *>(QP::QS::rxPriv_.currObj[QP::QS_OBJ_AP]);
    ptr = &ptr[QP::QS::rxPriv_.var.ppf.offs]; // shift by the offset
    switch (QP::QS::rxPriv_.var.ppf.size) {
        case 1U: // 1-byte (uint8_t) poke
            *ptr = static_cast<std::uint8_t>(QP::QS::rxPriv_.var.ppf.data);
            break;
        case 2U: // 2-byte (uint16_t) poke
            *reinterpret_cast<std::uint16_t *>(ptr) =
                static_cast<std::uint16_t>(QP::QS::rxPriv_.var.ppf.data);
            break;
        case 4U: // 4-byte (uint32_t) poke
            *reinterpret_cast<std::uint32_t *>(ptr) =
                QP::QS::rxPriv_.var.ppf.data;
            break;
        default: // unsupported size
            Q_ERROR_INCRIT(900);
            break;
    }
    QS_CRIT_EXIT();

    // get ready for the next poke
    QP::QS::rxPriv_.var.ppf.data = 0U;
    QP::QS::rxPriv_.var.ppf.idx  = 0U;
    QP::QS::rxPriv_.var.ppf.offs +=
        static_cast<std::uint16_t>(QP::QS::rxPriv_.var.ppf.size);
}
//............................................................................
#ifdef Q_UTEST
bool rxParseQUTest_(std::uint8_t const b) noexcept {
    bool handled = true; // assume that the byte will be handled
    switch (QP::QS::rxPriv_.state) {
        case WAIT4_TEST_SETUP_FRAME: {
            // keep ignoring the data until a frame is collected
            break;
        }
        case WAIT4_TEST_TEARDOWN_FRAME: {
            // keep ignoring the data until a frame is collected
            break;
        }
        case WAIT4_TEST_CONTINUE_FRAME: {
            // keep ignoring the data until a frame is collected
            break;
        }
        case WAIT4_TEST_PROBE_DATA: {
            QP::QS::rxPriv_.var.tp.data |=
               (static_cast<std::uint32_t>(b) << QP::QS::rxPriv_.var.tp.idx);
            QP::QS::rxPriv_.var.tp.idx += 8U;
            if (QP::QS::rxPriv_.var.tp.idx == (8U * sizeof(uint32_t))) {
                QP::QS::rxPriv_.var.tp.addr = 0U;
                QP::QS::rxPriv_.var.tp.idx  = 0U;
                tran_(WAIT4_TEST_PROBE_ADDR);
            }
            break;
        }
        case WAIT4_TEST_PROBE_ADDR: {
            QP::QS::rxPriv_.var.tp.addr |=
                (static_cast<QP::QSFun>(b) << QP::QS::rxPriv_.var.tp.idx);
            QP::QS::rxPriv_.var.tp.idx += 8U;
            if (QP::QS::rxPriv_.var.tp.idx == (8U * QS_FUN_PTR_SIZE)) {
                tran_(WAIT4_TEST_PROBE_FRAME);
            }
            break;
        }
        case WAIT4_TEST_PROBE_FRAME: {
            // keep ignoring the data until a frame is collected
            break;
        }
        default:
            handled = false;
            break;
    }
    return handled;
}
#endif // Q_UTEST

//----------------------------------------------------------------------------
void rxHandleGoodFrame_(std::uint8_t const state) {
    switch (state) {
        case WAIT4_INFO_FRAME: {
            rxHandleGoodInfo_();
            break;
        }
        case WAIT4_RESET_FRAME: {
            // no need to report Ack or Done, because Target resets
            QP::QS::onReset(); // reset the Target
            break;
        }
        case WAIT4_CMD_PARAMS: // intentionally fall-through
        case WAIT4_CMD_FRAME: {
            rxHandleGoodCmd_();
            break;
        }
        case WAIT4_TICK_FRAME: { // generate clock tick(s)
            rxHandleGoodTick_();
            break;
        }
        case WAIT4_PPF_FRAME: { // peek/poke/fill
            rxHandleGoodPPF_();
            break;
        }
        case WAIT4_PPF_DATA: { // incorrect peek/poke/fill data
            // received less than expected poke/fill data
            rxReportError_(static_cast<std::uint8_t>(
                QP::QS::rxPriv_.var.ppf.recId));
            break;
        }
        case WAIT4_FILTER_FRAME: { // global/local QS filters
            rxHandleGoodFilter_();
            break;
        }
        case WAIT4_OBJ_FRAME: { // current object
            rxHandleGoodObj_();
            break;
        }
        case WAIT4_QUERY_FRAME: { // query object
            queryCurrObj_(static_cast<QP::QS_ObjKind>(
                QP::QS::rxPriv_.var.obj.kind));
            break;
        }
        case WAIT4_EVT_FRAME: { // event dispatch/post/publish
            rxHandleGoodEvt_();
            break;
        }
        case WAIT4_EVT_PAR: { // frame ended before all event parameters
            rxReportError_(static_cast<std::uint8_t>(QP::QS_RX_EVENT));
#if (QF_MAX_EPOOL > 0U)
            QP::QF::gc(QP::QS::rxPriv_.var.evt.e); // don't leak the evt
#endif
            break;
        }

#ifdef Q_UTEST
        case WAIT4_TEST_SETUP_FRAME: {
            rxHandleGoodTestSetup_();
            break;
        }
        case WAIT4_TEST_TEARDOWN_FRAME: {
            rxReportAck_(QP::QS_RX_TEST_TEARDOWN);
            QP::QS::onTestTeardown(); // application-specific test teardown
            // no need to report Done
            break;
        }
        case WAIT4_TEST_CONTINUE_FRAME: {
            rxReportAck_(QP::QS_RX_TEST_CONTINUE);
            QP::QS::tstPriv_.inTestLoop = false; // exit the QUTest loop
            // no need to report Done
            break;
        }
        case WAIT4_TEST_PROBE_FRAME: {
            rxHandleGoodTestProbe_();
            break;
        }
#endif // Q_UTEST

        case ERROR_STATE: {
            // keep ignoring all bytes until new frame
            break;
        }
        default:
            rxReportError_(0x47U);
            break;
    }
}
//............................................................................
void rxHandleGoodInfo_() {
    // no need to report Ack or Done
    QS_CRIT_STAT
    QS_CRIT_ENTRY();
    // generate target info trace record
    QP::QS::target_info_pre_(QP::QS::QSResetAction::TARGET_NO_RESET);
    QS_CRIT_EXIT();
}
//............................................................................
void rxHandleGoodTick_() {
    rxReportAck_(QP::QS_RX_TICK);
#if (QF_MAX_TICK_RATE > 0U)
    if (QP::QS::rxPriv_.var.tick.rate < QF_MAX_TICK_RATE) { // in range?
#ifdef Q_UTEST
        QP::QTimeEvt::tick1_(
            static_cast<std::uint_fast8_t>(QP::QS::rxPriv_.var.tick.rate),
            &QP::QS::rxPriv_);
        QP::QS::processTestEvts_(); // process all events produced
#else
        QP::QTimeEvt::tick(
            static_cast<std::uint_fast8_t>(QP::QS::rxPriv_.var.tick.rate),
            &QP::QS::rxPriv_);
#endif // Q_UTEST
        rxReportDone_(QP::QS_RX_TICK);
    }
    else { // tick rate out of range
        rxReportError_(static_cast<std::uint8_t>(QP::QS_RX_TICK));
    }
#else
    rxReportError_(static_cast<std::uint8_t>(QP::QS_RX_TICK));
#endif // (QF_MAX_TICK_RATE > 0U)
}
//............................................................................
void rxHandleGoodCmd_() {
    rxReportAck_(QP::QS_RX_COMMAND);
    QP::QS::onCommand(QP::QS::rxPriv_.var.cmd.cmdId,
        QP::QS::rxPriv_.var.cmd.param[0],
        QP::QS::rxPriv_.var.cmd.param[1],
        QP::QS::rxPriv_.var.cmd.param[2]);
#ifdef Q_UTEST
    QP::QS::processTestEvts_(); // process all events produced
#endif // Q_UTEST
    rxReportDone_(QP::QS_RX_COMMAND);
}
//............................................................................
void rxHandleGoodPPF_() {
    if (QP::QS::rxPriv_.var.ppf.recId == QP::QS_RX_PEEK) { // PEEK?
        // no need to report Ack or Done
        QS_CRIT_STAT
        QS_CRIT_ENTRY();
        // generate the QS_PEEK_DATA pre-formatted QS trace record
        QP::QS::beginRec_(static_cast<std::uint_fast8_t>(QP::QS_PEEK_DATA));
            std::uint8_t const *ptr = reinterpret_cast<std::uint8_t const *>(
                QP::QS::rxPriv_.currObj[QP::QS_OBJ_AP]);
            ptr = &ptr[QP::QS::rxPriv_.var.ppf.offs]; // shift by the offset
            QS_TIME_PRE(); // timestamp
            QS_U16_PRE(QP::QS::rxPriv_.var.ppf.offs); // data offset
            QS_U8_PRE(QP::QS::rxPriv_.var.ppf.size);  // data size
            QS_U8_PRE(QP::QS::rxPriv_.var.ppf.num);   // # data items
            for (std::uint_fast8_t i = 0U;
                 i < QP::QS::rxPriv_.var.ppf.num;
                 ++i)
            {
                switch (QP::QS::rxPriv_.var.ppf.size) {
                    case 1: // 1-byte (uint8_t) element
                        QS_U8_PRE(ptr[i]);
                        break;
                    case 2: // 2-byte (uint16_t) element
                        QS_U16_PRE(
                            reinterpret_cast<std::uint16_t const *>(ptr)[i]);
                        break;
                    case 4: // 4-byte (uint32_t) element
                        QS_U32_PRE(
                            reinterpret_cast<std::uint32_t const *>(ptr)[i]);
                        break;
                    default: // unsupported size
                        // intentionally empty
                        break;
                }
            }
        QP::QS::endRec_();
        QS_CRIT_EXIT();

        QS_REC_DONE(); // invoke user callback (if defined)
    }
    else if (QP::QS::rxPriv_.var.ppf.recId == QP::QS_RX_FILL) { // FILL?
        rxReportAck_(QP::QS_RX_FILL);
        std::uint8_t *ptr = static_cast<std::uint8_t*>(
            QP::QS::rxPriv_.currObj[QP::QS_OBJ_AP]);
        ptr = &ptr[QP::QS::rxPriv_.var.ppf.offs];
        for (std::uint_fast8_t i = 0U;
             i < QP::QS::rxPriv_.var.ppf.num;
             ++i)
        {
            switch (QP::QS::rxPriv_.var.ppf.size) {
            case 1: // 1-byte (uint8_t) element
                ptr[i] = static_cast<std::uint8_t>(
                    QP::QS::rxPriv_.var.ppf.data);
                break;
            case 2: // 2-byte (uint16_t) element
                reinterpret_cast<std::uint16_t *>(ptr)[i] =
                    static_cast<std::uint16_t>(
                        QP::QS::rxPriv_.var.ppf.data);
                break;
            case 4: // 4-byte (uint32_t) element
                reinterpret_cast<std::uint32_t *>(ptr)[i] =
                    QP::QS::rxPriv_.var.ppf.data;
                break;
            default: // unsupported size
                // intentionally empty
                break;
            }
        }
    }
    else if (QP::QS::rxPriv_.var.ppf.recId == QP::QS_RX_POKE) { // POKE?
        rxPoke_(); // poke the last element (frame verified)
        rxReportAck_(QP::QS_RX_POKE);
        // no need to report done
    }
    else { // wrong command
        rxReportError_(static_cast<std::uint8_t>(
            QP::QS::rxPriv_.var.ppf.recId));
    }
}
//............................................................................
void rxHandleGoodFilter_() {
    rxReportAck_(QP::QS::rxPriv_.var.flt.recId);

    // apply the received filters
    if (QP::QS::rxPriv_.var.flt.recId == QP::QS_RX_GLB_FILTER) { // global?
        for (std::uint_fast8_t i = 0U; i < QP::QS::filt_.glb.size(); ++i) {
            // index into flt.data[]
            std::uint_fast8_t const j = static_cast<std::uint_fast8_t>(i<<2U);
            QP::QS::filt_.glb[i] = (static_cast<std::uint32_t>(
                QP::QS::rxPriv_.var.flt.data[j])
                | (static_cast<std::uint32_t>(
                    QP::QS::rxPriv_.var.flt.data[j + 1U]) << 8U)
                | (static_cast<std::uint32_t>(
                    QP::QS::rxPriv_.var.flt.data[j + 2U]) << 16U)
                | (static_cast<std::uint32_t>(
                    QP::QS::rxPriv_.var.flt.data[j + 3U]) << 24U));
        }
        // ensure that the following records are always on
        QP::QS::filt_.glb[0] |= 0x00000001U;
        QP::QS::filt_.glb[1] |= 0xFC000000U;
        QP::QS::filt_.glb[2] |= 0x0000007FU;

        // ensure that the last 3 records (0x7D, 0x7E, 0x7F) are always off
        QP::QS::filt_.glb[3] &= 0x1FFFFFFFU;
    }
    else if (QP::QS::rxPriv_.var.flt.recId == QP::QS_RX_LOC_FILTER) {// local?
        for (std::uint_fast8_t i = 0U; i < QP::QS::filt_.loc.size(); ++i) {
            // index into flt.data[]
            std::uint_fast8_t const j = static_cast<std::uint_fast8_t>(i<<2U);
            QP::QS::filt_.loc[i] =
                (static_cast<std::uint32_t>(
                    QP::QS::rxPriv_.var.flt.data[j])
                | (static_cast<std::uint32_t>(
                    QP::QS::rxPriv_.var.flt.data[j + 1U]) << 8U)
                | (static_cast<std::uint32_t>(
                    QP::QS::rxPriv_.var.flt.data[j + 2U]) << 16U)
                | (static_cast<std::uint32_t>(
                    QP::QS::rxPriv_.var.flt.data[j + 3U]) << 24U));
        }
        // ensure that QS_ID==0 is always on
        QP::QS::filt_.loc[0] |= 0x00000001U;
    }
    else { // unrecognized filter type
        rxReportError_(static_cast<std::uint8_t>(
            QP::QS::rxPriv_.var.flt.recId));
    }
    // no need to report Done
}
//............................................................................
void rxHandleGoodObj_() {
    rxReportAck_(QP::QS::rxPriv_.var.obj.recId);
    std::uint8_t const obj_kind = QP::QS::rxPriv_.var.obj.kind;
    if (QP::QS::rxPriv_.var.obj.recId == QP::QS_RX_CURR_OBJ) {
        if (QP::QS::rxPriv_.var.obj.addr < 0xFFU) { // only ID?
            if (!QP::QS::setCurrId(obj_kind,
                    static_cast<std::uint8_t>(QP::QS::rxPriv_.var.obj.addr)))
            {
                rxReportError_(static_cast<std::uint8_t>(
                    QP::QS_RX_CURR_OBJ));
            }
        }
        else { // obj address provided
            void * const obj = reinterpret_cast<void *>(
                QP::QS::rxPriv_.var.obj.addr);
            if (!QP::QS::setCurrObj(obj_kind, obj)) { // failure?
                rxReportError_(static_cast<std::uint8_t>(
                    QP::QS_RX_CURR_OBJ));
            }
        }
    }
    else if (QP::QS::rxPriv_.var.obj.recId == QP::QS_RX_AO_FILTER) {
        void const * const obj = reinterpret_cast<void *>(
            QP::QS::rxPriv_.var.obj.addr);
        if (obj != nullptr) { // object address provided?
            // in case of AO, the local filter is its prio.
            std::int_fast16_t const prio = static_cast<std::int_fast16_t>(
                reinterpret_cast<QP::QActive const *>(obj)->getPrio());
            // obj.kind == 0 means set the filter, != remove the filter
            QP::QS::locFilter_((QP::QS::rxPriv_.var.obj.kind == 0U)
                               ? prio : -prio);
        }
        else { // no object address
            rxReportError_(static_cast<std::uint8_t>(QP::QS_RX_AO_FILTER));
        }
    }
    else { // incorrect filter command
        rxReportError_(static_cast<std::uint8_t>(
            QP::QS::rxPriv_.var.obj.recId));
    }
}
//............................................................................
void rxHandleGoodEvt_() {
    // NOTE: Ack was already reported in the WAIT4_EVT_LEN state
#ifdef Q_UTEST
    QP::QS::onTestEvt(QP::QS::rxPriv_.var.evt.e); // "massage" the evt
#endif // Q_UTEST
    std::uint8_t stat = 0U; // status, 0 == success,no-recycle

    if (QP::QS::rxPriv_.var.evt.prio == 0U) { // publish
        QP::QActive::publish_(QP::QS::rxPriv_.var.evt.e,
                              &QP::QS::rxPriv_, 0U);
    }
    else if (QP::QS::rxPriv_.var.evt.prio <= QF_MAX_ACTIVE) {
        QP::QActive * const ao =
            QP::QActive_registry_[QP::QS::rxPriv_.var.evt.prio];
        if (ao == nullptr) { // no AO registered at this prio?
            stat = 0x81U;  // failure status, recycle needed
        }
        else if (!ao->postx_(QP::QS::rxPriv_.var.evt.e,
                   0U, // margin
                   &QP::QS::rxPriv_))
        {
            stat = 0x80U; // failure status, no recycle
        }
        else {
            // posted successfully
        }
    }
    else if (QP::QS::rxPriv_.var.evt.prio == 255U) { // special prio
        // dispatch to the current SM object
        QP::QAsm * const sm =
            static_cast<QP::QAsm *>(QP::QS::rxPriv_.currObj[QP::QS_OBJ_SM]);
        if (sm != nullptr) { // current SM object provided?
            // increment the ref-ctr to simulate the situation
            // when the event is just retrieved from a queue.
            // This is expected for the following QF_gc() call.
            QS_CRIT_STAT
            QS_CRIT_ENTRY(); // QEvt_refCtr_inc_() must be called in crit.
            QP::QEvt_refCtr_inc_(QP::QS::rxPriv_.var.evt.e);
            QS_CRIT_EXIT();

            // the SM must be constructed (the constructor sets the state)
            if (sm->state() != nullptr) {
                sm->dispatch(QP::QS::rxPriv_.var.evt.e, 0U);
                stat = 0x01U; // success status, recycle needed
            }
            else { // the current SM is not constructed
                stat = 0x81U;  // failure status, recycle needed
            }
        }
        else {
            stat = 0x81U;  // failure status, recycle needed
        }
    }
    else if (QP::QS::rxPriv_.var.evt.prio == 254U) { // special prio
        QP::QAsm * const sm =
            static_cast<QP::QAsm *>(QP::QS::rxPriv_.currObj[QP::QS_OBJ_SM]);
        if (sm != nullptr) { // current SM object provided?
            // increment the ref-ctr to simulate the situation
            // when the event is just retrieved from a queue.
            // This is expected for the following QF_gc() call.
            QS_CRIT_STAT
            QS_CRIT_ENTRY(); // QEvt_refCtr_inc_() must be called in crit.
            QP::QEvt_refCtr_inc_(QP::QS::rxPriv_.var.evt.e);
            QS_CRIT_EXIT();

            // the SM must be constructed (the constructor sets the state)
            if (sm->state() != nullptr) {
                sm->init(QP::QS::rxPriv_.var.evt.e, 0U);
                stat = 0x01U; // success status, recycle needed
            }
            else { // the current SM is not constructed
                stat = 0x81U;  // failure status, recycle needed
            }
        }
        else {
            stat = 0x81U;  // failure status, recycle needed
        }
    }
    else if (QP::QS::rxPriv_.var.evt.prio == 253U) { // special prio
        QP::QActive * const ao = static_cast<QP::QActive *>(
            QP::QS::rxPriv_.currObj[QP::QS_OBJ_AO]);
        if (ao != nullptr) { // current AO object provided?
            if (!ao->postx_(
                    QP::QS::rxPriv_.var.evt.e,
                    0U, // margin
                    &QP::QS::rxPriv_))
            {
                // failed QACTIVE_POST() recycles the event
                stat = 0x80U; // failure status, no recycle
            }
        }
        else {
            stat = 0x81U;  // failure status, recycle needed
        }
    }
    else {
        stat = 0x81U;  // failure status, recycle needed
    }

#if (QF_MAX_EPOOL > 0U)
    if ((stat & 0x01U) != 0U) { // recycle needed?
        QP::QF::gc(QP::QS::rxPriv_.var.evt.e);
    }
#endif
    if ((stat & 0x80U) != 0U) { // failure?
        rxReportError_(static_cast<std::uint8_t>(QP::QS_RX_EVENT));
    }
    else {
#ifdef Q_UTEST
        QP::QS::processTestEvts_(); // process all events produced
#endif // Q_UTEST
        rxReportDone_(QP::QS_RX_EVENT);
    }
}
//............................................................................
#ifdef Q_UTEST
void rxHandleGoodTestSetup_() {
    rxReportAck_(QP::QS_RX_TEST_SETUP);
    QS_CRIT_STAT
    QS_CRIT_ENTRY();
    QP::QS::tstPriv_.tpNum    = 0U; // clear the Test-Probes
    QP::QS::tstPriv_.testTime = 0U; // clear the time tick
    QS_CRIT_EXIT();
    // don't clear current objects
    QP::QS::onTestSetup(); // application-specific test setup
    // no need to report Done (simple command)
}
//............................................................................
void rxHandleGoodTestProbe_() {
    rxReportAck_(QP::QS_RX_TEST_PROBE);
    QS_CRIT_STAT
    QS_CRIT_ENTRY();
    Q_ASSERT_INCRIT(815, QP::QS::tstPriv_.tpNum <
        QP::QS::tstPriv_.tpBuf.size());
    QP::QS::tstPriv_.tpBuf[QP::QS::tstPriv_.tpNum] = QP::QS::rxPriv_.var.tp;
    ++QP::QS::tstPriv_.tpNum;
    QS_CRIT_EXIT();
    // no need to report Done
}
#endif

//----------------------------------------------------------------------------
void rxHandleBadFrame_(std::uint8_t const state) noexcept {
    rxReportError_(0x50U); // error for all bad frames

    switch (state) {
        case WAIT4_EVT_PAR: // event allocated, parameters incomplete
            // intentionally fall through
        case WAIT4_EVT_FRAME: {
            QS_CRIT_STAT
            QS_CRIT_ENTRY();
            Q_ASSERT_INCRIT(910, QP::QS::rxPriv_.var.evt.e != nullptr);
            QS_CRIT_EXIT();
#if (QF_MAX_EPOOL > 0U)
            QP::QF::gc(QP::QS::rxPriv_.var.evt.e); // don't leak allocated evt
#endif
            break;
        }
        default: {
            // intentionally empty
            break;
        }
    }
}

//----------------------------------------------------------------------------
void queryCurrObj_(QP::QS_ObjKind const obj_kind) noexcept {
    // automatic data object to collect the query information
    // cleared before querying the specified object kind
    QueryData data = {
        nullptr,
        nullptr,
        nullptr,
        0U,
        0U,
        0U,
        0U,
        0U
    };
    bool error = true; // assume error

    // NOTE: the following code needs to run *outside* critical section
    switch (obj_kind) {
        case QP::QS_OBJ_SM: // State Machine query
            data.obj = QP::QS::rxPriv_.currObj[QP::QS_OBJ_SM];
            if (data.obj != nullptr) { // current SM-obj provided?
                // the SM must be constructed (the constructor sets the state)
                if (reinterpret_cast<QP::QAsm const *>(data.obj)->state()
                    != nullptr)
                {
                    // virtual call to get the current state
                    data.fun = reinterpret_cast<QP::QAsm const *>(data.obj)
                               ->getStateHandler();
                    error = false; // no error
                }
            }
            break;

        case QP::QS_OBJ_AO: // Active Object query
            error = queryCurrAO_(&data);
            break;

        case QP::QS_OBJ_MP: // Memory Pool query
            data.obj = QP::QS::rxPriv_.currObj[QP::QS_OBJ_MP];
            if (data.obj != nullptr) { // current MP-obj provided?
                data.val2 = reinterpret_cast<QP::QMPool const *>(data.obj)
                    ->getFree();
                data.val1 = reinterpret_cast<QP::QMPool const *>(data.obj)
                    ->getUse();
                data.val3 = reinterpret_cast<QP::QMPool const *>(data.obj)
                    ->getMin();
                data.val4 = reinterpret_cast<QP::QMPool const *>(data.obj)
                    ->getBlockSize();
                error = false; // no error
            }
            break;

        case QP::QS_OBJ_EQ: // Event Queue query
            data.obj = QP::QS::rxPriv_.currObj[QP::QS_OBJ_EQ];
            if (data.obj != nullptr) { // current EQ-obj provided?
                data.val1 = reinterpret_cast<QP::QEQueue const *>(data.obj)
                    ->getUse();
                data.val2 = reinterpret_cast<QP::QEQueue const *>(data.obj)
                    ->getFree();
                data.val3 = reinterpret_cast<QP::QEQueue const *>(data.obj)
                    ->getMin();
                error = false; // no error
            }
            break;

#if (QF_MAX_TICK_RATE > 0U)
        case QP::QS_OBJ_TE: // Time Event query
            data.obj = QP::QS::rxPriv_.currObj[QP::QS_OBJ_TE];
            if (data.obj != nullptr) { // current TE-obj provided?
                data.ptr  = reinterpret_cast<QP::QTimeEvt const *>(data.obj)
                    ->getAct();
                data.val1 = reinterpret_cast<QP::QTimeEvt const *>(data.obj)
                    ->getCtr();
                data.val2 = reinterpret_cast<QP::QTimeEvt const *>(data.obj)
                    ->getInterval();
                data.val3 = reinterpret_cast<QP::QTimeEvt const *>(data.obj)
                    ->sig;
                // tick rate (low nibble) | flags (high nibble)
                data.val4 = static_cast<std::uint32_t>(
                    reinterpret_cast<QP::QTimeEvt const *>(data.obj)
                        ->getTickRate())
                    | (static_cast<std::uint32_t>(
                        reinterpret_cast<QP::QTimeEvt const *>(data.obj)
                            ->getFlags()) & 0xF0U);
                error = false; // no error
            }
            break;
#endif

#if (QF_MAX_EPOOL > 0U)
        case QP::QS_OBJ_EP: // Event Pool query
            error = queryCurrEP_(&data);
            break;
#endif
        case QP::QS_OBJ_AP:    // Application object query
            // intentionally fall through
        case QP::QS_OBJ_SM_AO: // State-Machine / Active Object query
            // intentionally fall through
        default:
            // do nothing
            break;
    }

    if (!error) {
        queryCurrObjOut_(obj_kind, &data);
    }
    else {
        rxReportError_(static_cast<std::uint8_t>(QP::QS_RX_QUERY_CURR));
    }
}
//............................................................................
void queryCurrObjOut_(QP::QS_ObjKind const obj_kind,
    QueryData const * const data)
{
    QS_CRIT_STAT
    QS_CRIT_ENTRY();
    QP::QS::beginRec_(static_cast<std::uint8_t>(QP::QS_QUERY_DATA));
    QS_TIME_PRE();       // timestamp
    QS_U8_PRE(obj_kind); // object kind
    switch (obj_kind) {
        case QP::QS_OBJ_SM:
            QS_OBJ_PRE(data->obj);  // state machine object
            QS_FUN_PRE(data->fun);  // current state
            break;
        case QP::QS_OBJ_AO:
            QS_U8_PRE(data->id);    // AO's prio.
            QS_U16_PRE(data->val1); // AO's queue use
            QS_U16_PRE(data->val2); // AO's queue free
            QS_U16_PRE(data->val3); // AO's queue min
            break;
        case QP::QS_OBJ_MP:
            QS_OBJ_PRE(data->obj);  // memory pool object
            QS_U16_PRE(data->val1); // pool use
            QS_U16_PRE(data->val2); // pool free
            QS_U16_PRE(data->val3); // pool min
            QS_U16_PRE(data->val4); // pool block size
            break;
        case QP::QS_OBJ_EQ:
            QS_OBJ_PRE(data->obj);  // event queue object
            QS_U16_PRE(data->val1); // queue use
            QS_U16_PRE(data->val2); // queue free
            QS_U16_PRE(data->val3); // queue min
            break;
        case QP::QS_OBJ_TE:
            QS_OBJ_PRE(data->obj);  // time event object
            QS_OBJ_PRE(data->ptr);  // associated AO
            QS_TEC_PRE(data->val1); // current counter
            QS_TEC_PRE(data->val2); // interval
            QS_SIG_PRE(data->val3); // signal
            QS_U8_PRE (data->val4); // tick rate | flags
            break;
        case QP::QS_OBJ_EP:
            QS_U8_PRE(data->id);    // event pool number
            QS_U16_PRE(data->val1); // pool use
            QS_U16_PRE(data->val2); // pool free
            QS_U16_PRE(data->val3); // pool min
            QS_U16_PRE(data->val4); // pool block size
            break;
        case QP::QS_OBJ_AP:    // intentionally fall through
        case QP::QS_OBJ_SM_AO: // intentionally fall through
        default:               // intentionally empty
            break;
    }
    QP::QS::endRec_();
    QS_CRIT_EXIT();
    QS_REC_DONE(); // user callback (if defined)
}
//............................................................................
bool queryCurrAO_(QueryData * const data) {
    data->obj = QP::QS::rxPriv_.currObj[QP::QS_OBJ_AO];
    if (data->obj != nullptr) { // is current-obj provided
        data->id = reinterpret_cast<QP::QActive const *>(data->obj)
            ->getPrio();
    }
    else { // current-obj not provided
        data->id = QP::QS::rxPriv_.currId[0]; // current-id for AO
    }
    // NOTE: id might be still 0, which is special case to query
    // *all* AO's event queue in the system
    data->val1 = QP::QActive::getQueueUse(data->id);
    if (data->id != 0U) { // not the special case
        data->val2 = QP::QActive::getQueueFree(data->id);
        data->val3 = QP::QActive::getQueueMin(data->id);
    }
    return false; // no error
}
//............................................................................
#if (QF_MAX_EPOOL > 0U)
bool queryCurrEP_(QueryData * const data) {
    // query data for Event Pool
    data->id = QP::QS::rxPriv_.currId[1];
    if ((0U < data->id) && (data->id <= QF_MAX_EPOOL)) { // id in range?
        data->val1 = QP::QF::getPoolUse(data->id);
        data->val2 = QP::QF::getPoolFree(data->id);
        data->val3 = QP::QF::getPoolMin(data->id);
        data->val4 = QF_EPOOL_EVENT_SIZE_(
            QP::QF::priv_.ePool_[data->id - 1U]);
    }
    else { // special case of id==0
        // query *all* Event Pools in the system
        data->val1 = QP::QF::getPoolUse(0U);
        data->val4 = QP::QF::poolGetMaxBlockSize();
    }
    return false; // no error
}
#endif // (QF_MAX_EPOOL > 0U)

//----------------------------------------------------------------------------
void rxReportAck_(QP::QS_RxRecords const recId) noexcept {
    QS_CRIT_STAT
    QS_CRIT_ENTRY();
    QP::QS::beginRec_(static_cast<std::uint_fast8_t>(QP::QS_RX_STATUS));
        QS_U8_PRE(recId); // record ID
    QP::QS::endRec_();
    QS_CRIT_EXIT();
    QS_REC_DONE(); // user callback (if defined)
}
//............................................................................
void rxReportError_(std::uint8_t const code) noexcept {
    QS_CRIT_STAT
    QS_CRIT_ENTRY();
    QP::QS::beginRec_(static_cast<std::uint_fast8_t>(QP::QS_RX_STATUS));
        QS_U8_PRE(0x80U | code); // error code
    QP::QS::endRec_();
    QS_CRIT_EXIT();
    QS_REC_DONE(); // user callback (if defined)
}
//............................................................................
void rxReportDone_(QP::QS_RxRecords const recId) noexcept {
    QS_CRIT_STAT
    QS_CRIT_ENTRY();
    QP::QS::beginRec_(static_cast<std::uint_fast8_t>(QP::QS_TARGET_DONE));
        QS_TIME_PRE();    // timestamp
        QS_U8_PRE(recId); // record ID
    QP::QS::endRec_();
    QS_CRIT_EXIT();
    QS_REC_DONE(); // user callback (if defined)
}

} // unnamed namespace

//! @endcond
