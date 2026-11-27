.. doc-type: tutorial; audience: app-developer

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

E8 DevKit OV5675 Camera with Person Detection
=============================================

This example captures frames from the OV5675 camera module on
the E8 DevKit's J16 connector and finds the people in them with a detector on
the RTSS-HP's Ethos-U55 NPU (256 MACs). It streams an RGB preview of the
frames and the detected boxes to a PC over Ethernet, where a viewer script
draws the boxes on the video:

.. mermaid::

   flowchart LR
       cam["Camera: RAW10<br/>RTSS-HP"] --> bin["Bin: 2x2 to 8-bit RGB<br/>RTSS-HP"]
       bin --> fsink["Frame sink: UDP preview<br/>RTSS-HP"]
       fsink --> det["Detector: Ethos-U55, NMS<br/>RTSS-HP"]
       det --> dsink["Detection sink: UDP boxes<br/>RTSS-HP"]
       fsink -- "Ethernet :5014" --> view["view_person.py<br/>PC"]
       dsink -- "Ethernet :5015" --> view
       classDef hp_host fill:#d1fae5,stroke:#059669,color:#064e3b,stroke-width:2px
       classDef pc_host fill:#ede9fe,stroke:#7c3aed,color:#4c1d95,stroke-width:2px
       class cam,bin,fsink,det,dsink hp_host
       class view pc_host
       linkStyle default stroke:#64748b,stroke-width:2px

The chain runs on the RTSS-HP (Cortex-M55); the other cores boot the
toolkit's stubs. Its nodes:

* ``CameraNode`` captures 1296 x 972 RAW10 frames.
* ``BayerBinNode`` bins each 2x2 Bayer quad into one RGB pixel: 648 x 486.
* ``UdpFrameSinkNode`` sends a half-size preview to the PC and passes the
  frame on.
* ``PersonDetectNode`` fits the frame into the model input (the size comes
  from the model), runs the
  model in an ``EthosInferenceNode`` it owns, keeps the candidates above the
  score threshold, removes overlapping boxes and maps the boxes back to the
  648 x 486 frame.
* A second ``UdpFrameSinkNode``, in its block mode, sends the boxes.

Requirements
------------

* An activated `workspace`_ with the Alif toolchain, and Vela, the Ethos-U
  model compiler (``ethos-u-vela`` in the framework's ``requirements.txt``).
* An E8 DevKit connected through its onboard J-Link, with the camera module on
  J16.
* An Ethernet link to a PC at ``10.0.0.148``. The board is ``10.0.0.150``;
  both addresses are set in ``prj.conf``.
* Python 3 with numpy and OpenCV on the PC, to view the detections
  (``pip install numpy opencv-python``).
* Network access on the first configure, to fetch the Alif driver sources and
  the model.

Model
-----

The example uses Synaptics' `sr100_person_detection_256x480`_ person detector,
a fully int8-quantized TensorFlow Lite model (1.2 MiB) made for Cortex-M55 +
Ethos-U55 class microcontrollers. Its model card gives its license. The model
isn't kept in this repository: the first configure downloads it at a pinned
revision and checks its SHA-256.

* Input: ``[1, 256, 480, 3]`` int8, a pixel value ``p`` (0-255) as ``p / 255``
  (scale 1/255, zero point -128).
* Outputs: 600 candidate boxes, as top-left corners ``[1, 600, 2]``,
  bottom-right corners ``[1, 600, 2]`` (x, y in input pixels) and scores
  ``[1, 600, 1]``. The graph decodes the boxes itself.

The download goes to ``DXRT_ETHOS_MODEL_DIR``, by default
``$WORKSPACE/ethos_models``, else ``<build>/ethos_models``. To build offline,
put ``person_detection_256x480.tflite`` there beforehand.

The build compiles the model with Vela for the Ethos-U55-256 and writes the
result and Vela's report to ``ethos/person_detection_256x480/`` in the build
directory. Every operator runs on the NPU (``CPU operators = 0`` in
``vela.log``), so the image registers no CPU kernels: ``CPU_OPS`` with no
operators in ``CMakeLists.txt``.

Build and Run
-------------

From any directory in the activated workspace, build and flash the HP image
and the model:

.. shell::

   $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" e8_camera

.. tip::

   To list all available targets for this example, run:

   .. shell::

      $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" e8_camera-help

The flash step writes the HP image and the model, at MRAM ``0x80400000``,
through the Secure Enclave. The A32 and HE cores boot the toolkit's stubs.

.. collapsible:: Advanced: Build and flash with CMake directly

   From the example directory, build, then flash the image and the model
   listed in ``xip_images.txt``. Don't use the ``dxrt_flash`` target: it
   writes the image only, and each flash replaces the whole package, so the
   model would be left out.

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_ROOT/packages/alif/examples/e8_camera"
      $cmake -S . -B build
      $cmake --build build
      $"$DATAX_RT_FRAMEWORK_ROOT/lib/target/alif/ae822fa0e5597ls0/ensemble_e8_dk/scripts/flash.sh" \
          --hp build/zephyr/zephyr.bin \
          $(sed 's/^/--xip /' build/ethos/xip_images.txt)

Expected Output
---------------

The console runs over SEGGER RTT. Stream it with the board script and the
workspace build directory:

.. shell::

   $"$DATAX_RT_FRAMEWORK_ROOT/lib/target/alif/ae822fa0e5597ls0/ensemble_e8_dk/scripts/rtt-view.sh" "$DATAX_RT_FRAMEWORK_ROOT/build/hp-e8-camera"

.. collapsible:: Advanced: View the direct-CMake build

   When you used the Advanced CMake route, pass its local ``build`` directory
   from the example directory:

   .. shell::

      $"$DATAX_RT_FRAMEWORK_ROOT/lib/target/alif/ae822fa0e5597ls0/ensemble_e8_dk/scripts/rtt-view.sh" build

The log starts with ``Hello E8 Camera``. When the chain starts, the detector
logs the model's three outputs (shape, scale and zero point) and the tensor
arena it uses. Once the Ethernet link is up, the two sinks log
``streaming from udp port 5000 to 10.0.0.148:5014`` and
``streaming from udp port 5001 to 10.0.0.148:5015``.

View the Detections
-------------------

On the PC, from the example directory, |scripts/view_person.py| receives both
streams and shows the preview with the boxes drawn on it, and the frame rate:

.. shell::

   $python3 scripts/view_person.py

Allow UDP 5014 and 5015 in the PC's firewall.
Make sure the WSL2's configuration is mirrored for this to work.
Otherwise this can be tested from the Windows Command Prompt.

|scripts/view_camera.py| shows the preview alone with ``ffplay`` (part of
FFmpeg). Its ``--rgb`` option reorders the colour planes for ffplay's
``gbrp`` format:

.. shell::

   $python3 scripts/view_camera.py --rgb --size 324x243 | ffplay -f rawvideo -pixel_format gbrp -video_size 324x243 -framerate 30 -fflags nobuffer -

The viewer listens on the PC address ``10.0.0.148`` by default. If the board's
peer address is different, set ``--bind-address`` to that local IPv4 address.
Binding to one address does not authenticate senders; use a trusted network
and restrict UDP access in the PC's firewall.

The preview is the way to check the Bayer ``pattern`` and the white-balance
gains (see `Parameters`_): with a red object in view, it should look red.

UDP Streams
-----------

The board sends to the peer address in ``prj.conf``. All values are
little-endian ``uint16``.

Preview frames, from port 5000 to port 5014

Detections, from port 5001 to port 5015

The detections numbered N belong to preview frame N: both sinks number every
frame, including those dropped while the link was down, and a failed
inference sends a count of 0.

Pipeline Shell
--------------

The board runs the `pipeline shell <pipeline-shell-guide_>`__ over telnet, on
port 23. Connect from the PC while the video streams:

.. shell::

   $telnet 10.0.0.150

``dxrt chains CameraChain paused`` freezes the video and
``dxrt chains CameraChain running`` resumes it. ``dxrt nodes`` lists the
nodes. The shell has no login, so only use it on a trusted network.

Parameters
----------

The pipeline is in |src/host_config.hpp|:

* ``Bin``: ``format`` (``rgb``, or ``grey``), ``pattern``, the Bayer order of
  the camera mode (the colours of a 2x2 quad's top-left, top-right,
  bottom-left and bottom-right pixels), and ``gain_r``, ``gain_g`` and
  ``gain_b``, the white-balance gains. Raw sensor data is greenish, so red and
  blue usually need gains above 1.
* ``FrameSink``: ``forward`` (passes the frame on to the detector) and
  ``scale`` (the preview's size divisor; 1 sends the full 648 x 486 frame).
* ``Detector``: ``model`` (the model's file name without ``.tflite``),
  ``threshold`` (lowest score kept, 0-1), ``iou`` (overlap above which the
  lower-scoring of two boxes goes) and ``max_detections``; ``threshold`` and
  ``iou`` can also be set at run time. The frame size comes from the input,
  the model input's size and quantization from the model.
* ``DetectionSink``: ``mode`` (``block``) and the UDP ports.

The board and PC addresses are the ``CONFIG_NET_CONFIG_*`` options in
``prj.conf``.

.. source-link-targets

.. _sr100_person_detection_256x480: https://huggingface.co/Synaptics/sr100_person_detection_256x480
.. |src/host_config.hpp| replace:: `src/host_config.hpp <src/host_config.hpp>`__
.. |scripts/view_camera.py| replace:: `scripts/view_camera.py <scripts/view_camera.py>`__
.. |scripts/view_person.py| replace:: `scripts/view_person.py <scripts/view_person.py>`__
.. |Ethos-U inference| replace:: `Ethos-U inference <../../doc/ethos-inference.rst>`__
.. _workspace: ../../../../doc/user-guide/workspace/activate-workspace.rst
.. _pipeline-shell-guide: ../../../../doc/user-guide/pipeline-shell.rst
