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
#include "qs_port.hpp"      // QS port
#include "qs_pkg.hpp"       // QS package-scope internal interface
#include "qsafe.h"          // QP Functional Safety (FuSa) Subsystem
#include "qstamp.hpp"       // QP time-stamp

// unnamed namespace for local definitions with internal linkage
namespace {
Q_DEFINE_THIS_MODULE("qs")
} // unnamed namespace

//============================================================================

namespace QP {

//............................................................................
void QS::initBuf(
    std::uint8_t * const sto,
    std::uint_fast32_t const stoSize) noexcept
{
    QS_CRIT_STAT
    QS_CRIT_ENTRY();
    // the QS-TX buffer must be provided (and not be too small)
    Q_REQUIRE_INCRIT(100, (sto != nullptr) && (stoSize > 8U));
#if (QS_CTR_SIZE < 4U)
    // the size of the QS-TX buffer must fit in QSCtr
    Q_REQUIRE_INCRIT(101, stoSize <= static_cast<std::uint_fast32_t>(
            static_cast<QSCtr>(~static_cast<QSCtr>(0U))));
#endif
    QS_CRIT_EXIT();

    priv_.buf      = sto;
    priv_.end      = static_cast<QSCtr>(stoSize);

    glbFilter_(-QS_GRP_ALL); // all global filters OFF
    locFilter_(QS_IDS_ALL);  // all local filters ON

    QS_CRIT_ENTRY();

    // produce an empty record to "flush" the QS trace buffer
    beginRec_(static_cast<std::uint_fast8_t>(QS_EMPTY));
    endRec_();

    // produce the reset record to inform QSPY of a new session
    target_info_pre_(QSResetAction::TARGET_RESET);

    QS_CRIT_EXIT();

    // hold off flushing after successful initialization (see QS_INIT())
}

//............................................................................
std::uint16_t QS::getByte() noexcept {
    // NOTE: Must be called IN critical section.
    // Also requires system-level memory access (QF_MEM_SYS()).

    std::uint16_t ret = QS_EOD; // assume End-Of-Data
    if (priv_.used != 0U) {
        std::uint8_t const * const buf = priv_.buf; // put in a temporary
        QSCtr tail = priv_.tail; // put in a temporary (register)
        ret = static_cast<std::uint16_t>(buf[tail]); // set the byte to return
        ++tail; // advance the tail
        if (tail == priv_.end) { // tail wrap around?
            tail = 0U;
        }
        priv_.tail = tail; // update the tail
        priv_.used -= 1U;  // one less byte used
    }
    return ret; // return the byte or EOD
}

//............................................................................
std::uint8_t const * QS::getBlock(std::uint16_t * const pNbytes) noexcept {
    // NOTE: Must be called IN critical section.
    // Also requires system-level memory access (QF_MEM_SYS()).

    QSCtr const used = priv_.used; // put in a temporary (register)
    std::uint8_t const *buf = nullptr; // assume no bytes available right now

    if (used != 0U) { // any bytes used in the ring buffer?
        QSCtr tail      = priv_.tail; // put in a temporary (register)
        QSCtr const end = priv_.end;  // put in a temporary (register)
        QSCtr n = static_cast<QSCtr>(end - tail);
        if (n > used) {
            n = used;
        }
        if (n > static_cast<QSCtr>(*pNbytes)) {
            n = static_cast<QSCtr>(*pNbytes);
        }
        *pNbytes = static_cast<std::uint16_t>(n); // n-bytes available
        buf = &priv_.buf[tail]; // the bytes are at the tail

        priv_.used = static_cast<QSCtr>(used - n);
        tail += n;
        if (tail == end) {
            tail = 0U;
        }
        priv_.tail = tail;
    }
    else { // no bytes available
        *pNbytes = 0U;      // no bytes available right now
    }
    return buf;
}

//............................................................................
// Free space in the QS-TX buffer required before sending the next block,
// in units of the block length:
// - While one block is being sent, the application produces r blocks of new
//   trace data, where r is the ratio of the data production rate to the data
//   output rate. The new data does not reach the block being sent when at
//   least r blocks were free at the start (regardless of the baud rate).
// - QS_BLOCKS_MIN_ is the biggest ratio r tolerated at any time.
// - QS_BLOCKS_NEW_ is the free space made when there is less than that. The
//   difference avoids dropping data (and damaging a record) at every block.
// The values are a compromise: bigger values tolerate higher bursts, but drop
// more data at once. They do not guarantee that no record is damaged.
#define QS_BLOCKS_MIN_ 4U
#define QS_BLOCKS_NEW_ 8U

void QS::dropOldest_(std::uint16_t const nBytes) noexcept {
    // The blocks obtained from QS::peekBlock() are sent directly from the
    // QS-TX buffer. When the buffer is full, the oldest data are right behind
    // the head, so new trace records would overwrite the very block that is
    // being sent. To avoid this, drop the oldest data *before* sending the
    // next block, when there is not enough free space. This is consistent
    // with the "last-is-best" QS policy.

    std::uint_fast32_t const end   = priv_.end; // put in a temporary
    std::uint_fast32_t const nfree = end - priv_.used; // free bytes

    // the block length for computing the free space, limited such that
    // at least half of the buffer always remains for the data
    std::uint_fast32_t len = nBytes;
    if (len > (end / (2U * QS_BLOCKS_NEW_))) {
        len = end / (2U * QS_BLOCKS_NEW_);
    }

    if (nfree < (QS_BLOCKS_MIN_ * len)) { // not enough free space?
        std::uint_fast32_t const drop = (QS_BLOCKS_NEW_ * len) - nfree;
        std::uint_fast32_t tail = priv_.tail + drop;
        if (tail >= end) { // tail wrap around?
            tail -= end;
        }
        priv_.used = static_cast<QSCtr>(priv_.used - drop);
        priv_.tail = static_cast<QSCtr>(tail);
    }
}

//............................................................................
std::uint8_t const * QS::peekBlock(
    std::uint16_t * const pNbytes) noexcept
{
    // NOTE: Must be called IN critical section.
    // Also requires system-level memory access (QF_MEM_SYS()).
    //
    // NOTE: as opposed to QS::getBlock(), the block stays allocated in the
    // QS-TX buffer until it is released by calling QS::releaseBlock().

    dropOldest_(*pNbytes); // make room when almost full

    QSCtr const used = priv_.used; // put in a temporary (register)
    QSCtr const tail = priv_.tail; // put in a temporary (register)
    // contiguous bytes until the end
    QSCtr n = static_cast<QSCtr>(priv_.end - tail);
    if (n > used) {
        n = used;
    }
    if (n > static_cast<QSCtr>(*pNbytes)) {
        n = static_cast<QSCtr>(*pNbytes);
    }
    *pNbytes = static_cast<std::uint16_t>(n); // n-bytes available

    return (n != 0U) ? &priv_.buf[tail] : nullptr;
}

//............................................................................
void QS::releaseBlock(
    std::uint8_t const * const block,
    std::uint16_t const nBytes) noexcept
{
    // NOTE: Must be called IN critical section.
    // Also requires system-level memory access (QF_MEM_SYS()).

    QSCtr const end   = priv_.end; // put in a temporary (register)
    QSCtr tail        = priv_.tail; // put in a temporary (register)
    // offset of the block
    std::ptrdiff_t const offs = block - priv_.buf;
    QSCtr const begin = static_cast<QSCtr>(offs); // begin of the block

    // the distance by which the tail has moved since QS::peekBlock(). This can
    // happen only when the QS-TX buffer has overrun in the meantime
    QSCtr const moved = (tail >= begin)
        ? static_cast<QSCtr>(tail - begin)
        : static_cast<QSCtr>((end - begin) + tail);

    // is (part of) the block still allocated?
    if (moved < static_cast<QSCtr>(nBytes)) {
        QSCtr const n = static_cast<QSCtr>(nBytes - moved);
        priv_.used = static_cast<QSCtr>(priv_.used - n);
        tail += n;
        if (tail == end) {
            tail = 0U;
        }
        priv_.tail = tail;
    }
}

QS::Filter QS::filt_;

//============================================================================
//! @cond INTERNAL

QS::Attr QS::priv_;

//............................................................................
bool QS::isFlagSet(std::uint8_t const n) {
    return (QS::priv_.flags & (1U << n)) != 0U;
}
//............................................................................
void QS::flagSet(std::uint8_t const n) {
    QS::priv_.flags |= (1U << n);
}
//............................................................................
bool QS::fltCheck_(std::uint_fast8_t const recIdx,
                   std::uint_fast32_t const recBit,
                   std::uint_fast8_t const qsId)
{
    // check the global filter (for the QS record ID) and
    // check the local filter (for the QS ID)
    // NOTE: QS IDs above 127 are outside the local filter (always off)
    return (((filt_.glb[recIdx] & recBit) == 0U) || (qsId > 0x7FU))
        ? false
        : ((filt_.loc[qsId >> 5U]
           & (static_cast<std::uint32_t>(1U) << (qsId & 0x1FU))) != 0U);
}
//............................................................................
bool QS::glbCheck_(std::uint_fast8_t const recIdx,
                   std::uint_fast32_t const recBit)
{
    // check the global filter (for the QS record ID)
    return (filt_.glb[recIdx] & recBit) != 0U;
}
//............................................................................
bool QS::locCheck_(std::uint_fast8_t const qsId) {
    // check the local filter (for the QS ID)
    // NOTE: QS IDs above 127 are outside the local filter (always off)
    return (qsId > 0x7FU)
        ? false
        : ((filt_.loc[qsId >> 5U]
           & (static_cast<std::uint32_t>(1U) << (qsId & 0x1FU))) != 0U);
}
//............................................................................
void QS::glbFilter_(std::int_fast16_t const filterSpec) noexcept {
    // NOTE: the order must match "QS record groups" in qs.hpp
    static constexpr std::uint32_t glb_grp_mask[16][4] = {
        { 0xFFFFFFFFU, 0xFFFFFFFFU, 0xFFFFFFFFU, 0xFFFFFFFFU }, // QS_GRP_ALL
        { 0x000003FEU, 0x03800000U, 0x00000000U, 0x00000000U }, // QS_GRP_SM
        { 0x0007FC00U, 0x00002000U, 0x00020000U, 0x00000000U }, // QS_GRP_AO
        { 0x00780000U, 0x00004000U, 0x00000000U, 0x00000000U }, // QS_GRP_EQ
        { 0x03000000U, 0x00008000U, 0x00000000U, 0x00000000U }, // QS_GRP_MP
        { 0x00000000U, 0x0000003FU, 0x00000000U, 0x00000000U }, // QS_GRP_TE
        { 0xFC800000U, 0x00001FC0U, 0x00000000U, 0x00000000U }, // QS_GRP_QF
        { 0x00000000U, 0x003F0000U, 0x00000000U, 0x00000000U }, // QS_GRP_SC
        { 0x00000000U, 0x00000000U, 0x00000780U, 0x00000000U }, // QS_GRP_SEM
        { 0x00000000U, 0x00000000U, 0x0001F800U, 0x00000000U }, // QS_GRP_MTX
        { 0x00000000U, 0x00000000U, 0x00000000U, 0x000001F0U }, // QS_GRP_U0
        { 0x00000000U, 0x00000000U, 0x00000000U, 0x00003E00U }, // QS_GRP_U1
        { 0x00000000U, 0x00000000U, 0x00000000U, 0x0007C000U }, // QS_GRP_U2
        { 0x00000000U, 0x00000000U, 0x00000000U, 0x00F80000U }, // QS_GRP_U3
        { 0x00000000U, 0x00000000U, 0x00000000U, 0x1F000000U }, // QS_GRP_U4
        { 0x00000000U, 0x00000000U, 0x00000000U, 0x1FFFFFF0U }  // QS_GRP_UA
    };
    bool const isRemove = (filterSpec < 0);
    std::uint_fast16_t const mag = isRemove
        ? static_cast<std::uint_fast16_t>(-filterSpec)
        : static_cast<std::uint_fast16_t>(filterSpec);
    std::uint8_t const filter = static_cast<std::uint8_t>(mag & 0xFFU);

    if ((filter & 0xF0U) == 0xF0U) { // is the filter a QS group of records?
        std::uint8_t const group = (filter & 0x0FU);
        // NOTE: group number is guaranteed to be < Q_DIM(glb_grp_mask)
        std::uint32_t const * const mask = glb_grp_mask[group];
        if (isRemove) {
            filt_.glb[0] &= static_cast<std::uint32_t>(~mask[0]);
            filt_.glb[1] &= static_cast<std::uint32_t>(~mask[1]);
            filt_.glb[2] &= static_cast<std::uint32_t>(~mask[2]);
            filt_.glb[3] &= static_cast<std::uint32_t>(~mask[3]);
        }
        else {
            filt_.glb[0] |= mask[0];
            filt_.glb[1] |= mask[1];
            filt_.glb[2] |= mask[2];
            filt_.glb[3] |= mask[3];
        }
    }
    else { // filter is an individual QS record
        std::uint8_t const rec = (filter & 0x7FU);
        QS_CRIT_STAT
        QS_CRIT_ENTRY();
        // QS rec number must be below 0x7D, so no need for escaping
        Q_ASSERT_INCRIT(120, mag < 0x7DU);
        QS_CRIT_EXIT();

        if (isRemove) {
            filt_.glb[rec >> 5U] &= static_cast<std::uint32_t>(
                ~(static_cast<std::uint32_t>(1U) << (rec & 0x1FU)));
        }
        else {
            filt_.glb[rec >> 5U] |=
                (static_cast<std::uint32_t>(1U) << (rec & 0x1FU));
        }
    }
    // ensure that the following records are always on
    filt_.glb[0] |= 0x00000001U;
    filt_.glb[1] |= 0xFC000000U;
    filt_.glb[2] |= 0x0000007FU;

    // ensure that the last 3 records (0x7D, 0x7E, 0x7F) are always off
    filt_.glb[3] &= 0x1FFFFFFFU;
}

//............................................................................
void QS::locFilter_(std::int_fast16_t const filterSpec) noexcept {
    // NOTE: the order must match "QS ID groups" in qs.hpp
    static constexpr std::uint32_t loc_grp_mask[5][4] = {
        { 0xFFFFFFFFU, 0xFFFFFFFFU, 0xFFFFFFFFU, 0xFFFFFFFFU }, // QS_IDS_ALL
        { 0xFFFFFFFEU, 0xFFFFFFFFU, 0x00000001U, 0x00000000U }, // QS_IDS_AO
        { 0x00000000U, 0x00000000U, 0x0000FFFEU, 0x00000000U }, // QS_IDS_EP
        { 0x00000000U, 0x00000000U, 0xFFFF0000U, 0x00000000U }, // QS_IDS_EQ
        { 0x00000000U, 0x00000000U, 0x00000000U, 0xFFFFFFFFU }  // QS_IDS_AP
    };
    bool const isRemove = (filterSpec < 0);
    std::uint_fast16_t const mag = isRemove
        ? static_cast<std::uint_fast16_t>(-filterSpec)
        : static_cast<std::uint_fast16_t>(filterSpec);
    std::uint8_t const filter = static_cast<std::uint8_t>(mag & 0xFFU);

    if ((filter & 0xF0U) == 0xF0U) { // is the filter a QS group of records?
        std::uint8_t const group = (filter & 0x0FU);

        QS_CRIT_STAT
        QS_CRIT_ENTRY();
        // group number must be in range
        Q_ASSERT_INCRIT(210, group < Q_DIM(loc_grp_mask));
        QS_CRIT_EXIT();

        std::uint32_t const * const mask = loc_grp_mask[group];
        if (isRemove) {
            filt_.loc[0] &= static_cast<std::uint32_t>(~mask[0]);
            filt_.loc[1] &= static_cast<std::uint32_t>(~mask[1]);
            filt_.loc[2] &= static_cast<std::uint32_t>(~mask[2]);
            filt_.loc[3] &= static_cast<std::uint32_t>(~mask[3]);
        }
        else {
            filt_.loc[0] |= mask[0];
            filt_.loc[1] |= mask[1];
            filt_.loc[2] |= mask[2];
            filt_.loc[3] |= mask[3];
        }
    }
    else { // filter is an individual QS ID
        std::uint8_t const qsId = (filter & 0x7FU);
        QS_CRIT_STAT
        QS_CRIT_ENTRY();
        // qsId must be in range (0..127)
        Q_ASSERT_INCRIT(220, mag <= 0x7FU);
        QS_CRIT_EXIT();

        if (isRemove) {
            filt_.loc[qsId >> 5U] &= static_cast<std::uint32_t>(
                ~(static_cast<std::uint32_t>(1U) << (qsId & 0x1FU)));
        }
        else {
            filt_.loc[qsId >> 5U] |=
                (static_cast<std::uint32_t>(1U) << (qsId & 0x1FU));
        }
    }
    // ensure that QS_ID==0 is always on
    filt_.loc[0] |= 0x00000001U;
}

//............................................................................
void QS::beginRec_(std::uint_fast8_t const rec) noexcept {
    std::uint8_t const b = static_cast<std::uint8_t>(priv_.seq + 1U);
    std::uint8_t chksum = 0U;             // reset the checksum
    std::uint8_t * const buf = priv_.buf; // put in a temporary (register)
    QSCtr head      = priv_.head;         // put in a temporary (register)
    QSCtr const end = priv_.end;          // put in a temporary (register)

    priv_.seq = b; // store the incremented sequence num
    priv_.used += 2U; // 2 bytes about to be added

    QS_INSERT_ESC_BYTE_(b)

    chksum += static_cast<std::uint8_t>(rec);
    QS_INSERT_BYTE_(static_cast<std::uint8_t>(rec)) // no need for escaping

    priv_.head   = head;   // save the head
    priv_.chksum = chksum; // save the checksum
}

//............................................................................
void QS::endRec_() noexcept {
    std::uint8_t * const buf = priv_.buf; // put in a temporary (register)
    QSCtr head      = priv_.head;
    QSCtr const end = priv_.end;
    std::uint8_t b  = priv_.chksum;
    b ^= 0xFFU; // invert the bits in the checksum

    priv_.used += 2U; // 2 bytes about to be added

    if ((b != QS_FRAME) && (b != QS_ESC)) {
        QS_INSERT_BYTE_(b)
    }
    else {
        QS_INSERT_BYTE_(QS_ESC)
        QS_INSERT_BYTE_(static_cast<std::uint8_t>(b ^ QS_ESC_XOR))
        priv_.used += 1U; // account for the ESC byte
    }

    QS_INSERT_BYTE_(QS_FRAME) // do not escape this QS_FRAME

    priv_.head = head; // save the head

    if (priv_.used > end) { // overrun over the old data?
        priv_.used = end;   // the whole buffer is used
        priv_.tail = head;  // shift the tail to the old data
    }
#ifdef QS_FLUSH_ALL
    onFlush();
#endif
}

//............................................................................
void QS::u8_raw_(std::uint8_t const d) noexcept {
    std::uint8_t chksum = priv_.chksum;   // put in a temporary (register)
    std::uint8_t * const buf = priv_.buf; // put in a temporary (register)
    QSCtr head      = priv_.head;         // put in a temporary (register)
    QSCtr const end = priv_.end;          // put in a temporary (register)

    priv_.used += 1U; // 1 byte about to be added
    QS_INSERT_ESC_BYTE_(d)

    priv_.head   = head;   // save the head
    priv_.chksum = chksum; // save the checksum
}

//............................................................................
void QS::u8u8_raw_(
    std::uint8_t const d1,
    std::uint8_t const d2) noexcept
{
    std::uint8_t chksum = priv_.chksum;   // put in a temporary (register)
    std::uint8_t * const buf = priv_.buf; // put in a temporary (register)
    QSCtr head               = priv_.head;// put in a temporary (register)
    QSCtr const end          = priv_.end; // put in a temporary (register)

    priv_.used += 2U; // 2 bytes about to be added
    QS_INSERT_ESC_BYTE_(d1)
    QS_INSERT_ESC_BYTE_(d2)

    priv_.head   = head;   // save the head
    priv_.chksum = chksum; // save the checksum
}

//............................................................................
void QS::u16_raw_(std::uint16_t const d) noexcept {
    std::uint8_t chksum = priv_.chksum;   // put in a temporary (register)
    std::uint8_t * const buf = priv_.buf; // put in a temporary (register)
    QSCtr head      = priv_.head;         // put in a temporary (register)
    QSCtr const end = priv_.end;          // put in a temporary (register)
    std::uint16_t x = d;

    priv_.used += 2U; // 2 bytes about to be added

    QS_INSERT_ESC_BYTE_(static_cast<std::uint8_t>(x))
    x >>= 8U;
    QS_INSERT_ESC_BYTE_(static_cast<std::uint8_t>(x))

    priv_.head   = head;   // save the head
    priv_.chksum = chksum; // save the checksum
}

//............................................................................
void QS::u32_raw_(std::uint32_t const d) noexcept {
    std::uint8_t chksum = priv_.chksum;   // put in a temporary (register)
    std::uint8_t * const buf = priv_.buf; // put in a temporary (register)
    QSCtr head      = priv_.head;         // put in a temporary (register)
    QSCtr const end = priv_.end;          // put in a temporary (register)
    std::uint32_t x = d;

    priv_.used += 4U; // 4 bytes about to be added
    for (std::uint_fast8_t i = 4U; i != 0U; --i) {
        QS_INSERT_ESC_BYTE_(static_cast<std::uint8_t>(x))
        x >>= 8U;
    }

    priv_.head   = head;   // save the head
    priv_.chksum = chksum; // save the checksum
}

//............................................................................
void QS::obj_raw_(void const * const obj) noexcept {
    // obtain the binary address of the given object
    std::uintptr_t addr = reinterpret_cast<std::uintptr_t>(obj);
    #if (QS_OBJ_PTR_SIZE == 2U)
        u16_raw_(addr); // 2-byte address
    #elif (QS_OBJ_PTR_SIZE == 4U)
        u32_raw_(addr); // 4-byte address
    #elif (QS_OBJ_PTR_SIZE == 8U)
        u64_raw_(addr); // 8-byte address
    #else
        #error "QS_OBJ_PTR_SIZE must be defined as 2U, 4U, or 8U"
    #endif
}

//............................................................................
void QS::str_raw_(char const * const str) noexcept {
    std::uint8_t chksum = priv_.chksum;   // put in a temporary (register)
    std::uint8_t * const buf = priv_.buf; // put in a temporary (register)
    QSCtr head      = priv_.head;         // put in a temporary (register)
    QSCtr const end = priv_.end;          // put in a temporary (register)
    QSCtr used      = priv_.used;         // put in a temporary (register)

    char const *s = str;
    while (*s != '\0') {
        chksum += static_cast<std::uint8_t>(*s); // update checksum
        QS_INSERT_BYTE_(static_cast<std::uint8_t>(*s)) // no escaping for ASCII
        ++s;
        ++used;
    }
    QS_INSERT_BYTE_(0U) // zero-terminate the string
    ++used;

    priv_.head   = head;   // save the head
    priv_.chksum = chksum; // save the checksum
    priv_.used   = used;   // save # of used buffer space
}

//............................................................................
void QS::u8_fmt_(
    std::uint8_t const format,
    std::uint8_t const d) noexcept
{
    std::uint8_t chksum = priv_.chksum;  // put in a temporary (register)
    std::uint8_t *const buf = priv_.buf; // put in a temporary (register)
    QSCtr head      = priv_.head;        // put in a temporary (register)
    QSCtr const end = priv_.end;         // put in a temporary (register)

    priv_.used += 2U; // 2 bytes about to be added

    // NOTE: No escaping needed while inserting the format byte because
    // the format has QS_I8_FMT or QS_U8_FMT (0x0/0x1) in the lower nibble,
    // which can never be equal to QS_FRAME (0x?E) or QS_ESC (0x?D).
    QS_INSERT_BYTE_(format) // no escaping
    chksum += static_cast<std::uint8_t>(format); // update checksum

    QS_INSERT_ESC_BYTE_(d)

    priv_.head   = head;   // save the head
    priv_.chksum = chksum; // save the checksum
}

//............................................................................
void QS::u16_fmt_(
    std::uint8_t const format,
    std::uint16_t const d) noexcept
{
    std::uint8_t chksum = priv_.chksum;   // put in a temporary (register)
    std::uint8_t * const buf = priv_.buf; // put in a temporary (register)
    QSCtr head      = priv_.head;         // put in a temporary (register)
    QSCtr const end = priv_.end;          // put in a temporary (register)
    std::uint8_t b  = static_cast<std::uint8_t>(d);

    priv_.used += 3U; // 3 bytes about to be added

    // NOTE: No escaping needed while inserting the format byte because
    // the format has QS_I16_FMT or QS_U16_FMT (0x2/0x3) in the lower nibble,
    // which can never be equal to QS_FRAME (0x?E) or QS_ESC (0x?D).
    QS_INSERT_BYTE_(format) // no escaping
    chksum += static_cast<std::uint8_t>(format); // update checksum

    QS_INSERT_ESC_BYTE_(b)
    b = static_cast<std::uint8_t>(d >> 8U);
    QS_INSERT_ESC_BYTE_(b)

    priv_.head   = head;   // save the head
    priv_.chksum = chksum; // save the checksum
}

//............................................................................
void QS::u32_fmt_(
    std::uint8_t const format,
    std::uint32_t const d) noexcept
{
    std::uint8_t chksum = priv_.chksum;   // put in a temporary (register)
    std::uint8_t * const buf = priv_.buf; // put in a temporary (register)
    QSCtr head      = priv_.head;         // put in a temporary (register)
    QSCtr const end = priv_.end;          // put in a temporary (register)
    std::uint32_t x = d;

    priv_.used += 5U; // 5 bytes about to be added

    // NOTE: No escaping needed while inserting the format byte because
    // the format has QS_I32_FMT, QS_U32_FMT, or QS_HEX_FMT (0x4/0x5/0xF)
    // in the lower nibble, which can never be equal to QS_FRAME (0x?E)
    // or QS_ESC (0x?D).
    QS_INSERT_BYTE_(format) // no escaping
    chksum += static_cast<std::uint8_t>(format); // update checksum

    // insert 4 bytes...
    for (std::uint_fast8_t i = 4U; i != 0U; --i) {
        QS_INSERT_ESC_BYTE_(static_cast<std::uint8_t>(x))
        x >>= 8U;
    }

    priv_.head   = head;   // save the head
    priv_.chksum = chksum; // save the checksum
}

//............................................................................
void QS::str_fmt_(char const * const str) noexcept {
    std::uint8_t chksum = priv_.chksum;
    std::uint8_t * const buf = priv_.buf; // put in a temporary (register)
    QSCtr head      = priv_.head;         // put in a temporary (register)
    QSCtr const end = priv_.end;          // put in a temporary (register)
    QSCtr used      = priv_.used;         // put in a temporary (register)

    used += 2U; // account for the format byte and the terminating-0

    // NOTE: No escaping needed while inserting the format byte because
    // the format has QS_STR_FMT (0x8) in the lower nibble,
    // which can never be equal to QS_FRAME (0x?E) or QS_ESC (0x?D).
    QS_INSERT_BYTE_(STR_FMT)
    chksum += static_cast<std::uint8_t>(STR_FMT);

    char const *s = str;
    while (*s != '\0') {
        QS_INSERT_BYTE_(static_cast<std::uint8_t>(*s)) // no escaping ASCII
        chksum += static_cast<std::uint8_t>(*s); // update checksum
        ++s;
        ++used;
    }
    QS_INSERT_BYTE_(0U) // zero-terminate the string

    priv_.head   = head;   // save the head
    priv_.chksum = chksum; // save the checksum
    priv_.used   = used;   // save # of used buffer space
}

//............................................................................
void QS::mem_fmt_(
    std::uint8_t const * blk,
    std::uint8_t const size) noexcept
{
    std::uint8_t chksum = priv_.chksum;   // put in a temporary (register)
    std::uint8_t * const buf = priv_.buf; // put in a temporary (register)
    QSCtr head      = priv_.head;         // put in a temporary (register)
    QSCtr const end = priv_.end;          // put in a temporary (register)
    std::uint8_t const *pb = blk;

    priv_.used += (static_cast<QSCtr>(size) + 2U); // size+2 bytes to be added

    // NOTE: No escaping needed while inserting the format byte because
    // the format has QS_MEM_FMT (0x9) in the lower nibble,
    // which can never be equal to QS_FRAME (0x?E) or QS_ESC (0x?D).
    QS_INSERT_BYTE_(MEM_FMT)
    chksum += static_cast<std::uint8_t>(MEM_FMT);

    QS_INSERT_ESC_BYTE_(size)
    // output the 'size' # bytes
    for (std::uint8_t len = size; len > 0U; --len) {
        QS_INSERT_ESC_BYTE_(*pb)
        ++pb;
    }

    priv_.head   = head;   // save the head
    priv_.chksum = chksum; // save the checksum
}

//............................................................................
void QS::sig_dict_pre_(
    QSignal const sig,
    void const * const obj,
    char const * const name) noexcept
{
    // associate signal number (enumeration) with the symbolic name
    // of that enumeration for a given state machine object
    QS_CRIT_STAT
    QS_CRIT_ENTRY();

    // generate QS_SIG_DICT pre-formatted QS record
    beginRec_(static_cast<std::uint_fast8_t>(QS_SIG_DICT));
        QS_SIG_PRE(sig);
        QS_OBJ_PRE(obj);
        // skip the leading '&' (address operator) if present
        QS_STR_PRE((*name == '&') ? &name[1] : name);
    endRec_();

    QS_CRIT_EXIT();
    onFlush(); // flush the QS output so far
}

//............................................................................
void QS::obj_dict_pre_(
    void const * const obj,
    char const * const name) noexcept
{
    // associate object address with the symbolic name
    // of that object
    QS_CRIT_STAT
    QS_CRIT_ENTRY();

    // generate QS_OBJ_DICT pre-formatted QS record
    beginRec_(static_cast<std::uint_fast8_t>(QS_OBJ_DICT));
        QS_OBJ_PRE(obj);
        // skip the leading '&' (address operator) if present
        QS_STR_PRE((*name == '&') ? &name[1] : name);
    endRec_();

    QS_CRIT_EXIT();
    onFlush(); // flush the QS output so far
}

//............................................................................
void QS::epool_dict_pre_(
    void const * const obj,
    std::uint_fast8_t const poolNum) noexcept
{
    // associate the address of an event pool with the symbolic name
    // "EvtPool<n>", where <n> is the 1-based pool number (1..15)
    static constexpr char prefix[] = "EvtPool";

    QS_CRIT_STAT
    QS_CRIT_ENTRY();

    // generate QS_OBJ_DICT pre-formatted QS record
    beginRec_(static_cast<std::uint_fast8_t>(QS_OBJ_DICT));
        QS_OBJ_PRE(obj);
        // output the name prefix (fixed length, without the '\0')
        for (std::uint_fast8_t j = 0U; j < (sizeof(prefix) - 1U); ++j) {
            QS_U8_PRE(prefix[j]);
        }
        // output the decimal pool number (one or two digits)
        // NOTE: n/10 is computed as (n*205)>>11 (exact for n < 1029)
        // to avoid the division, which needs a library routine on CPUs
        // without the hardware divide instruction (e.g., ARMv6-M)
        std::uint_fast8_t const tens = static_cast<std::uint_fast8_t>(
            (static_cast<std::uint32_t>(poolNum) * 205U) >> 11U);
        if (tens != 0U) {
            QS_U8_PRE(static_cast<std::uint8_t>('0') + tens);
        }
        QS_U8_PRE(static_cast<std::uint8_t>('0') + (poolNum - (tens * 10U)));
        QS_U8_PRE(0U); // zero-terminate the string
    endRec_();

    QS_CRIT_EXIT();
    onFlush(); // flush the QS output so far
}

//............................................................................
void QS::obj_arr_dict_pre_(
    void const * const obj,
    std::uint_fast16_t const idx,
    char const * const name) noexcept
{
    // associate address of an array element (object) with the
    // symbolic name of the array element (useful in loops that
    // produce dictionaries, such as array[i], which needs to
    // be translated into array[0], array[1], ...

    QS_CRIT_STAT
    QS_CRIT_ENTRY();

    // the array index must fit in 3 decimal digits
    Q_REQUIRE_INCRIT(400, idx < 1000U);
    QS_CRIT_EXIT();

    // format idx integer into the idx_str[] char buffer as "xxx\0"
    // NOTE: n/10 is computed as (n*205)>>11 (exact for n < 1029)
    // to avoid the division, which needs a library routine on CPUs
    // without the hardware divide instruction (e.g., ARMv6-M)
    std::uint8_t idx_str[4] = { 0U, 0U, 0U, 0U }; // zero-terminate
    std::uint_fast16_t tmp = idx;
    std::uint_fast16_t q = static_cast<std::uint_fast16_t>(
        (static_cast<std::uint32_t>(tmp) * 205U) >> 11U);
    idx_str[2] = static_cast<std::uint8_t>(static_cast<std::uint8_t>('0')
                     + static_cast<std::uint8_t>(tmp - (q * 10U)));
    tmp = q;
    q = static_cast<std::uint_fast16_t>(
        (static_cast<std::uint32_t>(tmp) * 205U) >> 11U);
    idx_str[1] = static_cast<std::uint8_t>(static_cast<std::uint8_t>('0')
                     + static_cast<std::uint8_t>(tmp - (q * 10U)));
    idx_str[0] = static_cast<std::uint8_t>(static_cast<std::uint8_t>('0')
                     + static_cast<std::uint8_t>(q)); // q < 10

    // skip the leading zeros, but not the last digit
    std::uint8_t i = 0U; // index into the idx_str[] string
    if (idx >= 100U) {
        i = 0U;
    }
    else if (idx >= 10U) {
        i = 1U;
    }
    else {
        i = 2U;
    }

    // index into the name[] string
    // initialize to skip the leading '&', if present
    std::uint_fast16_t j = ((*name == '&') ? 1U : 0U);

    QS_CRIT_ENTRY();

    // generate QS_OBJ_DICT pre-formatted QS record
    beginRec_(static_cast<std::uint_fast8_t>(QS_OBJ_DICT));
    QS_OBJ_PRE(obj);

    // output chars from name string until '[', inclusive
    while (name[j] != '\0') {
        QS_U8_PRE(name[j]);
        if (name[j] == '[') {
            ++j;
            break;
        }
        ++j;
    }
    // output chars from idx_str until 0U
    while (idx_str[i] != 0U) {
        QS_U8_PRE(idx_str[i]);
        ++i;
    }
    // skip original chars in name[] until ']', exclusive
    while (name[j] != '\0') {
        if (name[j] == ']') {
            break;
        }
        ++j;
    }
    // output the rest of name[] until '\0', exclusive
    while (name[j] != '\0') {
        QS_U8_PRE(name[j]);
        ++j;
    }
    QS_U8_PRE(0U); // zero-terminate the string
    endRec_();

    QS_CRIT_EXIT();
    onFlush();
}
//............................................................................
void QS::fun_dict_pre_(
    QSpyFunPtr const fun,
    char const * const name) noexcept
{
    // associate function address with the symbolic name
    // of that function
    QS_CRIT_STAT
    QS_CRIT_ENTRY();

    // generate QS_FUN_DICT pre-formatted QS record
    beginRec_(static_cast<std::uint_fast8_t>(QS_FUN_DICT));
        QS_FUN_PRE(fun);
        // skip the leading '&' (address operator) if present
        QS_STR_PRE((*name == '&') ? &name[1] : name);
    endRec_();

    QS_CRIT_EXIT();
    onFlush(); // flush the QS output so far
}
//............................................................................
void QS::usr_dict_pre_(
    QSignal const rec,
    char const * const name) noexcept
{
    // associate application-specific (user) record (enumeration)
    // with the symbolic name of that enumeration
    QS_CRIT_STAT
    QS_CRIT_ENTRY();

    // generate QS_USR_DICT pre-formatted QS record
    beginRec_(static_cast<std::uint_fast8_t>(QS_USR_DICT));
        QS_U8_PRE(rec);   // user record-ID
        QS_STR_PRE(name); // user record name
    endRec_();

    QS_CRIT_EXIT();
    onFlush(); // flush the QS output so far
}
//............................................................................
void QS::enum_dict_pre_(
    QSignal const value,
    std::uint8_t const group,
    char const * const name) noexcept
{
    // associate enumeration value in a given group
    // with the symbolic name of that enumeration
    QS_CRIT_STAT
    QS_CRIT_ENTRY();

    // generate QS_ENUM_DICT pre-formatted QS record
    beginRec_(static_cast<std::uint_fast8_t>(QS_ENUM_DICT));
        QS_2U8_PRE(static_cast<std::uint8_t>(value), group);
        QS_STR_PRE(name);
    endRec_();

    QS_CRIT_EXIT();
    onFlush(); // flush the QS output so far
}

//............................................................................
// NOTE: the busy-loop counter must be volatile to prevent the compiler
// from "optimizing away" the entire busy-wait loop. However, according to
// MISRA-C++:2023 Rule 10.1.2, such volatile loop counter cannot be an
// automatic variable inside a function, but instead must be defined
// "properly" outside a function.
namespace { // internal linkage
std::uint16_t volatile delay_ctr;
} // unnamed namespace

void QS::assertion_pre_(
    char const * const module,
    int_t const id,
    std::uint16_t const delay) noexcept
{
    // NOTE: called in a critical section
    // generate QS_ASSERT_FAIL pre-formatted QS record
    beginRec_(static_cast<std::uint_fast8_t>(QS_ASSERT_FAIL));
        QS_TIME_PRE();
        QS_U16_PRE(id);
        QS_STR_PRE((module != nullptr) ? module : "?");
    endRec_();
    onFlush(); // send all QS data out to the host

    // busy-wait until all QS data makes it over to the host
    delay_ctr = delay;
    while (delay_ctr > 0U) {
        delay_ctr -= 1U;
    }
    onCleanup();
}

//............................................................................
void QS::crit_entry_pre_() noexcept {
    // NOTE: must be called in a critical section
    // generate QS_QF_CRIT_ENTRY pre-formatted QS record
    beginRec_(static_cast<std::uint_fast8_t>(QS_QF_CRIT_ENTRY));
        QS_TIME_PRE();
        ++priv_.critNest;
        QS_U8_PRE(priv_.critNest);
    endRec_();
}
//............................................................................
void QS::crit_exit_pre_() noexcept {
    // NOTE: must be called in a critical section
    // generate QS_QF_CRIT_EXIT pre-formatted QS record
    beginRec_(static_cast<std::uint_fast8_t>(QS_QF_CRIT_EXIT));
        QS_TIME_PRE();
        QS_U8_PRE(QS::priv_.critNest);
        --priv_.critNest;
    endRec_();
}

//............................................................................
void QS::isr_entry_pre_(
    std::uint8_t const isrnest,
    std::uint8_t const prio) noexcept
{
    // NOTE: must be called in a critical section
    // generate QS_QF_ISR_ENTRY pre-formatted QS record
    beginRec_(static_cast<std::uint_fast8_t>(QS_QF_ISR_ENTRY));
        QS_TIME_PRE();
        QS_U8_PRE(isrnest);
        QS_U8_PRE(prio);
    endRec_();
}
//............................................................................
void QS::isr_exit_pre_(
    std::uint8_t const isrnest,
    std::uint8_t const prio) noexcept
{
    // NOTE: must be called in a critical section
    // generate QS_QF_ISR_EXIT pre-formatted QS record
    beginRec_(static_cast<std::uint_fast8_t>(QS_QF_ISR_EXIT));
        QS_TIME_PRE();
        QS_U8_PRE(isrnest);
        QS_U8_PRE(prio);
    endRec_();
}

//............................................................................
namespace { // internal linkage
std::uint8_t monthNum() {
    // convert the 3-letter month to a number 1-12 ...
    std::uint8_t month = 0U;

    // apply a primitive "hash" of the first 3 characters of the
    // month name (just a sum of the ASCII codes)
    // NOTE: the hash is verified to be unique for all month names.
    switch (BUILD_DATE[0] + BUILD_DATE[1] + BUILD_DATE[2]) {
        case 'J' + 'a' + 'n': month =  1U; break;
        case 'F' + 'e' + 'b': month =  2U; break;
        case 'M' + 'a' + 'r': month =  3U; break;
        case 'A' + 'p' + 'r': month =  4U; break;
        case 'M' + 'a' + 'y': month =  5U; break;
        case 'J' + 'u' + 'n': month =  6U; break;
        case 'J' + 'u' + 'l': month =  7U; break;
        case 'A' + 'u' + 'g': month =  8U; break;
        case 'S' + 'e' + 'p': month =  9U; break;
        case 'O' + 'c' + 't': month = 10U; break;
        case 'N' + 'o' + 'v': month = 11U; break;
        case 'D' + 'e' + 'c': month = 12U; break;
        default:
            // the DATE[] string contains incorrect month
            // (the month must be formatted per the C Standard specification)
            Q_ERROR_INCRIT(890);
            break;
    }
    return month;
}
} // unnamed namespace
//............................................................................
void QS::target_info_pre_(QSResetAction const act) {
    // NOTE: called in a critical section

    // build the info byte...
    std::uint8_t info = 0x02U; // bits[0:1]=0b10
    // bit[2] - qpc (not set)
    info |= 0x08U; // bit[3] - qpcpp
    info |= ((act == QSResetAction::TARGET_RESET) ? 0x40U : 0x00U); // bit[6]: reset

    constexpr std::uint16_t endian {0x0102U};
    // first byte in memory (access through unsigned char is well-defined)
    unsigned char const first = *reinterpret_cast<unsigned char const *>(&endian);
    info |= (first == 0x01U) ? 0x80U : 0x00U; // bit[7]: big-endian

    beginRec_(static_cast<std::uint_fast8_t>(QS_TARGET_INFO));
    u8_raw_(info);
    u32_raw_(QP_RELEASE);

    // send the object sizes...
    u8_raw_(2U // QSignal size
            | static_cast<std::uint8_t>(2U << 4U)); // event size

    u8_raw_(QF_EQUEUE_CTR_SIZE
            | static_cast<std::uint8_t>(QF_TIMEEVT_CTR_SIZE << 4U));
    u8_raw_(2U // QMPoolSize size
            | static_cast<std::uint8_t>(QF_MPOOL_CTR_SIZE << 4U)); // QMPoolCtr

    u8_raw_(QS_OBJ_PTR_SIZE | (QS_FUN_PTR_SIZE << 4U));
    u8_raw_(QS_TIME_SIZE);

    // send the bounds...
    u8_raw_(QF_MAX_ACTIVE);
    u8_raw_(QF_MAX_EPOOL | (QF_MAX_TICK_RATE << 4U));

    // send the build time in three bytes (sec, min, hour)...
    char tmp = static_cast<char>(
        (10 * (BUILD_TIME[6] - '0')) + (BUILD_TIME[7] - '0'));
    u8_raw_(static_cast<std::uint8_t>(tmp));
    tmp = static_cast<char>(
        (10 * (BUILD_TIME[3] - '0')) + (BUILD_TIME[4] - '0'));
    u8_raw_(static_cast<std::uint8_t>(tmp));
    tmp = (BUILD_TIME[0] == ' ')
          ? static_cast<char>(BUILD_TIME[1] - '0')
          : static_cast<char>(
              (10 * (BUILD_TIME[0] - '0')) + (BUILD_TIME[1] - '0'));
    u8_raw_(static_cast<std::uint8_t>(tmp));

    // send the build date in three bytes (day, month, year) ...
    tmp = (BUILD_DATE[4] == ' ')
          ? static_cast<char>(BUILD_DATE[5] - '0')
          : static_cast<char>(
              (10 * (BUILD_DATE[4] - '0')) + (BUILD_DATE[5] - '0'));
    u8_raw_(static_cast<std::uint8_t>(tmp));
    u8_raw_(monthNum()); // store the month
    tmp = static_cast<char>(
        (10 * (BUILD_DATE[9] - '0')) + (BUILD_DATE[10] - '0'));
    u8_raw_(static_cast<std::uint8_t>(tmp));
    endRec_();
}

} // namespace QP

//! @endcond
