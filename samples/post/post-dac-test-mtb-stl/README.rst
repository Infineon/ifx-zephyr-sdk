POST DAC MTB-STL Sample
#######################

Overview
********

This sample enables ``CONFIG_POST_MTB_STL_DAC`` and reports the DAC self-test
results using ``post_get_summary()`` in ``main()`` after boot POST.
PSC3M5 tests a CSG DAC slice; PSC3M6 tests standalone R2R DAC0 and DAC1.

Hardware Setup
**************

Use ``kit_psc3m5_evk`` or ``kit_psc3m6_eval/psc3m6ges3ahq1`` with the MTB-STL
module available in the west workspace.

PSC3M5
======

The test routes HPPASS CSG0 DAC slice 0 internally to ADC0 channel 13 and checks
zero, midpoint, and full-scale DAC values. No external DAC-to-ADC jumper is
needed. The overlay configures the ADC channel and DAC trigger routing.
Connect the board's serial console before resetting it to capture boot results.

PSC3M6
======

Use an ``ifx-zephyr-stl`` revision with PSC3M6 standalone DAC POST support,
and a Zephyr revision with the ``infineon,hppass-dac-v3`` standalone DAC driver,
DAC0/DAC1 devicetree nodes, and the MFD startup change for DAC-only use.
The wrapper also accepts the earlier ``infineon,hppass-dac`` compatible.
CSG DAC driver support alone is not sufficient.

The vendor test reads DAC0 through AN_A5 / SAR channel 5 and DAC1 through
AN_B5 / SAR channel 18. No external DAC-to-ADC jumper is required by this
configuration. Keep both analog output pads free from external drivers,
loads, and shields during the test. Capture the serial console from reset.
Use the board's default 180 MHz clock setup expected by the vendor template.

The overlay lists ``dacs = <&dac0 &dac1>`` in ``dac_test`` and defers the
HPPASS parent and both DAC drivers. The normal ADC and CSG devices are
disabled: the vendor function configures the SAR directly and resets all
of HPPASS. Do not combine this sample with another HPPASS test or user.
The board configuration also disables ``CONFIG_ADC`` and shared interrupts;
the test polls vendor results with the HPPASS IRQs disabled.
It explicitly enables ``CONFIG_MFD`` so the HPPASS parent and standalone
DAC self-test remain available without relying on the ADC to enable MFD.

Coverage and Recovery
*********************

Both paths run at boot without runtime permission and measure the combined
DAC/reference/ADC path, not independent absolute DAC accuracy.

PSC3M5
======

DAC codes 0, 511, and 1023 are checked against ADC results 0, 2047, and 4095 with
+/-50 ADC-count tolerance. All three must succeed for PASS. Device, routing,
setup, prime-read, or vendor-check failures produce FAIL.

Reserve CSG0 DAC slice 0, ADC0 channel 13, SAR group 0, the internal route,
and firmware triggers 0 and 1. These resources overlap the PSC3M5 ADC sample.
Do not combine the samples or run other ADC/DAC/routing clients concurrently
without an explicit ownership plan.

The wrapper leaves the internal DAC-to-ADC route configured, including on
early failures after routing. Although the vendor vector sequence stops the
DAC, the wrapper does not restore the previous DAC mode/trigger configuration
or ADC sequence, and does not guarantee complete cleanup on every failure.
Quiesce the shared path, disconnect test routing, and restore runtime
configuration before reuse. There is no driver-access guard
for this HPPASS wrapper and no automatic recovery in the sample.

``CONFIG_POST_MTB_STL_TEST_TIMEOUT_MS`` is not an overall deadline for this
DAC test. The vendor routine has its own guards and an SAR-busy wait without
a wrapper deadline.

PSC3M6
======

The test runs at POST_KERNEL before the MFD's APPLICATION startup hook.
It checks codes 1365 and 2730 on each standalone DAC against SAR results
1365 and 2730, with +/-100 ADC-count tolerance. All four checks must pass.
The CSG DACs are not selected by this test; the separate ADC sample
exercises a CSG DAC slice as stimulus, not as a dedicated CSG DAC test.

Ready drivers, active HPPASS hardware, or enabled HPPASS IRQs cause ERROR
before test setup. Each vendor call is followed by cleanup, including on
FAIL: clear the test's firmware trigger levels (TR0/TR1), wait up to 1 ms
for activity to stop, disable both DAC buffers, reset HPPASS, clear pending
IRQs, and check shutdown. A cleanup timeout/error prevents handoff;
reset before reuse. This timeout cannot interrupt a
vendor function that does not return.
On a shutdown timeout, ``DAC POST activity`` reports the AC running flag
and SAR/DAC0/DAC1 busy flags sampled after the wait; 1 means active.
The cleanup error also identifies the DAC, code, and vendor status
(0 means the voltage check passed, not that cleanup succeeded).

The vendor source remains unchanged. Its M6 DAC configuration uses firmware
LEVEL triggers for SAR despite PSC3M6 documenting those triggers as CSG-only.
The wrapper releases the asserted levels after the vendor call; it does not
correct that measurement configuration. This vendor limitation remains open.

Only PASS and successful cleanup initialize the HPPASS parent followed by
DAC0 and DAC1. Applications must still call ``dac_channel_setup()`` before
writing outputs. Handoff errors produce ERROR and do not roll back earlier
successful driver initializations. Check the POST result and device
readiness before allowing normal clients to use HPPASS.
After a test failure the deferred parent remains uninitialized, so its
APPLICATION startup hook may log that HPPASS is not ready.

The new M6 path requires hardware validation; a build or host regression
PASS alone does not establish analog performance or diagnostic coverage.

See the `analog test contract
<../../../../modules/lib/ifx-zephyr-stl/zephyr-adaptation-layer/post/analog/README.rst>`_
for full details
(standard west workspace layout).

Building and Running
********************

From the west workspace root:

.. code-block:: shell

   west build -b kit_psc3m5_evk -d build-post-dac \
     ifx-zephyr-sdk/samples/post/post-dac-test-mtb-stl
   west flash -d build-post-dac

For PSC3M6:

.. code-block:: shell

   west build -b kit_psc3m6_eval/psc3m6ges3ahq1 -d build-post-dac-m6 \
     ifx-zephyr-sdk/samples/post/post-dac-test-mtb-stl
   west flash -d build-post-dac-m6

Results
*******

The application prints the boot summary without rerunning the tests:

.. code-block:: console

   POST summary: 1 passed, 0 failed, 0 skipped

On PSC3M6 the preceding messages must also include:

.. code-block:: console

   Standalone DAC0 code 1365 verified
   Standalone DAC0 code 2730 verified
   Standalone DAC1 code 1365 verified
   Standalone DAC1 code 2730 verified
   Standalone DAC POST handoff complete

Twister scenario ``sample.post.mtb_stl.dac`` covers PSC3M5.
``sample.post.mtb_stl.dac.psc3m6`` additionally requires all five messages
above in order before the summary.
Both require at least one passed test,
zero failures (including errors), and zero skips. A startup banner alone does
not pass. Use ``post list`` and ``post status`` to inspect individual results.
FAIL and ERROR both count as failures. ``post run`` cannot rerun this wrapper;
a new boot test also requires exclusive ownership of the shared path.
