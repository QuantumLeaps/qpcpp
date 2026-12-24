# QP/C++ Zephyr module
# SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-QL-commercial

if(CONFIG_QPCPP)

set(QPCPP_DIR ${CMAKE_CURRENT_LIST_DIR}/../..)

zephyr_library_named(qpcpp)

# QP/C++ includes (also visible to the application)
zephyr_include_directories(
  ${QPCPP_DIR}/include
  ${QPCPP_DIR}/ports/zephyr
)

# NOTE: the application provides qp_config.hpp and adds its directory to the
# include path (zephyr_include_directories()), as in all other QP/C++ ports.

zephyr_library_sources(
  ${QPCPP_DIR}/src/qf/qep_hsm.cpp
  ${QPCPP_DIR}/src/qf/qep_msm.cpp
  ${QPCPP_DIR}/src/qf/qf_act.cpp
  ${QPCPP_DIR}/src/qf/qf_defer.cpp
  ${QPCPP_DIR}/src/qf/qf_dyn.cpp
  ${QPCPP_DIR}/src/qf/qf_mem.cpp
  ${QPCPP_DIR}/src/qf/qf_ps.cpp
  ${QPCPP_DIR}/src/qf/qf_qact.cpp
  ${QPCPP_DIR}/src/qf/qf_qeq.cpp
  ${QPCPP_DIR}/src/qf/qf_qmact.cpp
  ${QPCPP_DIR}/src/qf/qf_time.cpp
  ${QPCPP_DIR}/ports/zephyr/qf_port.cpp
)

# QF idle loop (QP::QF::onIdle() callback)
if(CONFIG_QPCPP_IDLE)
  zephyr_compile_definitions(QF_IDLE)
endif()

# QS software tracing (QP/Spy)
if(CONFIG_QPCPP_QSPY)
  zephyr_compile_definitions(Q_SPY)
  zephyr_library_sources(
    ${QPCPP_DIR}/src/qs/qs.cpp
    ${QPCPP_DIR}/src/qs/qs_rx.cpp
    ${QPCPP_DIR}/src/qs/qs_fp.cpp
    ${QPCPP_DIR}/src/qs/qs_64bit.cpp
    ${QPCPP_DIR}/src/qs/qstamp.cpp
  )
endif()

endif() # CONFIG_QPCPP
