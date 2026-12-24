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
#ifndef QS_HPP_
#define QS_HPP_

#ifndef Q_SPY
    #error Q_SPY must be defined to include qs.hpp
#endif

//============================================================================
//! @cond INTERNAL

#ifndef QS_CTR_SIZE
#define QS_CTR_SIZE 2U
#endif

#ifndef QS_TIME_SIZE
#define QS_TIME_SIZE 4U
#endif

//! @endcond

//============================================================================
namespace QP {

//! Pre-defined QS record IDs (for QS_GLB_FILTER())
enum QS_GlbPredef : std::int8_t {
    // [0] QS session (not maskable)
    QS_EMPTY,             //!< QS record for cleanly starting a session

    // [1] SM records
    QS_QEP_STATE_ENTRY,   //!< a state was entered
    QS_QEP_STATE_EXIT,    //!< a state was exited
    QS_QEP_STATE_INIT,    //!< an initial transition was taken in a state
    QS_QEP_INIT_TRAN,     //!< the top-most initial transition was taken
    QS_QEP_INTERN_TRAN,   //!< an internal transition was taken
    QS_QEP_TRAN,          //!< a regular transition was taken
    QS_QEP_IGNORED,       //!< an event was ignored (silently discarded)
    QS_QEP_DISPATCH,      //!< an event was dispatched (begin of RTC step)
    QS_QEP_UNHANDLED,     //!< an event was un-handled due to a guard

    // [10] Active Object (AO) records
    QS_QF_ACTIVE_DEFER,   //!< AO deferred an event
    QS_QF_ACTIVE_RECALL,  //!< AO recalled an event
    QS_QF_ACTIVE_SUBSCRIBE,   //!< an AO subscribed to an event
    QS_QF_ACTIVE_UNSUBSCRIBE, //!< an AO unsubscribed to an event
    QS_QF_ACTIVE_POST,      //!< an event was posted (FIFO) directly to AO
    QS_QF_ACTIVE_POST_LIFO, //!< an event was posted (LIFO) directly to AO
    QS_QF_ACTIVE_GET,     //!< AO got an event and its queue is not empty
    QS_QF_ACTIVE_GET_LAST,//!< AO got an event and its queue is empty
    QS_QF_ACTIVE_RECALL_ATTEMPT, //!< AO attempted to recall an event

    // [19] Event Queue (EQ) records
    QS_QF_EQUEUE_POST,      //!< an event was posted (FIFO) to a raw queue
    QS_QF_EQUEUE_POST_LIFO, //!< an event was posted (LIFO) to a raw queue
    QS_QF_EQUEUE_GET,     //!< get an event and queue still not empty
    QS_QF_EQUEUE_GET_LAST,//!< get the last event from the queue

    // [23] Framework (QF) records
    QS_QF_NEW_ATTEMPT,    //!< an attempt to allocate an event failed

    // [24] Memory Pool (MP) records
    QS_QF_MPOOL_GET,      //!< a memory block was removed from memory pool
    QS_QF_MPOOL_PUT,      //!< a memory block was returned to memory pool

    // [26] Additional Framework (QF) records
    QS_QF_PUBLISH,        //!< an event was published to active objects
    QS_QF_NEW_REF,        //!< new event reference was created
    QS_QF_NEW,            //!< new event was created
    QS_QF_GC_ATTEMPT,     //!< garbage collection attempt
    QS_QF_GC,             //!< garbage collection
    QS_QF_TICK,           //!< QTimeEvt tick was called

    // [32] Time Event (TE) records
    QS_QF_TIMEEVT_ARM,    //!< a time event was armed
    QS_QF_TIMEEVT_AUTO_DISARM, //!< a time event expired and was disarmed
    QS_QF_TIMEEVT_DISARM_ATTEMPT,//!< attempt to disarm a disarmed QTimeEvt
    QS_QF_TIMEEVT_DISARM, //!< true disarming of an armed time event
    QS_QF_TIMEEVT_REARM,  //!< rearming of a time event
    QS_QF_TIMEEVT_POST,   //!< a time event posted itself directly to an AO

    // [38] Additional Framework (QF) records
    QS_QF_DELETE_REF,     //!< an event reference is about to be deleted
    QS_QF_CRIT_ENTRY,     //!< critical section was entered
    QS_QF_CRIT_EXIT,      //!< critical section was exited
    QS_QF_ISR_ENTRY,      //!< an ISR was entered
    QS_QF_ISR_EXIT,       //!< an ISR was exited
    QS_QF_INT_DISABLE,    //!< interrupts were disabled
    QS_QF_INT_ENABLE,     //!< interrupts were enabled

    // [45] Additional Active Object (AO) records
    QS_QF_ACTIVE_POST_ATTEMPT,//!< attempt to post an evt to AO failed

    // [46] Additional Event Queue (EQ) records
    QS_QF_EQUEUE_POST_ATTEMPT,//!< attempt to post evt to QEQueue failed

    // [47] Additional Memory Pool (MP) records
    QS_QF_MPOOL_GET_ATTEMPT,  //!< attempt to get a memory block failed

    // [48] Scheduler (SC) records
    QS_SCHED_PREEMPT,     //!< scheduler asynchronously preempted a task
    QS_SCHED_RESTORE,     //!< scheduler restored preempted task
    QS_SCHED_LOCK,        //!< scheduler was locked
    QS_SCHED_UNLOCK,      //!< scheduler was unlocked
    QS_SCHED_NEXT,        //!< scheduler started next task
    QS_SCHED_IDLE,        //!< scheduler restored the idle task

    // [54] Miscellaneous QS records (not maskable)
    QS_ENUM_DICT,         //!< enumeration dictionary entry

    // [55] Additional QEP records
    QS_QEP_TRAN_HIST,     //!< a tran. to history was taken
    QS_RESERVED_56,       //!< reserved (previously QS_QEP_TRAN_EP)
    QS_RESERVED_57,       //!< reserved (previously QS_QEP_TRAN_XP)

    // [58] Miscellaneous QS records (not maskable)
    QS_TEST_PAUSED,       //!< test has been paused
    QS_TEST_PROBE_GET,    //!< reports that Test-Probe has been used
    QS_SIG_DICT,          //!< signal dictionary entry
    QS_OBJ_DICT,          //!< object dictionary entry
    QS_FUN_DICT,          //!< function dictionary entry
    QS_USR_DICT,          //!< user QS record dictionary entry
    QS_TARGET_INFO,       //!< reports the Target information
    QS_TARGET_DONE,       //!< reports completion of a user callback
    QS_RX_STATUS,         //!< reports QS data receive status
    QS_QUERY_DATA,        //!< reports the data from "current object" query
    QS_PEEK_DATA,         //!< reports the data from the PEEK query
    QS_ASSERT_FAIL,       //!< assertion failed in the code
    QS_QF_RUN,            //!< QF_run() was entered

    // [71] Semaphore (SEM) records
    QS_SEM_TAKE,          //!< a semaphore was taken by a thread
    QS_SEM_BLOCK,         //!< a semaphore blocked a thread
    QS_SEM_SIGNAL,        //!< a semaphore was signaled
    QS_SEM_BLOCK_ATTEMPT, //!< a semaphore blocked was attempted

    // [75] Mutex (MTX) records
    QS_MTX_LOCK,          //!< a mutex was locked
    QS_MTX_BLOCK,         //!< a mutex blocked a thread
    QS_MTX_UNLOCK,        //!< a mutex was unlocked
    QS_MTX_LOCK_ATTEMPT,  //!< a mutex lock was attempted
    QS_MTX_BLOCK_ATTEMPT, //!< a mutex blocking was attempted
    QS_MTX_UNLOCK_ATTEMPT,//!< a mutex unlock was attempted

    // [81] Additional QF (AO) records
    QS_QF_ACTIVE_DEFER_ATTEMPT, //!< AO attempted to defer an event

    // [82] keep always last
    QS_PRE_MAX            //!< the # predefined signals
};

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

constexpr std::uint16_t QS_EOD         { 0xFFFFU };
constexpr std::uint8_t  QS_CMD         { 0x07U };

constexpr std::uint8_t  QS_HEX_FMT     {0xFU};

struct QSpyId {
    std::uint8_t m_prio; //!< prio. (qsId) for the QS "local filter"

    std::uint_fast8_t getPrio() const noexcept {
        // get the AO's priority
        return static_cast<std::uint_fast8_t>(m_prio);
    }
};

#if (QS_OBJ_PTR_SIZE == 2U)
    using QSObj = std::uint16_t;
#elif (QS_OBJ_PTR_SIZE == 4U)
    using QSObj = std::uint32_t;
#elif (QS_OBJ_PTR_SIZE == 8U)
    using QSObj = std::uint64_t;
#endif //  (QS_OBJ_PTR_SIZE == 8U)

#if (QS_FUN_PTR_SIZE == 2U)
    using QSFun = std::uint16_t;
#elif (QS_FUN_PTR_SIZE == 4U)
    using QSFun = std::uint32_t;
#elif (QS_FUN_PTR_SIZE == 8U)
    using QSFun = std::uint64_t;
#endif //  (QS_FUN_PTR_SIZE == 8U)

using QSpyFunPtr = void (*)();

#if (QS_CTR_SIZE == 1U)
    using QSCtr = std::uint8_t;
#elif (QS_CTR_SIZE == 2U)
    using QSCtr = std::uint16_t;
#elif (QS_CTR_SIZE == 4U)
    using QSCtr = std::uint32_t;
#endif //  (QS_CTR_SIZE == 4U)

#if (QS_TIME_SIZE == 2U)
    using QSTimeCtr = std::uint16_t;
#elif (QS_TIME_SIZE == 4U)
    using QSTimeCtr = std::uint32_t;
#endif //  (QS_TIME_SIZE == 4U)

} // namespace QP

//============================================================================
#define QS_INIT(arg_)        (QP::QS::onStartup(arg_))
#define QS_EXIT()            (QP::QS::onCleanup())
#define QS_OUTPUT()          (QP::QS::doOutput())
#define QS_RX_INPUT()        (QP::QS::doInput())
#define QS_GLB_FILTER(rec_) \
    (QP::QS::glbFilter_(static_cast<std::int_fast16_t>(rec_)))
#define QS_LOC_FILTER(qsId_) \
    (QP::QS::locFilter_(static_cast<std::int_fast16_t>(qsId_)))
#define QS_FLUSH()           (QP::QS::onFlush())

#define QS_BEGIN_ID(rec_, qsId_) \
if (QP::QS::fltCheck_(static_cast<std::uint32_t>(rec_) >> 5U, \
        1U << (static_cast<std::uint32_t>(rec_) & 0x1FU), (qsId_))) \
{ \
    QS_CRIT_STAT \
    QS_CRIT_ENTRY(); \
    QP::QS::beginRec_(static_cast<std::uint_fast8_t>(rec_)); \
    QS_TIME_PRE(); {

#define QS_END() } \
    QP::QS::endRec_(); \
    QS_CRIT_EXIT(); \
}

#define QS_BEGIN_INCRIT(rec_, qsId_) \
if (QP::QS::fltCheck_(static_cast<std::uint32_t>(rec_) >> 5U, \
        1U << (static_cast<std::uint32_t>(rec_) & 0x1FU), (qsId_))) \
{ \
    QP::QS::beginRec_(rec_); \
    QS_TIME_PRE(); {

#define QS_END_INCRIT() } \
    QP::QS::endRec_(); \
}

#define QS_GLB_CHECK_(rec_) \
    (QP::QS::glbCheck_(static_cast<std::uint32_t>(rec_) >> 5U, \
        1U << (static_cast<std::uint32_t>(rec_) & 0x1FU)))
#define QS_LOC_CHECK_(qsId_) (QP::QS::locCheck_((qsId_)))

#ifndef QS_REC_DONE
#define QS_REC_DONE() (static_cast<void>(0))
#endif // ndef QS_REC_DONE

#define QS_I8(width_, data_) \
(QP::QS::u8_fmt_(static_cast<std::uint8_t>( \
    (static_cast<std::uint8_t>(((width_) & 7U) << 4U)) | QP::QS::I8_ENUM_FMT),\
                               (data_)))

#define QS_U8(width_, data_) \
(QP::QS::u8_fmt_(static_cast<std::uint8_t>( \
    (static_cast<std::uint8_t>((width_) << 4U)) | QP::QS::U8_FMT), (data_)))

#define QS_I16(width_, data_) \
(QP::QS::u16_fmt_(static_cast<std::uint8_t>( \
    (static_cast<std::uint8_t>((width_) << 4U)) | QP::QS::I16_FMT), (data_)))

#define QS_U16(width_, data_) \
(QP::QS::u16_fmt_(static_cast<std::uint8_t>((((width_) << 4U)) \
    | QP::QS::U16_FMT), (data_)))

#define QS_I32(width_, data_) \
(QP::QS::u32_fmt_( \
    static_cast<std::uint8_t>((static_cast<std::uint8_t>((width_) << 4U)) \
    | QP::QS::I32_FMT), (data_)))

#define QS_U32(width_, data_) \
(QP::QS::u32_fmt_(static_cast<std::uint8_t>( \
    (static_cast<std::uint8_t>((width_) << 4U)) | QP::QS::U32_FMT), (data_)))

#define QS_I64(width_, data_) \
(QP::QS::u64_fmt_(static_cast<std::uint8_t>( \
    (static_cast<std::uint8_t>((width_) << 4U)) | QP::QS::I64_FMT), (data_)))

#define QS_U64(width_, data_) \
(QP::QS::u64_fmt_(static_cast<std::uint8_t>( \
    (static_cast<std::uint8_t>((width_) << 4U)) | QP::QS::U64_FMT), (data_)))

#define QS_F32(width_, data_) \
(QP::QS::f32_fmt_(static_cast<std::uint8_t>( \
    (static_cast<std::uint8_t>((width_) << 4U)) | QP::QS::F32_FMT), (data_)))

#define QS_F64(width_, data_) \
(QP::QS::f64_fmt_(static_cast<std::uint8_t>( \
    (static_cast<std::uint8_t>((width_) << 4U)) | QP::QS::F64_FMT), (data_)))

#define QS_STR(str_) (QP::QS::str_fmt_(str_))

#define QS_MEM(mem_, size_) (QP::QS::mem_fmt_((mem_), (size_)))

#define QS_ENUM(group_, value_) \
    (QP::QS::u8_fmt_(static_cast<std::uint8_t>(0x80U | ((group_) << 4U)) \
        | QP::QS::I8_ENUM_FMT, static_cast<std::uint8_t>(value_)))

#if (QS_TIME_SIZE == 2U)
    #define QS_TIME_PRE() (QP::QS::u16_raw_(QP::QS::onGetTime()))
#elif (QS_TIME_SIZE == 4U)
    #define QS_TIME_PRE() (QP::QS::u32_raw_(QP::QS::onGetTime()))
#endif //  (QS_TIME_SIZE == 4U)

#if (QS_OBJ_PTR_SIZE == 2U)
    #define QS_OBJ(obj_) (QP::QS::u16_fmt_(QP::QS::OBJ_FMT, \
            reinterpret_cast<std::uint16_t>(obj_)))
#elif (QS_OBJ_PTR_SIZE == 4U)
    #define QS_OBJ(obj_) (QP::QS::u32_fmt_(QP::QS::OBJ_FMT, \
            reinterpret_cast<std::uint32_t>(obj_)))
#elif (QS_OBJ_PTR_SIZE == 8U)
    #define QS_OBJ(obj_) (QP::QS::u64_fmt_(QP::QS::OBJ_FMT, \
            reinterpret_cast<std::uint64_t>(obj_)))
#endif // (QS_OBJ_PTR_SIZE == 8U)

#if (QS_FUN_PTR_SIZE == 2U)
    #define QS_FUN(fun_) (QP::QS::u16_fmt_(QP::QS::FUN_FMT, \
            reinterpret_cast<std::uint16_t>(fun_)))
#elif (QS_FUN_PTR_SIZE == 4U)
    #define QS_FUN(fun_) (QP::QS::u32_fmt_(QP::QS::FUN_FMT, \
            reinterpret_cast<std::uint32_t>(fun_)))
#elif (QS_FUN_PTR_SIZE == 8U)
    #define QS_FUN(fun_) (QP::QS::u64_fmt_(QP::QS::FUN_FMT, \
            reinterpret_cast<std::uint64_t>(fun_)))
#endif // (QS_FUN_PTR_SIZE == 8U)

#define QS_SIG(sig_, obj_) \
    QP::QS::u16_fmt_(QP::QS::SIG_FMT, static_cast<std::uint16_t>(sig_)); \
    QP::QS::obj_raw_(obj_)

#define QS_SIG_DICTIONARY(sig_, obj_) \
    (QP::QS::sig_dict_pre_((sig_), (obj_), #sig_))

#define QS_OBJ_DICTIONARY(obj_) \
    (QP::QS::obj_dict_pre_((obj_), #obj_))

#define QS_OBJ_ARR_DICTIONARY(obj_, idx_) \
    (QP::QS::obj_arr_dict_pre_((obj_), (idx_), #obj_))

#define QS_FUN_DICTIONARY(fun_) \
    (QP::QS::fun_dict_pre_(     \
        QP::QS::force_cast<void (*)()>(fun_), #fun_))

#define QS_USR_DICTIONARY(rec_) \
    (QP::QS::usr_dict_pre_((rec_), #rec_))

#define QS_ENUM_DICTIONARY(value_, group_) \
    (QP::QS::enum_dict_pre_((value_), (group_), #value_))

#define QS_TR_CRIT_ENTRY()  (QP::QS::crit_entry_pre_())
#define QS_TR_CRIT_EXIT()   (QP::QS::crit_exit_pre_())

#define QS_TR_ISR_ENTRY(isrnest_, prio_) \
    (QP::QS::isr_entry_pre_((isrnest_), (prio_)))
#define QS_TR_ISR_EXIT(isrnest_, prio_) \
    (QP::QS::isr_exit_pre_((isrnest_), (prio_)))

#define QS_ONLY(code_) (code_)

#define QS_ASSERTION(module_, id_, delay_) \
    (QP::QS::assertion_pre_((module_), (id_), (delay_)))

#ifndef QS_NFLOAT_T
    using float32_t = float;
    using float64_t = double;
#endif

//============================================================================
#ifndef QS_CRIT_STAT
    #define QS_CRIT_STAT QF_CRIT_STAT
#endif // ndef QS_CRIT_STAT

#ifndef QS_CRIT_ENTRY
    #define QS_CRIT_ENTRY() QF_CRIT_ENTRY()
#endif // ndef QS_CRIT_ENTRY

#ifndef QS_CRIT_EXIT
    #define QS_CRIT_EXIT() QF_CRIT_EXIT()
#endif // ndef QS_CRIT_EXIT

//----------------------------------------------------------------------------
namespace QP {

//! Object kinds used in QS-RX (NOTE: watch out for backwards compatibility!)
enum QS_ObjKind : std::uint8_t {
    QS_OBJ_SM,    //!< State Machine
    QS_OBJ_AO,    //!< Active Object
    QS_OBJ_MP,    //!< Event Pool
    QS_OBJ_EQ,    //!< Event Queue
    QS_OBJ_TE,    //!< Time Event
    QS_OBJ_AP,    //!< generic Application-specific object
    QS_OBJ_SM_AO, //!< state machine AND active object
    QS_OBJ_EP,    //!< Event Pool
};

struct RxAttr; // forward declaration

//----------------------------------------------------------------------------
// NOTE: QS is a class rather than a namespace so that other component
// can grant it *friendship*.
class QS {
public:

    struct Attr {
        std::uint8_t *buf;
        QSCtr         end;
        QSCtr         head;
        QSCtr         tail;
        QSCtr         used;
        std::uint8_t  seq;
        std::uint8_t  chksum;
        std::uint8_t  critNest;
        std::uint8_t  flags;
    };
    static Attr priv_;

    class Filter {
    public:
        std::array<std::uint32_t, 4> glb;
        std::array<std::uint32_t, 4> loc;
    };
    static Filter filt_;

//! @cond INTERNAL

    static bool fltCheck_(std::uint_fast8_t const recIdx,
                          std::uint_fast32_t const recBit,
                          std::uint_fast8_t const qsId);
    static bool glbCheck_(std::uint_fast8_t const recIdx,
                          std::uint_fast32_t const recBit);
    static bool locCheck_(std::uint_fast8_t const qsId);

    static void glbFilter_(std::int_fast16_t const filterSpec) noexcept;
    static void locFilter_(std::int_fast16_t const filterSpec) noexcept;

    static void beginRec_(std::uint_fast8_t const rec) noexcept;
    static void endRec_() noexcept;

    static void u8_raw_(std::uint8_t const d) noexcept;
    static void u8u8_raw_(std::uint8_t const d1,
        std::uint8_t const d2) noexcept;
    static void u16_raw_(std::uint16_t const d) noexcept;
    static void u32_raw_(std::uint32_t const d) noexcept;
    static void u64_raw_(std::uint64_t const d) noexcept;
    static void obj_raw_(void const * const obj) noexcept;
    static void str_raw_(char const * const str) noexcept;

    static void u8_fmt_(std::uint8_t const format,
        std::uint8_t const d) noexcept;
    static void u16_fmt_(std::uint8_t const format,
        std::uint16_t const d) noexcept;
    static void u32_fmt_(std::uint8_t const format,
        std::uint32_t const d) noexcept;
    static void u64_fmt_(std::uint8_t const format,
        std::uint64_t const d) noexcept;
    static void f32_fmt_(std::uint8_t const format,
        float32_t const f) noexcept;
    static void f64_fmt_(std::uint8_t const format,
        float64_t const d) noexcept;
    static void str_fmt_(char const * const str) noexcept;
    static void mem_fmt_(std::uint8_t const * blk,
        std::uint8_t const size) noexcept;

    static void sig_dict_pre_(QSignal const sig, void const * const obj,
        char const * const name) noexcept;
    static void obj_dict_pre_(void const * const obj,
        char const * const name) noexcept;
    static void obj_arr_dict_pre_(void const * const obj,
        std::uint_fast16_t const idx,
        char const * const name) noexcept;
    static void epool_dict_pre_(void const * const obj,
        std::uint_fast8_t const poolNum) noexcept;
    static void fun_dict_pre_(QSpyFunPtr const fun,
        char const * const name) noexcept;
    static void usr_dict_pre_(QSignal const rec,
        char const * const name) noexcept;
    static void enum_dict_pre_(QSignal const value, std::uint8_t const group,
        char const * const name) noexcept;

    static void crit_entry_pre_() noexcept;
    static void crit_exit_pre_() noexcept;
    static void isr_entry_pre_(std::uint8_t const isrnest,
        std::uint8_t const prio) noexcept;
    static void isr_exit_pre_(std::uint8_t const isrnest,
        std::uint8_t const prio) noexcept;

    static void assertion_pre_(char const * const module, int_t const id,
        std::uint16_t const delay) noexcept;

    // formats for data elements for app-specific trace records
    static constexpr std::uint8_t I8_ENUM_FMT { 0x0U };
    static constexpr std::uint8_t U8_FMT      { 0x1U };
    static constexpr std::uint8_t I16_FMT     { 0x2U };
    static constexpr std::uint8_t U16_FMT     { 0x3U };
    static constexpr std::uint8_t I32_FMT     { 0x4U };
    static constexpr std::uint8_t U32_FMT     { 0x5U };
    static constexpr std::uint8_t F32_FMT     { 0x6U };
    static constexpr std::uint8_t F64_FMT     { 0x7U };
    static constexpr std::uint8_t STR_FMT     { 0x8U };
    static constexpr std::uint8_t MEM_FMT     { 0x9U };
    static constexpr std::uint8_t SIG_FMT     { 0xAU };
    static constexpr std::uint8_t OBJ_FMT     { 0xBU };
    static constexpr std::uint8_t FUN_FMT     { 0xCU };
    static constexpr std::uint8_t I64_FMT     { 0xDU };
    static constexpr std::uint8_t U64_FMT     { 0xEU };
//! @endcond

    template<typename T_OUT, typename T_IN>
    static T_OUT force_cast(T_IN in) {
        static_assert(sizeof(T_OUT) <= sizeof(T_IN),
            "force_cast<> cannot produce a larger type");
        // copy the leading bytes of the object representation of T_IN
        // to T_OUT (as the union of the previous form did; e.g., the code
        // address of a pointer to a non-virtual member function)
        // (well-defined through unsigned char, unlike reading an inactive
        // union member; std::byte is not provided by every C++ library)
        T_OUT out {};
        unsigned char const * const src =
            reinterpret_cast<unsigned char const *>(&in);
        unsigned char * const dst = reinterpret_cast<unsigned char *>(&out);
        for (std::size_t i = 0U; i < sizeof(out); ++i) {
            dst[i] = src[i];
        }
        return out;
    }

    static void initBuf(
        std::uint8_t * const sto,
        std::uint_fast32_t const stoSize) noexcept;
    static std::uint16_t getByte() noexcept;
    static std::uint8_t const * getBlock(
        std::uint16_t * const pNbytes) noexcept;
    static std::uint8_t const * peekBlock(
        std::uint16_t * const pNbytes) noexcept;
    static void releaseBlock(
        std::uint8_t const * const block,
        std::uint16_t const nBytes) noexcept;
    static void doOutput();
    static bool onStartup(void const * arg);
    static void onCleanup();
    static void onFlush();
    static QSTimeCtr onGetTime();

    static void dropOldest_(std::uint16_t const nBytes) noexcept;
    static bool isFlagSet(std::uint8_t const n);
    static void flagSet(std::uint8_t const n);
    //----------------------------------------------------------------------------

    // QS-RX (QS receive channel)

    static RxAttr &rxPriv_;

    static void rxInitBuf(
        std::uint8_t * const sto,
        std::uint16_t const stoSize) noexcept;
    static bool rxPut(std::uint8_t const b) noexcept;
    static void rxParse();
    static void rxParseBuf(std::uint16_t const len);
    static bool setCurrObj(
        std::uint8_t const obj_kind,
        void * const obj_ptr) noexcept;
    static void *getCurrObj(std::uint8_t const obj_kind) noexcept;
    static bool setCurrId(
        std::uint8_t const obj_kind,
        std::uint8_t const obj_id) noexcept;
    static std::uint8_t getCurrId(std::uint8_t const obj_kind) noexcept;
    static std::uint16_t rxGetFree() noexcept;
    static void doInput();
    static void onReset();
    static void onCommand(
        std::uint8_t cmdId,
        std::uint32_t param1,
        std::uint32_t param2,
        std::uint32_t param3);

    enum class QSResetAction : std::uint8_t {
        TARGET_NO_RESET,
        TARGET_RESET
    };
    static void target_info_pre_(QSResetAction const act);

    //! @deprecated instead use: QP::QS_ObjKind
    enum ObjKind_old : std::uint8_t {
        SM_OBJ,
        AO_OBJ,
        MP_OBJ,
        EQ_OBJ,
        TE_OBJ,
        AP_OBJ,
        SM_AO_OBJ,
    };

//----------------------------------------------------------------------------
#ifdef Q_UTEST
    static void onTestSetup();
    static void onTestTeardown();
    static void onTestEvt(QEvt * e);
    static void onTestPost(
        void const * sender,
        QActive * recipient,
        QEvt const * e,
        bool status);
    static void onTestLoop();

//! @cond INTERNAL
    struct TProbe {
        QSFun addr;
        std::uint32_t data;
        std::uint8_t  idx;
    };
    static std::uint32_t getTestProbe_(QSpyFunPtr const api) noexcept;

    struct TestAttr {
        std::array<TProbe, 16> tpBuf;
        QPSet        readySet;
        QSTimeCtr    testTime;
        std::uint8_t tpNum;
        std::uint8_t intLock;
        std::uint8_t lockCeil;
        std::uint8_t memProt;
        bool         inTestLoop;
    };
    static TestAttr tstPriv_;

    static void test_pause_();
    static void processTestEvts_();
    static void testPost_(
        void const * const sender,
        QActive * const recipient,
        QEvt const * const e,
        bool const status);
//! @endcond

#endif // Q_UTEST

}; // class QS

} // namespace QP

//============================================================================
#ifdef Q_UTEST

namespace QP {

//----------------------------------------------------------------------------
class QHsmDummy : public QP::QAsm {
public:
    QHsmDummy();
    void init(
        void const * const e,
        std::uint_fast8_t const qsId) override;
    void dispatch(
        QEvt const * const e,
        std::uint_fast8_t const qsId) override;
    bool isIn(QStateHandler const stateHndl) override;
    QStateHandler getStateHandler() const noexcept override;
    static QState dummyHandler(
        void * const me,
        QEvt const * const e) noexcept;
}; // class QHsmDummy

//............................................................................
class QActiveDummy : public QP::QActive {
private:
    friend class QActive;

public:
    QActiveDummy();
    void init(
        void const * const e,
        std::uint_fast8_t const qsId) override;
    void dispatch(
        QEvt const * const e,
        std::uint_fast8_t const qsId) override;
    QStateHandler getStateHandler() const noexcept override;

private:
    bool fakePost(
        QEvt const * const e,
        std::uint_fast16_t const margin,
        void const * const sender) noexcept;
    void fakePostLIFO(QEvt const * const e) noexcept;
}; // class QActiveDummy

constexpr std::uint8_t QUTEST_ON_POST {124U};

} // namespace QP

//----------------------------------------------------------------------------
#define QS_TEST_PROBE_DEF(fun_) \
    std::uint32_t const qs_tp_ = \
        QP::QS::getTestProbe_(QP::QS::force_cast<void (*)()>(fun_));
#define QS_TEST_PROBE(code_)    if (qs_tp_ != 0U) { code_ }
#define QS_TEST_PROBE_ID(id_, code_) \
    if (qs_tp_ == static_cast<std::uint32_t>(id_)) { code_ }

#define QS_TEST_PAUSE()         (QP::QS::test_pause_())
#define QS_TEST_POST(sender_, recipient_, e_, status_) \
    (QP::QS::testPost_((sender_), (recipient_), (e_), (status_)))

//----------------------------------------------------------------------------
#else // Q_UTEST not defined

// dummy definitions when not building for QUTEST
#define QS_TEST_PROBE_DEF(fun_)
#define QS_TEST_PROBE(code_)
#define QS_TEST_PROBE_ID(id_, code_)
#define QS_TEST_PAUSE()  (static_cast<void>(0))
#define QS_TEST_POST(sender_, recipient_, e_, status_) (static_cast<void>(0))

#endif // Q_UTEST

#endif // QS_HPP_
