[![QP Zephyr Module](./qp-zephyr.jpg)](https://www.state-machine.com/qpcpp/zephyr.html)

# About the QPCPP Zephyr Module
This directory defines the
[QP/C++ real-time event framework](https://github.com/QuantumLeaps/qpcpp)
as a [Zephyr module](https://docs.zephyrproject.org/latest/develop/modules.html)
named `qpcpp`. This directory (`qpcpp/ports/zephyr`) contains the QP/C++ port to
Zephyr (`qp_port.hpp`, `qf_port.cpp`, `qs_port.hpp`) and the module build files
(`CMakeLists.txt`, `Kconfig`).

The module definition `qpcpp/zephyr/module.yml` must stay in the `zephyr`
directory at the root of `qpcpp`, where Zephyr looks for it. It points to the
build files in `qpcpp/ports/zephyr`.

> NOTE: Up to QP/C++ 8.1.x, the Zephyr port was located in `qpcpp/zephyr`.
Projects that added `qpcpp/zephyr` to the include path need to use
`qpcpp/ports/zephyr` instead, or better, use the module as described below.


# Adding the Module to a Zephyr Application
There are two ways to make the `qpcpp` module available to a Zephyr
application:

1. **As an extra module** (used by the examples in `qpcpp/examples/zephyr`).
In the application `CMakeLists.txt`, *before* `find_package(Zephyr)`:

```cmake
set(QPCPP_DIR <path-to>/qpcpp)
list(APPEND ZEPHYR_EXTRA_MODULES ${QPCPP_DIR})
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
```

2. **As a project in your west manifest** (`west.yml`), for example:

```yaml
manifest:
  remotes:
    - name: quantum-leaps
      url-base: https://github.com/QuantumLeaps
  projects:
    - name: qpcpp
      remote: quantum-leaps
      revision: v8.2.0
      path: modules/lib/qpcpp
```

followed by `west update`. In this case, do NOT also add qpcpp
to `ZEPHYR_EXTRA_MODULES`.


# Configuring the QPCPP Zephyr Module
The module is enabled in the application `prj.conf`:

```ini
CONFIG_QPCPP=y
```

The other Kconfig options of the module are build switches:

| Kconfig option      | Effect                                   | Default |
|---------------------|------------------------------------------|---------|
| `CONFIG_QPCPP_IDLE` | defines `QF_IDLE` (QF idle loop)         | n |
| `CONFIG_QPCPP_QSPY` | defines `Q_SPY` and adds the QS sources (selects `CONFIG_QPCPP_IDLE`) | n |

## QP/C++ Configuration (qp_config.hpp)
As in all other QP/C++ ports, the application provides the QP/C++
configuration file `qp_config.hpp` (see `qpcpp/templates/qp_config.hpp`)
and adds its directory to the include path in the application `CMakeLists.txt`:

```cmake
zephyr_include_directories(src)
```

The Zephyr Kconfig options (`CONFIG_...`) are available in `qp_config.hpp`,
because Zephyr includes the generated `autoconf.h` in every compilation.
Therefore, `qp_config.hpp` can derive the QP/C++ settings from the Zephyr
configuration instead of duplicating it. For example, the examples use:

```cpp
#define QF_MAX_ACTIVE  (CONFIG_NUM_PREEMPT_PRIORITIES - 1)
```

# QF Idle Loop
With `CONFIG_QPCPP_IDLE=y` (always set with `CONFIG_QPCPP_QSPY=y`), `QP::QF::run()`
lowers the priority of the main thread to the lowest preemptive Zephyr
priority and calls the application callback `QP::QF::onIdle()` in a loop.
No Active Object may use that Zephyr priority, which
`QF_MAX_ACTIVE` defined as `(CONFIG_NUM_PREEMPT_PRIORITIES - 1)` guarantees
(and `QP::QActive::start()` checks).


# Activating QSPY Software Tracing
The QP/C++ Zephyr Module supports the
[QSPY Software Tracing](https://www.state-machine.com/qtools/qpspy.html).
To build the "QSPY" configuration, set `CONFIG_QPCPP_QSPY=y`, either in the
`prj.conf` file or in the command-line for the build. For example:

```bash
west build -b nucleo_h743zi -- -DCONFIG_QPCPP_QSPY=y
```

The application must provide the QS callbacks (`QP::QS::onStartup()`,
`QP::QS::onFlush()`, `QP::QS::onGetTime()`, `QP::QS::onReset()`, `QP::QS::onCommand()`) and
`QP::QF::onIdle()`, which outputs the trace data (see the examples in
`qpcpp/examples/zephyr`).


# SMP Note
The port supports Zephyr SMP (`CONFIG_SMP`), for example on the dual-core
ESP32 (see `examples/zephyr/dpp`, board `esp32_devkitc/esp32/procpu`):

- The QF critical section uses a Zephyr spinlock (`k_spin_lock()`), which
  is safe on SMP.
- The AO threads created before `QP::QF::run()` are created suspended and are
  started in `QP::QF::run()`, so that no AO runs before the framework is started,
  also on the other CPU(s).
- The QF scheduler lock uses `k_sched_lock()`, which on SMP prevents
  preemption only on the calling CPU (see NOTE2 in `qp_port.hpp`). Therefore,
  when an event is published, a subscriber on another CPU can start
  processing it before all subscribers have received it. The event itself
  is safe (it is recycled only after the publisher and all subscribers are
  done with it).
- AO threads need larger stacks on SMP and on CPUs other than single-core
  Cortex-M. Measured with the Zephyr thread analyzer for the DPP example
  (QEMU): up to 600 bytes on RISC-V 32-bit SMP, 676 bytes on Xtensa,
  1056 bytes on Cortex-A53 (64-bit) SMP. The examples use 2048 bytes there
  and 512 bytes on single-core Cortex-M.
