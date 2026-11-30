#include "pump_schedule.h"

#include <string.h>

static int compare_local_day(const struct pump_schedule_state *state,
                             const struct tm *local_time) {
  if (local_time->tm_year != state->local_year) {
    return local_time->tm_year < state->local_year ? -1 : 1;
  }
  return local_time->tm_yday - state->local_day_of_year;
}

void pump_schedule_init(struct pump_schedule_state *state,
                        const struct tm *local_time) {
  memset(state, 0, sizeof(*state));
  pump_schedule_skip_elapsed(state, local_time);
}

void pump_schedule_skip_elapsed(struct pump_schedule_state *state,
                                const struct tm *local_time) {
  state->local_year = local_time->tm_year;
  state->local_day_of_year = local_time->tm_yday;
  state->observed_minute = local_time->tm_hour * 60 + local_time->tm_min;
  state->skip_through_minute = state->observed_minute;
}

static struct pump_schedule_day *
find_history_day(struct pump_schedule_state *state,
                 const struct tm *local_time) {
  for (size_t i = 0; i < state->history_count; i++) {
    struct pump_schedule_day *day = &state->history[i];
    if (day->local_year == local_time->tm_year &&
        day->local_day_of_year == local_time->tm_yday) {
      return day;
    }
  }
  return NULL;
}

static struct pump_schedule_day *
add_history_day(struct pump_schedule_state *state,
                const struct tm *local_time) {
  struct pump_schedule_day *day = &state->history[state->next_history_slot];
  state->next_history_slot =
      (state->next_history_slot + 1) % PUMP_SCHEDULE_HISTORY_DAYS;
  if (state->history_count < PUMP_SCHEDULE_HISTORY_DAYS) {
    state->history_count++;
  }
  day->local_year = local_time->tm_year;
  day->local_day_of_year = local_time->tm_yday;
  memset(day->started_minutes, 0, sizeof(day->started_minutes));
  return day;
}

struct pump_schedule_result
pump_schedule_evaluate(struct pump_schedule_state *state,
                       const unsigned short *cycle_minutes, size_t cycle_count,
                       const struct tm *local_time) {
  const int current_minute = local_time->tm_hour * 60 + local_time->tm_min;
  int minutes_to_next_start = PUMP_SCHEDULE_MINUTES_PER_DAY - current_minute;
  const int day_order = compare_local_day(state, local_time);
  if (day_order > 0) {
    state->skip_through_minute = -1;
  } else if (day_order < 0 || current_minute < state->observed_minute) {
    state->skip_through_minute = current_minute;
  }
  state->local_year = local_time->tm_year;
  state->local_day_of_year = local_time->tm_yday;
  state->observed_minute = current_minute;

  struct pump_schedule_day *history = find_history_day(state, local_time);
  for (size_t i = 0; i < cycle_count; i++) {
    const int cycle_minute = cycle_minutes[i];
    if (cycle_minute <= state->skip_through_minute ||
        cycle_minute >= PUMP_SCHEDULE_MINUTES_PER_DAY) {
      continue;
    }

    const size_t byte = (size_t)cycle_minute / 8;
    const uint8_t mask = 1u << (cycle_minute % 8);
    if (history && (history->started_minutes[byte] & mask)) {
      continue;
    }

    const int minutes_to_start = cycle_minute - current_minute;
    if (minutes_to_start <= 0) {
      if (!history) {
        history = add_history_day(state, local_time);
      }
      history->started_minutes[byte] |= mask;
      state->skip_through_minute = cycle_minute;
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
