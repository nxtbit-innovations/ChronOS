#ifndef NXT_FIRMWARE_TEST_ID
#error "NXT_FIRMWARE_TEST_ID must be set by nxt_add_firmware_test"
#endif

const char *nxt_firmware_test_id(void)
{
    return NXT_FIRMWARE_TEST_ID;
}
