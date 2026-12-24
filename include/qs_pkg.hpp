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
#ifndef QS_PKG_HPP_
#define QS_PKG_HPP_

//============================================================================

namespace QP {

//! QS received record types (RX channel)
enum QS_RxRecords : std::uint8_t {
    QS_RX_INFO,           //!< query Target info (ver, config, tstamp)
    QS_RX_COMMAND,        //!< execute a user-defined command in the Target
    QS_RX_RESET,          //!< reset the Target
    QS_RX_TICK,           //!< call system clock tick in the Target
    QS_RX_PEEK,           //!< peek Target memory
    QS_RX_POKE,           //!< poke Target memory
    QS_RX_FILL,           //!< fill Target memory
    QS_RX_TEST_SETUP,     //!< test setup
    QS_RX_TEST_TEARDOWN,  //!< test teardown
    QS_RX_TEST_PROBE,     //!< set a Test-Probe in the Target
    QS_RX_GLB_FILTER,     //!< set global filters in the Target
    QS_RX_LOC_FILTER,     //!< set local  filters in the Target
    QS_RX_AO_FILTER,      //!< set local AO filter in the Target
    QS_RX_CURR_OBJ,       //!< set the "current-object" in the Target
    QS_RX_TEST_CONTINUE,  //!< continue a test after QS_TEST_PAUSE()
    QS_RX_QUERY_CURR,     //!< query the "current object" in the Target
    QS_RX_EVENT,          //!< inject an event to the Target
};

//----------------------------------------------------------------------------
constexpr std::uint8_t QS_FRAME       {0x7EU};
constexpr std::uint8_t QS_ESC         {0x7DU};
constexpr std::uint8_t QS_ESC_XOR     {0x20U};
constexpr std::uint8_t QS_GOOD_CHKSUM {0xFFU};

} // namespace QP

//----------------------------------------------------------------------------
#define QS_BEGIN_PRE(rec_, qsId_) \
if (QP::QS::fltCheck_(static_cast<std::uint32_t>(rec_) >> 5U, \
        1U << (static_cast<std::uint32_t>(rec_) & 0x1FU), (qsId_))) \
{ \
    QP::QS::beginRec_(static_cast<std::uint_fast8_t>(rec_));

#define QS_END_PRE()         QP::QS::endRec_(); }

#define QS_U8_PRE(data_) \
    (QP::QS::u8_raw_(static_cast<std::uint8_t>(data_)))
#define QS_2U8_PRE(data1_, data2_) \
    (QP::QS::u8u8_raw_(static_cast<std::uint8_t>(data1_), \
        static_cast<std::uint8_t>(data2_)))
#define QS_U16_PRE(data_) \
    (QP::QS::u16_raw_(static_cast<std::uint16_t>(data_)))
#define QS_U32_PRE(data_) \
    (QP::QS::u32_raw_(static_cast<std::uint32_t>(data_)))
#define QS_STR_PRE(msg_)     (QP::QS::str_raw_(msg_))
#define QS_OBJ_PRE(obj_)     (QP::QS::obj_raw_(obj_))
#define QS_SIG_PRE(sig_) \
    (QP::QS::u16_raw_(static_cast<std::uint16_t>(sig_)))

#if (QS_FUN_PTR_SIZE == 2U)
    #define QS_FUN_PRE(fun_) \
        (QP::QS::u16_raw_(reinterpret_cast<std::uint16_t>(fun_)))
#elif (QS_FUN_PTR_SIZE == 4U)
    #define QS_FUN_PRE(fun_) \
        (QP::QS::u32_raw_(reinterpret_cast<std::uint32_t>(fun_)))
#elif (QS_FUN_PTR_SIZE == 8U)
    #define QS_FUN_PRE(fun_) \
        (QP::QS::u64_raw_(reinterpret_cast<std::uint64_t>(fun_)))
#else
    #error "QS_FUN_PTR_SIZE must be defined as 2U, 4U, or 8U"
#endif

//----------------------------------------------------------------------------
#if (!defined QF_EQUEUE_CTR_SIZE || (QF_EQUEUE_CTR_SIZE == 1U))
    #define QS_EQC_PRE(ctr_) \
        QP::QS::u8_raw_(static_cast<std::uint8_t>(ctr_))
#elif (QF_EQUEUE_CTR_SIZE == 2U)
    #define QS_EQC_PRE(ctr_) \
        QP::QS::u16_raw_(static_cast<std::uint16_t>(ctr_))
#endif

#if (!defined QF_MPOOL_CTR_SIZE || (QF_MPOOL_CTR_SIZE == 2U))
    #define QS_MPC_PRE(ctr_) \
        QP::QS::u16_raw_(static_cast<std::uint16_t>(ctr_))
#elif (QF_MPOOL_CTR_SIZE == 1U)
    #define QS_MPC_PRE(ctr_) \
        QP::QS::u8_raw_(static_cast<std::uint8_t>(ctr_))
#endif

#if (QF_TIMEEVT_CTR_SIZE == 2U)
    #define QS_TEC_PRE(ctr_) \
        QP::QS::u16_raw_(static_cast<std::uint16_t>(ctr_))
#elif (QF_TIMEEVT_CTR_SIZE == 4U)
    #define QS_TEC_PRE(ctr_) \
        QP::QS::u32_raw_(static_cast<std::uint32_t>(ctr_))
#endif

//----------------------------------------------------------------------------
#define QS_INSERT_BYTE_(b_) \
    buf[head] = (b_);       \
    ++head;                 \
    if (head == end) {      \
        head = 0U;          \
    }

#define QS_INSERT_ESC_BYTE_(b_)                       \
    chksum = static_cast<std::uint8_t>(chksum + (b_));\
    if (((b_) != QS_FRAME) && ((b_) != QS_ESC)) {     \
        QS_INSERT_BYTE_(b_)                           \
    }                                                 \
    else {                                            \
        QS_INSERT_BYTE_(QS_ESC)                       \
        QS_INSERT_BYTE_(static_cast<std::uint8_t>((b_) ^ QS_ESC_XOR)) \
        priv_.used = priv_.used + 1U;                 \
    }

#endif // QS_PKG_HPP_
