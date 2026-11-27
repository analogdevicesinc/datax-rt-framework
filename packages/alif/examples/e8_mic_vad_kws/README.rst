.. doc-type: tutorial; audience: app-developer

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

E8 DevKit Voice Activity and Keyword Spotting
=============================================

This example listens on one of the Alif Ensemble E8 DevKit's microphones and
spots the keyword "yes". A speech gate runs all the time on the RTSS-HE's
Ethos-U55 NPU. When it hears speech, the RTSS-HP (the pipeline manager) taps
the microphone into a keyword spotter (KWS) on its own Ethos-U55, and stops it
again on silence.

Both run Arm's MicroNet keyword spotters from `ML-Zoo`_ (Apache-2.0, trained
on Google Speech Commands): the small one gates, the medium one spots. There
is no open voice activity model for the Ethos-U55, so the gate counts a second
of audio as speech when MicroNet-S doesn't hear ``_silence_`` and its peak is
above a level floor, because the model can read steady noise as
``_unknown_``.

.. mermaid::

   flowchart LR
       mic["Mic: 16 kHz<br/>RTSS-HP"] --> vad["MFCC + MicroNet-S<br/>RTSS-HE NPU"]
       vad --> ctrl["VAD control<br/>RTSS-HP"]
       mic -. "tap, while there is speech" .-> kws["KWS<br/>RTSS-HP NPU"]
       classDef he_host fill:#dbeafe,stroke:#2563eb,color:#172554,stroke-width:2px
       classDef hp_host fill:#d1fae5,stroke:#059669,color:#064e3b,stroke-width:2px
       class vad he_host
       class mic,ctrl,kws hp_host
       linkStyle default stroke:#64748b,stroke-width:2px

LED0 is blue while the keyword spotter listens and green when it hears the
keyword.

Requirements
------------

* An activated `workspace`_ with the Alif toolchain.
* An E8 DevKit connected through its onboard J-Link.
* The two KWS models. They aren't in the repository: on the first configure
  CMake fetches ``kws_micronet_s.tflite`` and ``kws_micronet_m.tflite`` from
  ML-Zoo at a pinned commit into ``$WORKSPACE/ethos_models``, checks their
  SHA-256, and reuses them from there. Set ``DXRT_ETHOS_MODEL_DIR`` to use
  another directory, or stage the files there yourself to build offline.

Build and Run
-------------

From any directory in the activated workspace, build the HE and HP images and
flash them with the KWS model:

.. shell::

   $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" e8_mic_vad_kws

.. tip::

   To list all available targets for this example, run:

   .. shell::

      $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" e8_mic_vad_kws-help

Both cores are always flashed together: each flash replaces the images of
every core.

.. collapsible:: Advanced: Build and flash with CMake directly

   Configure and build each core, then flash both images and the model
   listed in ``xip_images.txt``:

   .. shell::

      $E="$DATAX_RT_FRAMEWORK_ROOT/packages/alif/examples/e8_mic_vad_kws"
      $B="$DATAX_RT_FRAMEWORK_ROOT/build"
      $cmake -S "$E" -B "$B/he-e8-mic-vad-kws" -DDXRT_TARGET=ensemble_e8_dk/ae822fa0e5597ls0/rtss_he
      $cmake --build "$B/he-e8-mic-vad-kws"
      $cmake -S "$E" -B "$B/hp-e8-mic-vad-kws" -DDXRT_TARGET=ensemble_e8_dk/ae822fa0e5597ls0/rtss_hp
      $cmake --build "$B/hp-e8-mic-vad-kws"
      $"$DATAX_RT_FRAMEWORK_ROOT/lib/target/alif/ae822fa0e5597ls0/ensemble_e8_dk/scripts/flash.sh" \
          --he "$B/he-e8-mic-vad-kws/zephyr/zephyr.bin" \
          --hp "$B/hp-e8-mic-vad-kws/zephyr/zephyr.bin" \
          $(sed 's/^/--xip /' "$B/hp-e8-mic-vad-kws/ethos/xip_images.txt")

Expected Output
---------------

The console runs over SEGGER RTT. Stream the HP's with the board script and
the workspace build directory:

.. shell::

   $"$DATAX_RT_FRAMEWORK_ROOT/lib/target/alif/ae822fa0e5597ls0/ensemble_e8_dk/scripts/rtt-view.sh" "$DATAX_RT_FRAMEWORK_ROOT/build/hp-e8-mic-vad-kws"

.. collapsible:: Advanced: View the HE console

   Pass the HE build directory instead:

   .. shell::

      $"$DATAX_RT_FRAMEWORK_ROOT/lib/target/alif/ae822fa0e5597ls0/ensemble_e8_dk/scripts/rtt-view.sh" "$DATAX_RT_FRAMEWORK_ROOT/build/he-e8-mic-vad-kws"

Speak near the board, then say "yes":

.. code-block:: text

   starting the VAD chain, KWS waits for speech
   speech detected, tapping the microphone into KWS
   listening for 'yes'
   heard 'no' (0.93)
   >>> keyword 'yes' (0.98) <<<
   silence detected, KWS off

Every 16 gate results, the HP logs how many were speech and the range of
window peaks, which is what to tune ``floor_dbfs`` from.

Parameters
----------

The pipeline and its parameters are in |src/host_config.hpp|, which both
images build from. Rebuild and flash both after a change.

* ``onset_frames`` and ``hangover_frames`` (VAD control): how many 60 ms
  frames of speech turn the keyword spotter on, and of silence turn it off.
* ``floor_dbfs`` (VAD control): window peaks at or below this level are
  silence. Set it between the room's peaks and your voice's.
* ``keyword`` (KWS): one of down, go, left, no, off, on, right, stop, up and
  yes.
* ``threshold`` (KWS): the softmax score a word needs, 0.7 by default.

.. source-link-targets

.. |src/host_config.hpp| replace:: `src/host_config.hpp <src/host_config.hpp>`__
.. _ML-Zoo: https://github.com/ARM-software/ML-zoo/tree/master/models/keyword_spotting
.. _workspace: ../../../../doc/user-guide/workspace/activate-workspace.rst
