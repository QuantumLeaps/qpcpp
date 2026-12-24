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
#ifndef QP_PKG_HPP_
#define QP_PKG_HPP_

#ifdef QP_IMPL

namespace QP {

// const volatile pointer to the QP version string (defined in qf_act.cpp).
// Reading it (see QHsm::init() and QMsm::init()) keeps the version string
// in the image. Namespace-scope volatile (MISRA C++:2023 Rule 10.1.2).
extern char const * const volatile versionPtr_;

extern std::array<QActive*, QF_MAX_ACTIVE + 1U> QActive_registry_;
extern QSubscrList *QActive_subscrList_;
extern QSignal QActive_maxPubSignal_;

#if (QF_MAX_TICK_RATE > 0U)
extern std::array<QTimeEvt, QF_MAX_TICK_RATE> QTimeEvt_head_;

// Bitmask for the QTimeEvt::m_flags attribute
constexpr std::uint8_t QTE_FLAG_IS_LINKED    {1U << 7U}; // linked in its tick-rate list
// NOTE: the flags of the QS-RX time-event query (Query-TE) are derived
// from the counters QTimeEvt::m_nStale and QTimeEvt::m_nPosted in
// QTimeEvt::getFlags()

// saturation limit of the QTimeEvt::m_nPosted counter (range of QEQueueCtr)
#if (QF_EQUEUE_CTR_SIZE == 1U)
constexpr QEQueueCtr QTE_MAX_POSTED {0xFFU};
#else // (QF_EQUEUE_CTR_SIZE == 2U), validated in qp.hpp
constexpr QEQueueCtr QTE_MAX_POSTED {0xFFFFU};
#endif

// operations on the QTimeEvt::flags attribute, performed in std::uint32_t,
// so that the 8-bit operands are NOT promoted to (signed) int
// (MISRA-C++:2023 Rule 7.0.5)
inline bool QTE_flagIsSet(std::uint8_t const flags,
                          std::uint8_t const mask) noexcept
{
    return (static_cast<std::uint32_t>(flags)
            & static_cast<std::uint32_t>(mask)) != 0U;
}
inline std::uint8_t QTE_flagSet(std::uint8_t const flags,
                                std::uint8_t const mask) noexcept
{
    return static_cast<std::uint8_t>(static_cast<std::uint32_t>(flags)
                                     | static_cast<std::uint32_t>(mask));
}
inline std::uint8_t QTE_flagClr(std::uint8_t const flags,
                                std::uint8_t const mask) noexcept
{
    return static_cast<std::uint8_t>(static_cast<std::uint32_t>(flags)
                                     & ~static_cast<std::uint32_t>(mask));
}

// maximum number of time events linked at one tick rate (see code.dox)
constexpr std::uint_fast8_t QTE_MAX_LINKED {
#if ((2U * QF_MAX_ACTIVE) > 8U)
    2U * QF_MAX_ACTIVE
#else
    8U
#endif
};

#endif // (QF_MAX_TICK_RATE > 0U)

//============================================================================
void QEvt_refCtr_inc_(QEvt const * const me) noexcept;
void QEvt_refCtr_dec_(QEvt const * const me) noexcept;

//----------------------------------------------------------------------------
// Duplicate Inverse Storage (DIS) facilities

#ifndef Q_UNSAFE

template<typename T_>
T_ dis_update(T_ const org) {
    // calculate the Duplicate Inverse Storage (DIS) for the original
    // variable org; the inversion is performed in std::uintmax_t, so that
    // narrow operands are NOT promoted to (signed) int (MISRA-C++:2023
    // Rule 7.0.5). The cast back to T_ keeps only the bits of T_.
    return static_cast<T_>(~static_cast<std::uintmax_t>(org));
}
//........................................................................
template<typename T_>
bool dis_verify(T_ const org, T_ const dis) {
    // verify that the Duplicate Inverse Storage (DIS) dis matches
    // the original variable org (see also dis_update())
    return dis == static_cast<T_>(~static_cast<std::uintmax_t>(org));
}

#endif // Q_UNSAFE

//============================================================================
namespace QF {

class Attr {
public:

#if (QF_MAX_EPOOL > 0U)
    std::array<QF_EPOOL_TYPE_, QF_MAX_EPOOL> ePool_;
    std::uint8_t maxPool_;
#else
    std::uint8_t dummy;
#endif // (QF_MAX_EPOOL == 0U)
}; // class Attr

extern QF::Attr priv_;

} // namespace QF
} // namespace QP

#endif // QP_IMPL

#endif // QP_PKG_HPP_
