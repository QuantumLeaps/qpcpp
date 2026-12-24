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
#define QP_IMPL           // this is QP implementation
#include "qs_port.hpp"    // QS port
#include "qs_pkg.hpp"     // QS package-scope internal interface

//============================================================================
//! @cond INTERNAL

namespace QP {

//............................................................................
void QS::f32_fmt_(
    std::uint8_t const format,
    float32_t const f) noexcept
{
    static_assert(sizeof(float32_t) == sizeof(std::uint32_t),
        "float32_t must have 4 bytes");
    // the internal binary representation
    std::uint32_t u32 = QS::force_cast<std::uint32_t>(f);
    std::uint8_t chksum      = priv_.chksum;  // put in a temporary (register)
    std::uint8_t * const buf = priv_.buf; // put in a temporary (register)
    QSCtr head               = priv_.head;    // put in a temporary (register)
    QSCtr const end          = priv_.end;     // put in a temporary (register)


    priv_.used = (priv_.used + 5U); // 5 bytes about to be added

    // NOTE: No escaping needed while inserting the format byte because
    // the format has QS_F32_FMT (0x6) in the lower nibble, which can
    // never be equal to QS_FRAME (0x?E) or QS_ESC (0x?D).
    QS_INSERT_BYTE_(format) // no escaping
    chksum += static_cast<std::uint8_t>(format); // update checksum

    // insert 4 bytes...
    for (std::uint_fast8_t i = 4U; i != 0U; --i) {
        QS_INSERT_ESC_BYTE_(static_cast<std::uint8_t>(u32))
        u32 >>= 8U;
    }

    priv_.head   = head;   // save the head
    priv_.chksum = chksum; // save the checksum
}

//............................................................................
void QS::f64_fmt_(
    std::uint8_t const format,
    float64_t const d) noexcept
{
    static_assert(sizeof(float64_t) == sizeof(std::uint64_t),
        "float64_t must have 8 bytes");
    // the internal binary representation (the integer value does not
    // depend on the endianness, so no word swapping is needed)
    std::uint64_t u64 = QS::force_cast<std::uint64_t>(d);
    std::uint8_t chksum      = priv_.chksum;
    std::uint8_t * const buf = priv_.buf;
    QSCtr head               = priv_.head;
    QSCtr const end          = priv_.end;


    priv_.used = (priv_.used + 9U); // 9 bytes about to be added

    // NOTE: No escaping needed while inserting the format byte because
    // the format has QS_F64_FMT (0x7) in the lower nibble, which can
    // never be equal to QS_FRAME (0x?E) or QS_ESC (0x?D).
    QS_INSERT_BYTE_(format) // no escaping
    chksum += static_cast<std::uint8_t>(format); // update checksum

    // output 8 bytes, least significant first...
    for (std::uint_fast8_t i = 8U; i > 0U; --i) {
        QS_INSERT_ESC_BYTE_(static_cast<std::uint8_t>(u64))
        u64 >>= 8U;
    }

    priv_.head   = head;   // save the head
    priv_.chksum = chksum; // save the checksum
}

} // namespace QP

//! @endcond
