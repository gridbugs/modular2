#pragma once

#include <stdint.h>

typedef enum {
  MODE_RUN,
  MODE_PROGRAM_OR_LIVE,
} mode_t;

typedef enum {
  CLOCK_SOURCE_INTERNAL,
  CLOCK_SOURCE_EXTERNAL,
} clock_source_t;

typedef enum {
  EDIT_MODE_STEP,
  EDIT_MODE_IN_PLACE,
} edit_mode_t;

typedef enum {
  SETTING_FIELD_NONE,
  SETTING_FIELD_TEMPO_BPM,
  SETTING_FIELD_GATE_DURATION_RATIO,
  SETTING_FIELD_GLIDE_DURATION_RATIO,
  SETTING_FIELD_ACCENT_DURATION_RATIO,
  SETTING_FIELD_ACCENT_SIZE,
  SETTING_FIELD_LENGTH,
} setting_field_t;

typedef enum {
  ACCENT_TYPE_RISE,
  ACCENT_TYPE_FLAT,
  ACCENT_TYPE_FALL,
} accent_type_t;

// There are multiple sequences. This is the index of a particular step within
// a particular sequence.
typedef struct {
  uint8_t sequence;
  uint8_t step;
} step_index_t;

static inline step_index_t step_index(uint8_t sequence, uint8_t step) {
  return (step_index_t){.sequence = sequence, .step = step};
}

typedef enum {
  TABLE_MODE_SEQUENCE,
  TABLE_MODE_PHRASE,
} table_mode_t;
