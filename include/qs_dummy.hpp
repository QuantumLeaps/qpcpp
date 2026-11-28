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
#ifndef QS_DUMMY_HPP_
#define QS_DUMMY_HPP_

#ifdef Q_SPY
    #error Q_SPY must NOT be defined to include qs_dummy.hpp
#endif

#ifdef Q_UTEST
    #error Q_UTEST must NOT be defined to include qs_dummy.hpp
#endif

#define QS_INIT(arg_)                   (true)
#define QS_EXIT()                       (static_cast<void>(0))
#define QS_GLB_FILTER(rec_)             (static_cast<void>(0))
#define QS_LOC_FILTER(qsId_)            (static_cast<void>(0))

#define QS_BEGIN_ID(rec_, qsId_)        {
#define QS_END()                        }
#define QS_BEGIN_INCRIT(rec_, qsId_)    {
#define QS_END_INCRIT()                 }

#define QS_I8(width_, data_)            (static_cast<void>(0))
#define QS_U8(width_, data_)            (static_cast<void>(0))
#define QS_I16(width_, data_)           (static_cast<void>(0))
#define QS_U16(width_, data_)           (static_cast<void>(0))
#define QS_I32(width_, data_)           (static_cast<void>(0))
#define QS_U32(width_, data_)           (static_cast<void>(0))
#define QS_F32(width_, data_)           (static_cast<void>(0))
#define QS_F64(width_, data_)           (static_cast<void>(0))
#define QS_I64(width_, data_)           (static_cast<void>(0))
#define QS_U64(width_, data_)           (static_cast<void>(0))
#define QS_ENUM(group_, value_)         (static_cast<void>(0))
#define QS_STR(str_)                    (static_cast<void>(0))
#define QS_MEM(mem_, size_)             (static_cast<void>(0))
#define QS_SIG(sig_, obj_)              (static_cast<void>(0))
#define QS_OBJ(obj_)                    (static_cast<void>(0))
#define QS_FUN(fun_)                    (static_cast<void>(0))

#define QS_SIG_DICTIONARY(sig_, obj_)   (static_cast<void>(0))
#define QS_OBJ_DICTIONARY(obj_)         (static_cast<void>(0))
#define QS_OBJ_ARR_DICTIONARY(obj_, idx_) (static_cast<void>(0))
#define QS_FUN_DICTIONARY(fun_)         (static_cast<void>(0))
#define QS_USR_DICTIONARY(rec_)         (static_cast<void>(0))
#define QS_ENUM_DICTIONARY(value_, group_)  (static_cast<void>(0))
#define QS_ASSERTION(module_, loc_, delay_) (static_cast<void>(0))
#define QS_FLUSH()                      (static_cast<void>(0))

#define QS_TEST_PROBE_DEF(fun_)
#define QS_TEST_PROBE(code_)
#define QS_TEST_PROBE_ID(id_, code_)
#define QS_TEST_PAUSE()                 (static_cast<void>(0))
#define QS_TEST_POST(sender_, recipient_, e_, status_) (static_cast<void>(0))

#define QS_OUTPUT()                     (static_cast<void>(0))
#define QS_RX_INPUT()                   (static_cast<void>(0))
#define QS_ONLY(code_)                  (static_cast<void>(0))

#define QS_CRIT_STAT
#define QS_CRIT_ENTRY()                 (static_cast<void>(0))
#define QS_CRIT_EXIT()                  (static_cast<void>(0))

#define QS_MEM_SYS()                    (static_cast<void>(0))
#define QS_MEM_APP()                    (static_cast<void>(0))

//============================================================================
// QS constants (also available when QS is inactive, so that Application code
// such as enumerations of application-specific records need no #ifdef Q_SPY)
namespace QP {

// QS record groups (for QS_GLB_FILTER())
constexpr std::int_fast16_t QS_GRP_ALL { 0xF0 };
constexpr std::int_fast16_t QS_GRP_SM  { 0xF1 };
constexpr std::int_fast16_t QS_GRP_AO  { 0xF2 };
constexpr std::int_fast16_t QS_GRP_EQ  { 0xF3 };
constexpr std::int_fast16_t QS_GRP_MP  { 0xF4 };
constexpr std::int_fast16_t QS_GRP_TE  { 0xF5 };
constexpr std::int_fast16_t QS_GRP_QF  { 0xF6 };
constexpr std::int_fast16_t QS_GRP_SC  { 0xF7 };
constexpr std::int_fast16_t QS_GRP_SEM { 0xF8 };
constexpr std::int_fast16_t QS_GRP_MTX { 0xF9 };
constexpr std::int_fast16_t QS_GRP_U0  { 0xFA };
constexpr std::int_fast16_t QS_GRP_U1  { 0xFB };
constexpr std::int_fast16_t QS_GRP_U2  { 0xFC };
constexpr std::int_fast16_t QS_GRP_U3  { 0xFD };
constexpr std::int_fast16_t QS_GRP_U4  { 0xFE };
constexpr std::int_fast16_t QS_GRP_UA  { 0xFF };

// QS user record group offsets (for app-specific records)
constexpr std::int_fast16_t QS_USER    { 100          };
constexpr std::int_fast16_t QS_USER0   { QS_USER      };
constexpr std::int_fast16_t QS_USER1   { QS_USER + 5  };
constexpr std::int_fast16_t QS_USER2   { QS_USER + 10 };
constexpr std::int_fast16_t QS_USER3   { QS_USER + 15 };
constexpr std::int_fast16_t QS_USER4   { QS_USER + 20 };

// QS ID group offsets (for QS_LOC_FILTER())
constexpr std::int_fast16_t QS_ID_AO   { 0  };
constexpr std::int_fast16_t QS_ID_EP   { 64 };
constexpr std::int_fast16_t QS_ID_EQ   { 80 };
constexpr std::int_fast16_t QS_ID_AP   { 96 };

// QS ID groups (for QS_LOC_FILTER())
constexpr std::int_fast16_t QS_IDS_ALL { 0xF0 };
constexpr std::int_fast16_t QS_IDS_AO  { 0xF1 };
constexpr std::int_fast16_t QS_IDS_EP  { 0xF2 };
constexpr std::int_fast16_t QS_IDS_EQ  { 0xF3 };
constexpr std::int_fast16_t QS_IDS_AP  { 0xF4 };

} // namespace QP

//============================================================================
// interface used only for internal implementation, but not in applications
#ifdef QP_IMPL
    // predefined QS trace records
    #define QS_BEGIN_PRE(rec_, qsId_)   if (false) {
    #define QS_END_PRE()                }
    #define QS_U8_PRE(data_)            (static_cast<void>(0))
    #define QS_2U8_PRE(data1_, data2_)  (static_cast<void>(0))
    #define QS_U16_PRE(data_)           (static_cast<void>(0))
    #define QS_U32_PRE(data_)           (static_cast<void>(0))
    #define QS_TIME_PRE()               (static_cast<void>(0))
    #define QS_SIG_PRE(sig_)            (static_cast<void>(0))
    #define QS_OBJ_PRE(obj_)            (static_cast<void>(0))
    #define QS_FUN_PRE(fun_)            (static_cast<void>(0))
    #define QS_EQC_PRE(ctr_)            (static_cast<void>(0))
    #define QS_MPC_PRE(ctr_)            (static_cast<void>(0))
    #define QS_TEC_PRE(ctr_)            (static_cast<void>(0))

    #define QS_TR_CRIT_ENTRY()          (static_cast<void>(0))
    #define QS_TR_CRIT_EXIT()           (static_cast<void>(0))
    #define QS_TR_ISR_ENTRY(isrnest_, prio_) (static_cast<void>(0))
    #define QS_TR_ISR_EXIT(isrnest_, prio_)  (static_cast<void>(0))

#endif // QP_IMPL

#endif // QS_DUMMY_HPP_
