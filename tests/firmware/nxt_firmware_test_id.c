/******************************************************************************
 * @file    nxt_firmware_test_id.c
 * @author  NxtCore-SRT
 * @brief   Expose the firmware test identifier to the trace tools.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_FIRMWARE_TEST_ID
#error "NXT_FIRMWARE_TEST_ID must be set by nxt_add_firmware_test"
#endif

const char *nxt_firmware_test_id(void)
{
    return NXT_FIRMWARE_TEST_ID;
}
