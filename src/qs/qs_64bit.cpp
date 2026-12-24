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
void QS::u64_raw_(std::uint64_t const d) noexcept {
    std::uint8_t chksum      = priv_.chksum;
    std::uint8_t * const buf = priv_.buf;
    QSCtr head               = priv_.head;
    QSCtr const end          = priv_.end;

    priv_.used = (priv_.used + 8U); // 8 bytes are about to be added
    std::uint64_t u64 = d;
    for (std::uint_fast8_t i = 8U; i != 0U; --i) {
        std::uint8_t const b = static_cast<std::uint8_t>(u64);
        QS_INSERT_ESC_BYTE_(b)
        u64 >>= 8U;
    }

    priv_.head   = head;   // save the head
    priv_.chksum = chksum; // save the checksum
}
//............................................................................
void QS::u64_fmt_(
    std::uint8_t const format,
    std::uint64_t const d) noexcept
{
    std::uint8_t chksum      = priv_.chksum;
    std::uint8_t * const buf = priv_.buf;
    QSCtr head               = priv_.head;
    QSCtr const end          = priv_.end;

    priv_.used = (priv_.used + 9U); // 9 bytes are about to be added

    // insert the format byte (NOTE: might need escaping)
    QS_INSERT_ESC_BYTE_(format)

    // output 8 bytes of data...
    std::uint64_t u64 = d;
    for (std::uint_fast8_t i = 8U; i != 0U; --i) {
        std::uint8_t const b = static_cast<std::uint8_t>(u64);
        QS_INSERT_ESC_BYTE_(b)
        u64 >>= 8U;
    }

    priv_.head   = head;   // save the head
    priv_.chksum = chksum; // save the checksum
}

} // namespace QP

//! @endcond
