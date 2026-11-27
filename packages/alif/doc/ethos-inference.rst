.. doc-type: how-to; audience: app-developer

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _alif-ethos-inference:

Ethos-U Inference (Neural Networks on the RTSS Cores)
=====================================================

The ``alif::ethos_inference`` module runs a neural network on the Ethos-U55
NPU of an Ensemble E8 RTSS core, exposed to a pipeline as an ordinary
``EthosInferenceNode``. You supply an int8 ``.tflite`` model. The build
compiles it for the NPU with Vela and links it into the image, or leaves it in
MRAM for the NPU to read in place.

The :ref:`e8_mic_vad_kws <alif-example-e8-mic-vad-kws>` example is the worked
example throughout: a small model on the RTSS-HE, a larger one on the RTSS-HP.

.. contents:: On this page
   :local:
   :depth: 1

At a glance
-----------

.. list-table::
   :widths: 30 70
   :stub-columns: 1

   * - You need
     - An activated workspace (it provides Vela and the west modules) and an
       int8 ``.tflite`` model with one input and one output tensor.
   * - You add
     - Three Kconfig options, one devicetree include, and two lines in the
       app's ``CMakeLists.txt``: the module link and an
       ``alif_ethos_models()`` call.
   * - You end up with
     - A node that takes the model's input tensor bytes and outputs its
       output tensor bytes, one block per inference.

Set up the application
----------------------

Enable TFLM and the NPU driver in ``prj.conf``:

.. code-block:: kconfig

   CONFIG_TENSORFLOW_LITE_MICRO=y
   CONFIG_ETHOS_U=y

The two cores have different NPUs, so set the size per board in
``boards/<board>.conf``:

.. list-table::
   :widths: 20 40 40
   :header-rows: 1

   * - Core
     - Kconfig
     - Vela accelerator
   * - RTSS-HE
     - ``CONFIG_ETHOS_U55_128=y``
     - ``ethos-u55-128``
   * - RTSS-HP
     - ``CONFIG_ETHOS_U55_256=y``
     - ``ethos-u55-256``

Upstream Zephyr has no devicetree node for the NPU. Add it in
``app.overlay``:

.. code-block:: devicetree

   #include <alif/ensemble_e8_rtss_npu.dtsi>

Link the module in ``CMakeLists.txt``:

.. code-block:: cmake

   target_link_libraries(app PRIVATE alif::ethos_inference)

The NPU driver and TFLM come from the ``hal_ethos_u`` and ``tflite-micro``
west projects, which the workspace manifest
(:dxrt-source-file:`zephyr/west.yml <zephyr/west.yml>`) already pulls in.
``tflite-micro`` is in Zephyr's ``optional`` group, which the manifest
enables.

Build the models in
-------------------

``alif_ethos_models()`` compiles the models for this core's NPU and builds
them into the app. Call it once per image, with the accelerator from the table
above:

.. code-block:: cmake

   alif_ethos_models(ACCELERATOR <config> MODELS <name>[@<MRAM address>]...
                     [CPU_OPS <operator>...])

``e8_mic_vad_kws`` calls it once for each core:

.. code-block:: cmake

   # RTSS-HE: the model goes into the image
   alif_ethos_models(ACCELERATOR ethos-u55-128 MODELS kws_micronet_s)
   # RTSS-HP: the model stays in MRAM
   alif_ethos_models(ACCELERATOR ethos-u55-256 MODELS kws_micronet_m@0x80400000)

For each model, the build:

* reads ``<name>.tflite`` from ``DXRT_ETHOS_MODEL_DIR``;
* runs Vela on it at build time, with the system config
  ``Ethos_U55_High_End_Embedded`` and the memory mode ``Shared_Sram``. The
  output and ``vela.log`` go to ``<build>/ethos/<name>/``;
* generates the ``ETHOS_MODELS`` table the node looks its model up in, with
  a tensor arena for each model. The arena is Vela's reported SRAM use times
  1.25, plus 16 KiB.

Vela comes from the workspace's Python environment. See
:doc:`environment-variables` to use another one.

Choose where the model lives
^^^^^^^^^^^^^^^^^^^^^^^^^^^^

.. list-table::
   :widths: 25 75
   :stub-columns: 1

   * - ``<name>``
     - The model is linked into the image's read-only data. The Secure Enclave
       loads the image into the core's ITCM, so the model takes ITCM space
       next to the code.
   * - ``<name>@<address>``
     - The model stays out of the image. ``flash.sh --xip`` writes it to MRAM
       at that address and the NPU reads it in place. Use this when the model
       doesn't fit in the ITCM next to the code, as with the KWS model in
       ``e8_mic_vad_kws``.

The build writes one ``<file>@<address>`` line for each MRAM model to
``<build>/ethos/xip_images.txt``. Pick an address that is clear of the other
images in MRAM: the flash step fails when images overlap. The HE and HP
images go in the TOC package at the end of MRAM, so a low address such as the
example's ``0x80400000`` is clear of them.

Get the models
--------------

Models aren't kept in the repository. ``DXRT_ETHOS_MODEL_DIR`` names the
directory that holds them. It defaults to ``$WORKSPACE/ethos_models``.

An example can fetch its own with ``alif_fetch_ml_zoo_model(<model>
<ML-Zoo models/ directory> <SHA-256>)``, from
:dxrt-package-source-file:`ethos_models.cmake
<modules/cmake/ethos_models.cmake>`.
It downloads ``<model>.tflite`` from Arm's ML-Zoo at a pinned commit into
``DXRT_ETHOS_MODEL_DIR``, checks the SHA-256, and reuses a file that is
already there. ``e8_mic_vad_kws`` fetches MicroNet small and medium this way
in its :dxrt-package-source-file:`CMakeLists.txt
<examples/e8_mic_vad_kws/CMakeLists.txt>`. When ``DXRT_ETHOS_MODEL_DIR`` is
empty, the example uses ``<build>/ethos_models`` instead.

For a model hosted elsewhere, ``alif_fetch_model(<model> <URL> <SHA-256>)``
does the same from any URL; pin the URL to one revision so the SHA-256 stays
valid.

To build offline, or to use your own model, put the ``.tflite`` file in that
directory yourself before configuring.

Use the node in a pipeline
--------------------------

``EthosInferenceNode`` takes one parameter, ``model``: the ``.tflite`` file
name without the extension. It must be one of the models
``alif_ethos_models()`` built into this image. Set it on the node's pipeline
entry:

.. code-block:: cpp

   {.id = NodeInference,
    .host = HostHe,
    .parameters = {{.name = "model", .value = "kws_micronet_s"}}},

Register the node in the factory of the host that runs it:

.. code-block:: cpp

   #include "alif/modules/zephyr/ethos_inference_node.hpp"

   auto factory =
       NodeFactory().add<EthosInferenceNode>(NodeInference, "Inference");

.. list-table::
   :widths: 25 75
   :stub-columns: 1

   * - Input
     - Each block fills the model's input tensor, so it must hold at least as
       many bytes. It must already be the quantized data the model expects;
       preprocessing belongs in an upstream node.
   * - Output
     - One block per inference: the model's output tensors one after the
       other, in the model's order. For a model with one output, the block is
       that output tensor. A failed inference fills no block.
   * - Model
     - One input tensor, and one or more output tensors.

When the pipeline configures the node, it logs how much of the arena the
model uses:

.. code-block:: text

   'kws_micronet_s': arena ... of ... B used

``e8_mic_vad_kws`` doesn't use the node directly. Its ``MicroNetVadNode`` and
``KwsNode`` wrap one with an MFCC front end, and pass ``model`` through.
``e8_camera``'s ``PersonDetectNode`` wraps one too, for a model with
three outputs.

Read the outputs from a wrapping node
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A node that owns an ``EthosInferenceNode`` can read the output block through
``outputs()``. It has one ``EthosTensorInfo`` per output tensor: its
``offset`` and ``bytes`` in the block, its shape (``rank`` and ``dims``) and
its quantization (``scale``, ``zero_point``; ``real(q)`` dequantizes an
element). ``input_info()`` describes the input tensor the same way. Both are
valid after a successful ``load()`` or ``configure()``. ``load()``, the first
half of ``configure()``, loads the model without an input buffer, so the owner
can size its buffer from ``input_info()`` first, as ``PersonDetectNode``
does.

Register the CPU operators
^^^^^^^^^^^^^^^^^^^^^^^^^^

``CPU_OPS`` names the TFLM reference kernels the interpreters register next
to the Ethos-U operator, by their ``MicroMutableOpResolver`` ``Add<operator>()``
names: ``Quantize`` for ``AddQuantize()``, and so on. List the operators that
Vela leaves on the CPU in your models: they are the "CPU operators" in each
``vela.log``. Each kernel takes code space whether a model uses it or not, so
list only those.

* Without ``CPU_OPS``: ``Dequantize``, ``Quantize``, ``Neg`` and
  ``L2Normalization``, the ones the audio models need. ``e8_mic_vad_kws``
  relies on this.
* ``CPU_OPS`` with no operators: the Ethos-U operator alone, for models Vela
  maps to the NPU completely. ``e8_camera`` does this to keep its image
  within the ITCM.

Up to 15 operators fit the resolver.

Flash
-----

The example's make target flashes both images and the MRAM model in one step:

.. shell::

   $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" e8_mic_vad_kws-flash

Underneath, it calls :dxrt-source-file:`flash.sh
<lib/target/alif/ae822fa0e5597ls0/ensemble_e8_dk/scripts/flash.sh>` with the
two images and one ``--xip <file>@<address>`` for each line of
``xip_images.txt``. ``flash.sh`` writes one Secure Enclave TOC package, so
both cores are flashed together every time. For your own application, copy
the flash target from the example's :dxrt-package-source-file:`cim.mk
<examples/e8_mic_vad_kws/cim.mk>`.
