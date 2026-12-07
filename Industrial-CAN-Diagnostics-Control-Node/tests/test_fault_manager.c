/**
 * @file test_fault_manager.c
 * @brief Host-side tests for services/fault_manager.c, linked against
 *        mocks/can_manager_stub.c so bus-off/recovery behaviour can be
 *        exercised deterministically without real CAN hardware.
 */
#include "services/fault_manager.h"
#include "can/can_manager.h"
#include "app/can_protocol.h"
#include <stdio.h>

/* declared in can_manager_stub.c, not part of the public can_manager API -
 * test-only backdoor for driving simulated bus conditions. */
void can_manager_stub_set_bus_off(bool bus_off);
void can_manager_stub_set_recovery_result(bool succeeds);
int  can_manager_stub_recover_call_count(void);
int  can_manager_stub_send_count(void);

static int g_failures = 0;

#define CHECK(cond)                                                        \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            g_failures++;                                                   \
        }                                                                   \
    } while (0)

static void test_raise_is_idempotent_and_sends_once(void)
{
    fault_manager_init();
    can_manager_stub_set_bus_off(false);

    fault_manager_raise(FAULT_OVERTEMP, 1000);
    fault_manager_raise(FAULT_OVERTEMP, 1010); /* duplicate - should not re-send */
    fault_manager_raise(FAULT_OVERCURRENT, 1020);

    CHECK(fault_manager_active_flags() == (FAULT_OVERTEMP | FAULT_OVERCURRENT));
    CHECK(can_manager_stub_send_count() == 2); /* one frame per distinct fault */

    fault_manager_clear(FAULT_OVERTEMP);
    CHECK(fault_manager_active_flags() == FAULT_OVERCURRENT);
    CHECK(fault_manager_has_faults() == true);

    fault_manager_clear_all();
    CHECK(fault_manager_has_faults() == false);
}

static void test_bus_off_recovery_backoff(void)
{
    fault_manager_init();
    can_manager_stub_set_bus_off(true);
    can_manager_stub_set_recovery_result(false); /* recovery keeps failing */

    fault_manager_poll(0); /* enters bus-off, schedules first attempt */
    CHECK((fault_manager_active_flags() & FAULT_BUS_OFF) != 0);
    CHECK(can_manager_stub_recover_call_count() == 0); /* not due yet */

    fault_manager_poll(199);
    CHECK(can_manager_stub_recover_call_count() == 0); /* still not due (200ms) */

    fault_manager_poll(200);
    CHECK(can_manager_stub_recover_call_count() == 1); /* first attempt, fails */

    fault_manager_poll(300); /* backoff now 400ms - too soon */
    CHECK(can_manager_stub_recover_call_count() == 1);

    fault_manager_poll(601); /* 200 + 400 = 600ms -> second attempt due */
    CHECK(can_manager_stub_recover_call_count() == 2);
}

static void test_bus_off_recovery_success_clears_fault(void)
{
    fault_manager_init();
    can_manager_stub_set_bus_off(true);
    can_manager_stub_set_recovery_result(true);

    fault_manager_poll(0);
    fault_manager_poll(200); /* recovery succeeds this attempt */

    CHECK((fault_manager_active_flags() & FAULT_BUS_OFF) == 0);
    CHECK(can_manager_is_bus_off() == false);
}

int main(void)
{
    test_raise_is_idempotent_and_sends_once();
    test_bus_off_recovery_backoff();
    test_bus_off_recovery_success_clears_fault();

    if (g_failures == 0) {
        printf("test_fault_manager: all tests passed\n");
        return 0;
    }
    fprintf(stderr, "test_fault_manager: %d failure(s)\n", g_failures);
    return 1;
}
