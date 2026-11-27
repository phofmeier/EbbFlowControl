#include "state.h"
#include "unity.h"

TEST_CASE("pump state notifies subscribers only on transitions", "[state]") {
  // The Unity menu runs each case on the same task and keeps it alive.
  static bool subscribed;
  if (!subscribed) {
    TEST_ESP_OK(add_notify_for_state_change(xTaskGetCurrentTaskHandle()));
    subscribed = true;
  }

  set_pump_on(0);
  ulTaskNotifyTake(pdTRUE, 0);

  set_pump_on(1);
  const int pump_on = global_state.pumping_state.pump_on;
  const uint32_t started = ulTaskNotifyTake(pdTRUE, 0);
  set_pump_on(1);
  const uint32_t unchanged = ulTaskNotifyTake(pdTRUE, 0);
  set_pump_on(0);
  const uint32_t stopped = ulTaskNotifyTake(pdTRUE, 0);

  TEST_ASSERT_EQUAL_INT(1, pump_on);
  TEST_ASSERT_EQUAL_INT(0, global_state.pumping_state.pump_on);
  TEST_ASSERT_EQUAL_UINT32(1, started);
  TEST_ASSERT_EQUAL_UINT32(0, unchanged);
  TEST_ASSERT_EQUAL_UINT32(1, stopped);
}

TEST_CASE("pump state rejects an empty subscriber handle", "[state]") {
  TEST_ESP_ERR(ESP_ERR_INVALID_ARG, add_notify_for_state_change(NULL));
}
