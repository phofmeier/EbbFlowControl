#include "pump_schedule.h"

#define MINUTES_PER_DAY (24 * 60)

struct pump_schedule_state pump_schedule_init(const struct tm *local_time) {
  return (struct pump_schedule_state){
      .local_year = local_time->tm_year,
      .local_day_of_year = local_time->tm_yday,
      .last_run_minute = local_time->tm_hour * 60 + local_time->tm_min};
}

struct pump_schedule_result
pump_schedule_evaluate(struct pump_schedule_state *state,
                       const unsigned short *cycle_minutes, size_t cycle_count,
                       const struct tm *local_time) {
  if (local_time->tm_year != state->local_year ||
      local_time->tm_yday != state->local_day_of_year) {
    *state = pump_schedule_init(local_time);
    state->last_run_minute = -1;
  }

  const int current_minute = local_time->tm_hour * 60 + local_time->tm_min;
  int minutes_to_next_start = MINUTES_PER_DAY - current_minute;
  for (size_t i = 0; i < cycle_count; i++) {
    const int cycle_minute = cycle_minutes[i];
    if (cycle_minute <= state->last_run_minute) {
      continue;
    }

    const int minutes_to_start = cycle_minute - current_minute;
    if (minutes_to_start <= 0) {
      state->last_run_minute = cycle_minute;
      return (struct pump_schedule_result){.due_cycle_index = (int)i,
                                           .minutes_to_next_start = 0};
    }
    if (minutes_to_start < minutes_to_next_start) {
      minutes_to_next_start = minutes_to_start;
    }
  }

  return (struct pump_schedule_result){
      .due_cycle_index = -1, .minutes_to_next_start = minutes_to_next_start};
}
