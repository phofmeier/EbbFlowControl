#include "pump_schedule.h"
#include "unity.h"

void setUp(void) {}

void tearDown(void) {}

static void test_midnight_cycle_can_run_after_previous_day(void) {
  const unsigned short cycle_minutes[] = {0, 720};
  const struct tm startup = {.tm_yday = 8, .tm_hour = 12};
  struct pump_schedule_state state;
  pump_schedule_init(&state, &startup);
  const struct tm midnight = {.tm_yday = 9};

  const struct pump_schedule_result result =
      pump_schedule_evaluate(&state, cycle_minutes, 2, &midnight);

  TEST_ASSERT_EQUAL_INT(0, result.due_cycle_index);
}

static void test_midnight_only_cycle_runs_on_consecutive_days(void) {
  const unsigned short cycle_minutes[] = {0};
  const struct tm startup = {.tm_yday = 8, .tm_hour = 23, .tm_min = 59};
  struct pump_schedule_state state;
  pump_schedule_init(&state, &startup);
  const struct tm first_midnight = {.tm_yday = 9};
  const struct tm second_midnight = {.tm_yday = 10};

  const struct pump_schedule_result first =
      pump_schedule_evaluate(&state, cycle_minutes, 1, &first_midnight);
  const struct pump_schedule_result second =
      pump_schedule_evaluate(&state, cycle_minutes, 1, &second_midnight);

  TEST_ASSERT_EQUAL_INT(0, first.due_cycle_index);
  TEST_ASSERT_EQUAL_INT(0, second.due_cycle_index);
}

static void test_startup_skips_missed_cycles_and_waits_for_next(void) {
  const unsigned short cycle_minutes[] = {360, 720, 1080};
  const struct tm startup = {.tm_yday = 100, .tm_hour = 12};
  struct pump_schedule_state state;
  pump_schedule_init(&state, &startup);

  const struct pump_schedule_result result =
      pump_schedule_evaluate(&state, cycle_minutes, 3, &startup);

  TEST_ASSERT_EQUAL_INT(-1, result.due_cycle_index);
  TEST_ASSERT_EQUAL_INT(360, result.minutes_to_next_start);
}

static void test_past_due_cycle_does_not_repeat_after_clock_moves_back(void) {
  const unsigned short cycle_minutes[] = {360, 720};
  const struct tm startup = {.tm_yday = 100, .tm_hour = 5};
  struct pump_schedule_state state;
  pump_schedule_init(&state, &startup);
  const struct tm due = {.tm_yday = 100, .tm_hour = 6, .tm_min = 5};
  const struct tm earlier = {.tm_yday = 100, .tm_hour = 5, .tm_min = 55};

  const struct pump_schedule_result first =
      pump_schedule_evaluate(&state, cycle_minutes, 2, &due);
  const struct pump_schedule_result after_clock_change =
      pump_schedule_evaluate(&state, cycle_minutes, 2, &earlier);
  const struct pump_schedule_result second =
      pump_schedule_evaluate(&state, cycle_minutes, 2, &due);

  TEST_ASSERT_EQUAL_INT(0, first.due_cycle_index);
  TEST_ASSERT_EQUAL_INT(0, first.minutes_to_next_start);
  TEST_ASSERT_EQUAL_INT(-1, after_clock_change.due_cycle_index);
  TEST_ASSERT_EQUAL_INT(365, after_clock_change.minutes_to_next_start);
  TEST_ASSERT_EQUAL_INT(-1, second.due_cycle_index);
  TEST_ASSERT_EQUAL_INT(355, second.minutes_to_next_start);
}

static void test_midnight_cycle_does_not_repeat_after_clock_moves_back(void) {
  const unsigned short cycle_minutes[] = {0, 720};
  const struct tm startup = {.tm_year = 125, .tm_yday = 364, .tm_hour = 23};
  const struct tm midnight = {.tm_year = 126, .tm_yday = 0};
  const struct tm earlier = {
      .tm_year = 125, .tm_yday = 364, .tm_hour = 23, .tm_min = 59};
  struct pump_schedule_state state;
  pump_schedule_init(&state, &startup);

  const struct pump_schedule_result first =
      pump_schedule_evaluate(&state, cycle_minutes, 2, &midnight);
  const struct pump_schedule_result after_step =
      pump_schedule_evaluate(&state, cycle_minutes, 2, &earlier);
  const struct pump_schedule_result second =
      pump_schedule_evaluate(&state, cycle_minutes, 2, &midnight);

  TEST_ASSERT_EQUAL_INT(0, first.due_cycle_index);
  TEST_ASSERT_EQUAL_INT(-1, after_step.due_cycle_index);
  TEST_ASSERT_EQUAL_INT(1, after_step.minutes_to_next_start);
  TEST_ASSERT_EQUAL_INT(-1, second.due_cycle_index);
  TEST_ASSERT_EQUAL_INT(720, second.minutes_to_next_start);
}

static void test_correcting_future_date_restores_irrigation(void) {
  const unsigned short cycle_minutes[] = {360, 720, 1080};
  const struct tm startup = {.tm_yday = 100, .tm_hour = 5};
  const struct tm first = {.tm_yday = 100, .tm_hour = 6};
  const struct tm future = {.tm_yday = 103, .tm_hour = 15};
  const struct tm future_due = {.tm_yday = 103, .tm_hour = 18};
  const struct tm corrected = {.tm_yday = 100, .tm_hour = 5, .tm_min = 55};
  const struct tm next = {.tm_yday = 100, .tm_hour = 12};
  struct pump_schedule_state state;
  pump_schedule_init(&state, &startup);

  TEST_ASSERT_EQUAL_INT(
      0,
      pump_schedule_evaluate(&state, cycle_minutes, 3, &first).due_cycle_index);
  pump_schedule_skip_elapsed(&state, &future);
  TEST_ASSERT_EQUAL_INT(
      2, pump_schedule_evaluate(&state, cycle_minutes, 3, &future_due)
             .due_cycle_index);
  pump_schedule_skip_elapsed(&state, &corrected);
  TEST_ASSERT_EQUAL_INT(
      -1,
      pump_schedule_evaluate(&state, cycle_minutes, 3, &first).due_cycle_index);
  TEST_ASSERT_EQUAL_INT(
      1,
      pump_schedule_evaluate(&state, cycle_minutes, 3, &next).due_cycle_index);
}

static void test_correcting_future_time_allows_unrun_cycle_on_same_day(void) {
  const unsigned short cycle_minutes[] = {360, 720};
  const struct tm startup = {.tm_yday = 100, .tm_hour = 5};
  const struct tm future = {.tm_yday = 100, .tm_hour = 11, .tm_min = 30};
  const struct tm noon = {.tm_yday = 100, .tm_hour = 12};
  const struct tm six = {.tm_yday = 100, .tm_hour = 6};
  struct pump_schedule_state state;
  pump_schedule_init(&state, &startup);

  pump_schedule_skip_elapsed(&state, &future);
  TEST_ASSERT_EQUAL_INT(
      1,
      pump_schedule_evaluate(&state, cycle_minutes, 2, &noon).due_cycle_index);
  pump_schedule_skip_elapsed(&state, &startup);
  TEST_ASSERT_EQUAL_INT(
      0,
      pump_schedule_evaluate(&state, cycle_minutes, 2, &six).due_cycle_index);
  TEST_ASSERT_EQUAL_INT(
      -1,
      pump_schedule_evaluate(&state, cycle_minutes, 2, &noon).due_cycle_index);
}

static void test_empty_schedule_waits_until_next_day(void) {
  const struct tm now = {.tm_yday = 100, .tm_hour = 23, .tm_min = 55};
  struct pump_schedule_state state;
  pump_schedule_init(&state, &now);

  const struct pump_schedule_result result =
      pump_schedule_evaluate(&state, NULL, 0, &now);

  TEST_ASSERT_EQUAL_INT(-1, result.due_cycle_index);
  TEST_ASSERT_EQUAL_INT(5, result.minutes_to_next_start);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_midnight_cycle_can_run_after_previous_day);
  RUN_TEST(test_midnight_only_cycle_runs_on_consecutive_days);
  RUN_TEST(test_startup_skips_missed_cycles_and_waits_for_next);
  RUN_TEST(test_past_due_cycle_does_not_repeat_after_clock_moves_back);
  RUN_TEST(test_midnight_cycle_does_not_repeat_after_clock_moves_back);
  RUN_TEST(test_correcting_future_date_restores_irrigation);
  RUN_TEST(test_correcting_future_time_allows_unrun_cycle_on_same_day);
  RUN_TEST(test_empty_schedule_waits_until_next_day);
  return UNITY_END();
}
