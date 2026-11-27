.. doc-type: explanation; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _atl:

Analog Template Library (ATL)
=============================

.. description::

   Why the framework ships its own standard-library-like types, what the
   POSIX build rejects, and what ATL trades away.

Why does framework code use ``atl::`` types instead of ``std::``? ATL provides
the framework's standard-library-like types so that the same code builds on
every :term:`target` without depending on the C++ standard library. Framework
code uses ATL equivalents rather than ``std::``. This page explains the reason
and the costs; the coding conventions are in
:doc:`../reference/coding-standards`.

Why Not ``std::``
-----------------

The same code has to build on Linux, on Zephyr and on bare metal, and on some
of those targets the C++ standard library is not there. Rather than write
code that works only where the library exists, the framework gives every
target the same small set of types. For POSIX builds the build enforces that
choice: ``cmake/modules/toolchain.cmake`` adds ``-nostdinc++ -fno-rtti
-fno-exceptions`` (and ``-ffreestanding`` with GCC), which removes the C++
standard library headers, so accidental use of ``std::`` fails to compile on
the host instead of failing later on another target. The flags are a default
that an application can replace with ``DXRT_POSIX_CXX_FLAGS``. The build files
set no such flags for the other platforms; there the rule is a coding
convention.

.. mermaid::

   flowchart LR
      Code["Framework code<br/>uses atl::"]
      Flags["POSIX flags:<br/>-nostdinc++<br/>-fno-rtti<br/>-fno-exceptions"]
      Host["std:: use fails<br/>to compile"]

      Code --> Flags
      Flags --> Host

      style Code fill:#90EE90,stroke:#333,color:#000
      style Flags fill:#FFE4B5,stroke:#333,color:#000
      style Host fill:#DDA0DD,stroke:#333,color:#000

What Dropping std:: Costs
-------------------------

Code without the standard library, exceptions and RTTI has no standard
containers, so the framework supplies what it needs. Error handling uses
``atl::Option<T>`` (``Some(value)`` or ``None``) rather than exceptions; its
``map()`` and ``get_or()`` operations are preferred over checking ``is_some()``
and then calling ``get_unsafe()``. Checks use the framework's own ``assert``
and ``always_assert``. A failed ``always_assert`` always aborts; ``assert``
aborts too, except in builds that define ``NDEBUG``, where it compiles away.
The framework also takes on the work of maintaining containers, smart pointers
and utilities that the standard library would otherwise provide.

What ATL Trades Away
--------------------

ATL is not a drop-in replacement for the standard library, and the types do not
promise everything their ``std::`` counterparts do. For example, ``Map<K, V>``
is a sorted map over an array of pointers to individually allocated nodes. It
keeps pointers and references to elements valid across insertions and
erasures, but does not keep iterators valid, because full iterator stability
would need a tree or linked structure and a much larger rewrite. Code written
against ATL follows the ATL contract, not the standard one.

What ATL Provides
-----------------

ATL is a set of headers under ``lib/atl/`` in the ``atl::`` namespace:

* smart pointers (``UniquePtr<T>``, and ``RcPtr<T>`` for non-atomic reference
  counting);
* containers (``Vector<T>``, ``Array<T, N>``, ``String``, ``StringView``,
  sorted ``Map<K, V>`` and ``Set<T>``, ``Queue<T>``);
* ``Option<T>``;
* utilities (``move()``, ``forward<T>()``, ``swap()``, ``Span<T>``,
  ``Function<R(Args...)>``, type traits and concepts).

The source headers under ``lib/atl/`` document each type.

Related
-------

* :doc:`../reference/coding-standards`: the error-handling and naming
  conventions that apply to framework code.
* :doc:`platform-abstraction`: how the same ATL-only code reaches
  platform primitives.
* :doc:`repository-layout`: where ``lib/atl/`` sits in the source tree.
* :doc:`../developer-guide/framework-development`: contributor build
  instructions.
