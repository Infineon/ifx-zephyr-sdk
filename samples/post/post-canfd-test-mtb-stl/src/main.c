/*
 * SPDX-FileCopyrightText: Copyright (c) 2026 Infineon Technologies AG,
 * SPDX-FileCopyrightText: or an affiliate of Infineon Technologies AG. All rights reserved.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include <zephyr/drivers/can.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/post/post.h>

LOG_MODULE_REGISTER(post_canfd_sample, LOG_LEVEL_INF);

CAN_MSGQ_DEFINE(rx_msgq, 1);
static K_SEM_DEFINE(tx_done, 0, 1);
static int tx_status;

static void tx_callback(const struct device *dev, int error, void *user_data)
{
	ARG_UNUSED(dev);
	ARG_UNUSED(user_data);
	tx_status = error;
	k_sem_give(&tx_done);
}

static int check_handoff(const struct device *dev)
{
	struct can_frame tx = {
		.id = 0x123,
		.flags = CAN_FRAME_FDF | CAN_FRAME_BRS,
		.dlc = CANFD_MAX_DLC,
	};
	const struct can_filter filter = {
		.id = tx.id,
		.mask = CAN_STD_ID_MASK,
	};
	struct can_frame rx;
	int filter_id;
	int err;
	int stop_err;

	for (size_t i = 0; i < sizeof(tx.data); i++) {
		tx.data[i] = (uint8_t)(i ^ 0xA5U);
	}

	err = can_set_mode(dev, CAN_MODE_LOOPBACK | CAN_MODE_FD);
	if (err != 0) {
		LOG_ERR("Cannot select CAN FD loopback (%d)", err);
		return err;
	}
	filter_id = can_add_rx_filter_msgq(dev, &rx_msgq, &filter);
	if (filter_id < 0) {
		LOG_ERR("Cannot install CAN receive filter (%d)", filter_id);
		return filter_id;
	}
	err = can_start(dev);
	if (err != 0) {
		LOG_ERR("Cannot start CAN after handoff (%d)", err);
		can_remove_rx_filter(dev, filter_id);
		return err;
	}

	err = can_send(dev, &tx, K_MSEC(100), tx_callback, NULL);
	if (err != 0) {
		LOG_ERR("CAN send failed (%d)", err);
		goto out;
	}
	err = k_sem_take(&tx_done, K_SECONDS(1));
	if (err != 0) {
		LOG_ERR("CAN transmit completion timed out (%d)", err);
		goto out;
	}
	err = tx_status;
	if (err != 0) {
		LOG_ERR("CAN transmit failed (%d)", err);
		goto out;
	}
	err = k_msgq_get(&rx_msgq, &rx, K_SECONDS(1));
	if (err != 0) {
		LOG_ERR("CAN receive timed out (%d)", err);
		goto out;
	}
	if (rx.id != tx.id || rx.dlc != tx.dlc ||
	    (rx.flags & (CAN_FRAME_IDE | CAN_FRAME_RTR | CAN_FRAME_FDF | CAN_FRAME_BRS)) !=
		    tx.flags ||
	    memcmp(rx.data, tx.data, sizeof(tx.data)) != 0) {
		LOG_ERR("CAN FD loopback frame mismatch");
		err = -EIO;
	}

out:
	stop_err = can_stop(dev);
	can_remove_rx_filter(dev, filter_id);
	if (stop_err != 0) {
		LOG_ERR("Cannot stop CAN after handoff check (%d)", stop_err);
		return stop_err;
	}
	return err;
}

int main(void)
{
	const struct device *dev = DEVICE_DT_GET(DT_PHANDLE(DT_NODELABEL(canfd_test), canfd));
	uint32_t passed;
	uint32_t failed;
	uint32_t skipped;
	int err;

	post_get_summary(&passed, &failed, &skipped);
	printk("POST summary: %u passed, %u failed, %u skipped\n", passed, failed, skipped);
	if (passed != 1U || failed != 0U || skipped != 0U || !device_is_ready(dev)) {
		LOG_ERR("CAN unavailable: POST or driver initialization did not succeed");
		return -EIO;
	}

	err = check_handoff(dev);
	if (err != 0) {
		LOG_ERR("Zephyr CAN FD handoff check: FAIL (%d)", err);
		return err;
	}
	LOG_INF("Zephyr CAN FD handoff check: PASS (64-byte FD/BRS loopback)");
	printk("Use post list and post status to inspect the boot-only CAN FD test.\n");
	return 0;
}
