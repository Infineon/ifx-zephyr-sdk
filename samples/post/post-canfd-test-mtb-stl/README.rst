..
   SPDX-FileCopyrightText: Copyright (c) 2026 Infineon Technologies AG,
   SPDX-FileCopyrightText: or an affiliate of Infineon Technologies AG. All rights reserved.

   SPDX-License-Identifier: Apache-2.0

CAN FD MTB-STL POST sample
#########################

This sample runs the unchanged vendor CAN FD test at boot, then checks the
handoff with a separate 64-byte FD/BRS internal-loopback frame through the
Zephyr CAN API. It verifies the returned identifier, flags, length and all
64 payload bytes. The channel is stopped after the application check.

Board configurations
********************

* KIT_PSC3M5_EVK: ``kit_psc3m5_evk``
* KIT_PSC3M6_EVAL: ``kit_psc3m6_eval/psc3m6ges3ahq1``

Both use CAN channel 1 and the board's default pins and clock.
Only the channel has ``zephyr,deferred-init``; its parent controller initializes
normally. No jumper or bus peer is required. Keep the external CAN bus
disconnected for this demonstration. Internal loopback does not validate the
transceiver or physical bus.

The submitted prototype was hardware-tested only on PSC3M5, channel 1.
The adapted wrapper and PSC3M6 configuration still require on-board validation.

Build and run
*************

From the configured west workspace, with the Python environment activated:

.. code-block:: console

   west build -b kit_psc3m5_evk -d build-post-canfd ifx-zephyr-sdk/samples/post/post-canfd-test-mtb-stl
   west flash -d build-post-canfd

For PSC3M6:

.. code-block:: console

   west build -b kit_psc3m6_eval/psc3m6ges3ahq1 -d build-post-canfd-m6 ifx-zephyr-sdk/samples/post/post-canfd-test-mtb-stl
   west flash -d build-post-canfd-m6

Use the KitProg3 UART at 115200 baud. Expected success markers:

.. code-block:: text

   Running test: mtb_stl_canfd
   CAN FD POST handoff complete: Zephyr driver ready
   POST summary: 1 passed, 0 failed, 0 skipped
   Zephyr CAN FD handoff check: PASS (64-byte FD/BRS loopback)

This dedicated sample registers one test, not the 14 tests in the combined
prototype image. The vendor test blocks boot for about two seconds.
The application check is separate from the POST count; both success markers
are required. ``post list`` and ``post status`` show the stored boot result.
``post run`` cannot repeat CAN FD POST.

Integration into the core sample
*******************************

Add ``CONFIG_CAN=y`` and ``CONFIG_POST_MTB_STL_CANFD=y`` to the selected board
configuration. Add the following inside its existing ``mtb_stl`` node:

.. code-block:: devicetree

   canfd_test: canfd_test {
       canfd = <&can1>;
       canfd-nominal-bitrate = <5 10 5 4>;
       canfd-data-bitrate = <2 23 8 4>;
   };

Add ``&can1 { zephyr,deferred-init; };`` outside the root node.
The wrapper itself does not require ``CONFIG_CAN_FD_MODE``; enable it when the
application will send FD frames through Zephyr, as this dedicated sample does.
Enabling ``CONFIG_POST_MTB_STL_CANFD`` makes the STL module compile the
appropriate CAN FD PDL source for PSC3M5 or PSC3M6 from the existing Infineon
HAL checkout. No additional PDL option or Zephyr build-glue change is required.

The dedicated sample does not enable startup-register checking or provisioning.
If combining it with the core sample, provision ``stl_startup save`` from the
same image and reset. A nonblank reference is never overwritten. Erasing an old
reference requires the board's documented erase procedure and destroys stored
data; preserve anything needed before erasing and reflashing. CAN runs before
the startup check, but later peripheral wrappers can still change its inputs.

See the
`CAN FD wrapper contract <../../../../modules/lib/ifx-zephyr-stl/zephyr-adaptation-layer/post/canfd/README.rst>`_
for ownership, failure recovery and timing limits. No vendor STL or shared
M_CAN driver changes are needed. This is boot-only coverage, not runtime
diagnostics or safety certification.
