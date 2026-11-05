POST Comparator MTB-STL Sample
##############################

Overview
********

This sample enables ``CONFIG_POST_MTB_STL_COMPARATOR`` and reports the LPCOMP
self-test results using ``post_get_summary()`` in ``main()`` after boot POST.

Hardware Setup
**************

Use ``kit_psc3m5_evk`` or ``kit_psc3m6_eval`` with the MTB-STL module available
in the west workspace. Both overlays select LPCOMP0 channel 0 with direct
positive input P8.0 and negative input P8.1, not the HPPASS CSG comparator.

These assignments are in each board's overlay, not fixed in the C wrapper:

.. code-block:: devicetree

   comparator_test: comparator_test {
       comparator = <&lpcomp0_0>;
       input-gpios = <&gpio_prt8 0 GPIO_ACTIVE_HIGH>,
                     <&gpio_prt8 1 GPIO_ACTIVE_HIGH>;
       stimulus-gpios = <&gpio_prt8 2 GPIO_ACTIVE_HIGH>,
                        <&gpio_prt8 3 GPIO_ACTIVE_HIGH>;
   };

``input-gpios`` lists V+ then V-; ``stimulus-gpios`` lists A then B.
The output GPIOs can be moved to other available pins by updating the overlay
and wiring. Input GPIOs must match the selected comparator's dedicated pins:
channel 0 uses P8.0/P8.1; channel 1 uses P8.2/P8.3. Selecting arbitrary GPIOs
in devicetree does not route them into LPCOMP. If changing channels, enable
the selected channel and reserve four distinct pins without other clients.

Wire three equal 10-kohm resistors (1% recommended) as follows:

.. code-block:: text

   P8.2 (A) -- 10k --+-- 10k --+-- 10k -- P8.3 (B)
                    |        |
                 P8.0 V+  P8.1 V-

.. list-table:: Pin connections
   :header-rows: 1

   * - Function
     - MCU pin
     - PSC3M5 EVK
     - PSC3M6 EVAL
   * - Comparator positive input
     - P8.0
     - J5.19
     - J20.15
   * - Comparator negative input
     - P8.1
     - J5.13
     - J20.13
   * - Divider endpoint A (output)
     - P8.2
     - J5.15
     - J20.19
   * - Divider endpoint B (output)
     - P8.3
     - J5.17
     - J20.17

.. warning::

   Power off before rewiring. If reusing the old VDDA-to-GND divider,
   disconnect both supply endpoints first. Connect them to P8.2/P8.3
   instead. Do not connect these GPIO outputs directly to VDDA, GND, 5 V,
   or another active source. Keep the four pins free of other loads,
   shields, trace connections, and peripheral clients.

Both kits use 3.3 V I/O. With A LOW and B HIGH, V+ is approximately 1.1 V
and V- 2.2 V, so the expected result is LOW. Software then drives A HIGH
and B LOW, giving V+ approximately 2.2 V and V- 1.1 V, and expects HIGH.
No manual wire swapping or reset between the two checks is needed.

The M6 connector mapping is from Table 3 of the `KIT_PSC3M6_EVAL user guide
<https://www.infineon.com/assets/row/public/documents/non-assigned/44/infineon-kit-psc3m6-eval-user-guide-usermanual-en.pdf>`_.
Use the board's default GPIO routing for P8.0-P8.3, not SPI/trace rework.
M5 connector locations are documented in the `KIT_PSC3M5_EVK user guide
<https://www.infineon.com/assets/row/public/documents/30/44/infineon-kit-psc3m5-evk-ug-usermanual-en.pdf>`_.
Connect the serial console before resetting to capture both checks.

Coverage and Resource Ownership
********************************

``mtb_stl_comparator`` runs at boot without runtime permission. Enabling
``CONFIG_POST_MTB_STL_COMPARATOR`` always checks both states; no additional
test-mode option is needed. The required ``comparator_test`` /
``comparator`` configuration selects the channel, ``input-gpios`` describes
its inputs, and ``stimulus-gpios`` selects the divider endpoints.
It configures the comparator inputs as analog high-Z and waits 1 ms after
each polarity change before the vendor comparison. PASS requires LOW and
HIGH in that order in one execution; stuck-HIGH and stuck-LOW outputs fail.
There is no single-state test. AMUX input swapping is not used.

An unready comparator or wrong comparator result produces FAIL. GPIO setup,
write, or release errors produce ERROR. After setup starts, cleanup attempts
to release both stimulus outputs to high-Z on every exit, with failures reported.
Inputs remain analog high-Z; previous pin configuration is not restored.
Reserve all four pins and the selected LPCOMP channel for this test.
The supplied overlays disable channel 1 because P8.2/P8.3 are its input pins.
Before normal use, restore
application pin configuration and stimulus; correct errors and reset rather
than proceeding after failed cleanup.

Hardware verification of this new resistor setup is required on each board.
This is a two-state functional test, not threshold, hysteresis, propagation
delay or guaranteed open-wire coverage. Disconnected inputs float and may
produce unpredictable results; never use an unwired PASS as validation.

See the `analog test contract
<../../../../modules/lib/ifx-zephyr-stl/zephyr-adaptation-layer/post/analog/README.rst>`_
for details
(standard west workspace layout).

Building and Running
********************

From the west workspace root:

.. code-block:: shell

   west build -b kit_psc3m5_evk -d build-post-comparator \
     ifx-zephyr-sdk/samples/post/post-comparator-test-mtb-stl
   west flash -d build-post-comparator

For PSC3M6:

.. code-block:: shell

   west build -b kit_psc3m6_eval/psc3m6ges3ahq1 -d build-post-comparator-m6 \
     ifx-zephyr-sdk/samples/post/post-comparator-test-mtb-stl
   west flash -d build-post-comparator-m6

Results
*******

With the divider connected correctly, the wrapper verifies both states and
the application prints the boot summary without rerunning the tests:

.. code-block:: console

   ... LPCOMP LOW output verified
   ... LPCOMP HIGH output verified
   POST summary: 1 passed, 0 failed, 0 skipped

Twister scenario ``sample.post.mtb_stl.comparator`` covers both boards and
requires the LOW and HIGH verification messages in order, followed by a
summary with at least one passed test, zero failures (including errors),
and zero skips. It needs the wired divider. A startup banner or summary alone
does not pass. Use ``post list`` and ``post status`` to inspect individual results.
FAIL and ERROR both count as failures. ``post run`` cannot rerun this wrapper;
use a controlled new boot after correcting the wiring or configuration.
