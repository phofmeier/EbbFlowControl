#ifndef PUMP_SCHEDULE_H
#define PUMP_SCHEDULE_H

#include <stddef.h>
#include <stdint.h>
#include <time.h>

#define PUMP_SCHEDULE_MINUTES_PER_DAY (24 * 60)
// Keep the last four dates added by actual pump starts in memory.
#define PUMP_SCHEDULE_HISTORY_DAYS 4

struct pump_schedule_day {
  int local_year;
  int local_day_of_year;
  uint8_t started_minutes[PUMP_SCHEDULE_MINUTES_PER_DAY / 8];
};

struct pump_schedule_state {
  int local_year;
  int local_day_of_year;
  int observed_minute;
  int skip_through_minute;
  size_t history_count;
  size_t next_history_slot;
  struct pump_schedule_day history[PUMP_SCHEDULE_HISTORY_DAYS];
};

struct pump_schedule_result {
  int due_cycle_index;       // -1 when no cycle is due
  int minutes_to_next_start; // 0 when a cycle is due
};

// Start a new clock history and skip cycles at or before the current minute.
void pump_schedule_init(struct pump_schedule_state *state,
                        const struct tm *local_time);

// Skip elapsed cycles at the corrected time and retain recorded starts.
void pump_schedule_skip_elapsed(struct pump_schedule_state *state,
                                const struct tm *local_time);

// Select the first due cycle in configuration order and record its occurrence.
struct pump_schedule_result
pump_schedule_evaluate(struct pump_schedule_state *state,
                       const unsigned short *cycle_minutes, size_t cycle_count,
                       const struct tm *local_time);

#endif
