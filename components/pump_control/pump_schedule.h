#ifndef PUMP_SCHEDULE_H
#define PUMP_SCHEDULE_H

#include <stddef.h>
#include <time.h>

struct pump_schedule_state {
  int local_year;
  int local_day_of_year;
  int last_run_minute;
};

struct pump_schedule_result {
  int due_cycle_index;       // -1 when no cycle is due
  int minutes_to_next_start; // 0 when a cycle is due
};

// On startup, skip cycles scheduled at or before the current minute.
struct pump_schedule_state pump_schedule_init(const struct tm *local_time);

// Select the first due cycle in configuration order and remember it for the
// current local calendar day.
struct pump_schedule_result
pump_schedule_evaluate(struct pump_schedule_state *state,
                       const unsigned short *cycle_minutes, size_t cycle_count,
                       const struct tm *local_time);

#endif
