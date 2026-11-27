Changelog
=========

All notable changes to this project will be documented in this file.

This project adheres to `Semantic Versioning
<https://semver.org/spec/v2.0.0.html>`_.

0.4.0-b.1 (2026-11-27)
-----------------------

.. warning::

   This is a pre-release (Beta) for evaluation only. It is not for
   production use, and the API may change without notice.

This is the first public release of DataX-RT Framework. It supports the
Analog Devices MAX32690 and the Alif Ensemble E8 DevKit, in addition to
Linux/POSIX hosts on x86_64 and aarch64.

Added
~~~~~

- C++20 signal-processing pipelines composed of ordered chains and reusable
  nodes, with reference-counted buffers shared between adjacent nodes.
- Portable runtime APIs for Linux/POSIX, Zephyr RTOS, and bare-metal/no-OS,
  with cooperative, thread-per-task, and Zephyr work-queue executors.
- Chain lifecycle control for loading, starting, pausing, resuming, stopping,
  and unloading processing, with initial and runtime node parameters.
- Automatic partitioning of chains across hosts, with in-process links, a
  separate shared-memory link, and StreamLink over UART/TCP with CRC and
  credit-based flow control.
- Processing nodes for gain, biquad and band-pass filtering, counters, and
  sine-wave generation and FFT, with SPI, I2C, UART, and AD7124 acquisition
  modules on supported platforms.
- IIO source and sink nodes, a server backed by the no-OS IIO stack, and
  attributes for inspecting and controlling chains and node parameters.
- External algorithm nodes for user-supplied or Simulink-generated code,
  including block input/output processing and a Conv1D integration example
  that builds for the host and for a Cortex-M55 core with Zephyr.
- The ``datax-rt`` CLI for creating projects, inspecting components,
  validating component and signal-chain YAML, and generating multi-target C++
  applications, CMake files, CIM integration, and Zephyr devicetree overlays.
  Port and link descriptors let the generator wire message links between
  targets.
- ATL, a C++20 library with no ``std::`` dependencies, including containers,
  smart pointers, ``Option``, and ``Function`` for RTOS and bare-metal use.
- Extension packages that contribute component descriptors, CMake modules,
  targets, board files, and documentation without modifying framework core.
- A Code in Motion (CIM) workspace manifest with pinned dependencies,
  toolchains, and Python setup, plus activation and example build, flash,
  run, and test commands.
- MAX32690 support on the APARD32690 board, with a no-OS AD7124 acquisition
  example and a Zephyr IIO pipeline example.
- Alif Ensemble E8 DevKit support, with Zephyr on the RTSS-HE and RTSS-HP
  Cortex-M55 cores and Linux on the Cortex-A32 application cores. Examples
  cover Cortex-M55 multi-core chains, chains between Linux and Zephyr, and
  the Conv1D node on the RTSS-HE core.
- An ``alif`` package with Ensemble E8 DevKit examples that capture the PDM
  microphones and stream OV5675 camera frames over Ethernet.
- Runnable host POSIX examples that need no hardware.
- Optional profiling instrumentation and a Zephyr pipeline shell for
  inspecting and controlling running applications.
- CMake module registration, unit and virtual-platform tests, and
  Sphinx/Doxygen documentation.
- Getting-started tutorials, architecture explanations, CLI and YAML
  references, and guides for custom nodes and external algorithms.

