#pragma once

#include "accent.h"
#include "types.h"
#include "util.h"
#include <stdbool.h>
#include <stdint.h>

#define FLAG_ENABLE BIT(0)
#define FLAG_ACCENT BIT(1)
#define FLAG_GLIDE BIT(2)

typedef struct {
  uint8_t note_index;
  uint8_t flags;
} step_t;

static inline bool step_has_enable(step_t *step) {
  return (step->flags & FLAG_ENABLE) != 0;
}

static inline bool step_has_accent(step_t *step) {
  return (step->flags & FLAG_ACCENT) != 0;
}

static inline bool step_has_glide(step_t *step) {
  return (step->flags & FLAG_GLIDE) != 0;
}

#define MAX_SEQUENCE_LENGTH 16
#define NUM_SEQUENCES 4

typedef struct {
  step_t steps[MAX_SEQUENCE_LENGTH];
  uint8_t length;
  uint8_t edit_step_index;
} sequence_t;

typedef struct {
  uint8_t sequence_indices[MAX_SEQUENCE_LENGTH];
  uint8_t playback_index;
  uint8_t edit_index;
  uint8_t length;
} phrase_t;

typedef struct {
  sequence_t sequences[NUM_SEQUENCES];
  step_index_t playback_index;
  uint8_t edit_sequence_index;
  mode_t mode;
  clock_source_t clock_source;
  bool clock_state;
  uint8_t tempo_bpm;
  uint8_t ticks_per_beat;
  setting_field_t setting_field;
  uint8_t gate_duration_ratio;
  uint8_t glide_duration_ratio;
  bool live;
  uint8_t octave;
  uint8_t live_flags;
  edit_mode_t edit_mode;
  accent_type_t accent_type;
  uint8_t accent_duration_ratio;
  uint8_t accent_size;
  phrase_t phrase;
  table_mode_t table_mode;
} state_t;

void state_init(state_t *state);
void state_add_to_playback_index(state_t *state, int8_t delta);
command_t state_command_increment_playback_index(state_t *state);
command_t state_command_add_to_edit_index(state_t *state, int8_t delta);

// Toggles flags set in the bitfield `flags` of the live flags in live mode or
// the current step in non-live mode.
command_t state_command_toggle_flags(state_t *state, uint8_t flags);
command_t state_command_number_key(state_t *state, uint8_t number);
void state_clear_sequence(state_t *state);
step_t *state_current_edit_step_ptr(state_t *state);
step_t state_current_playback_step(state_t *state);
bool state_current_has_glide(state_t *state);
bool state_current_has_accent(state_t *state);
void state_apply_command(state_t *state, command_t command);

static inline uint8_t state_current_sequence_edit_index(state_t *state) {
  return state->sequences[state->edit_sequence_index].edit_step_index;
}

static inline step_index_t state_edit_index(state_t *state) {
  return (step_index_t){
    .sequence = state->edit_sequence_index,
    .step = state_current_sequence_edit_index(state),
  };
}

static inline uint16_t state_ticks_per_minute(state_t *state) {
  return state->tempo_bpm * state->ticks_per_beat;
}

static inline bool state_live_has_accent(state_t *state) {
  return (state->live_flags & FLAG_ACCENT) != 0;
}

static inline bool state_live_has_glide(state_t *state) {
  return (state->live_flags & FLAG_GLIDE) != 0;
}

static inline bool state_is_live(state_t *state) {
  return state->live && state->mode == MODE_PROGRAM_OR_LIVE;
}

static inline sequence_t *state_current_edit_sequence(state_t *state) {
  return &state->sequences[state->edit_sequence_index];
}

static inline sequence_t *state_current_playback_sequence(state_t *state) {
  return &state->sequences[state->playback_index.sequence];
}

static inline step_t *state_get_step(state_t *state, step_index_t step_index) {
  return &state->sequences[step_index.sequence].steps[step_index.step];
}
