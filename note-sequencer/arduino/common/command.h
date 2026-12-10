#pragma once

#include "types.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define SCREEN_ARDUINO_TWI_ADDRESS 0x42

typedef enum {
  // Print "Hello, World!\n\r" over the serial port (for debugging).
  COMMAND_HELLO,

  // Display the splash screen.
  COMMAND_SHOW_SPLASH,

  // Render the entire UI.
  COMMAND_SHOW_UI,

  // Set the currently active note.
  COMMAND_SET_NOTE,

  // Move the playback cursor to a given position.
  COMMAND_SET_PLAYBACK_INDEX,

  // Move the edit cursor to a given position.
  COMMAND_SET_EDIT_INDEX,

  // Change the note at a given index.
  COMMAND_SET_STEP_NOTE,

  // Clear the note at a given index.
  COMMAND_CLEAR_STEP_NOTE,

  // Set the flags at a given index.
  COMMAND_SET_STEP_FLAGS,

  // Set the live flags.
  COMMAND_SET_LIVE_FLAGS,

  // Clear all steps and flags.
  COMMAND_CLEAR_SEQUENCE,

  // Set the mode.
  COMMAND_SET_MODE,

  // Set or clear the live flag.
  COMMAND_SET_LIVE,

  // Switch into or out of the mode for setting a field.
  COMMAND_SETTING_FIELD,

  // Set a field,
  COMMAND_SET_FIELD,

  // Indicate a change in the clock signal.
  COMMAND_SET_CLOCK,

  // Set the clock source.
  COMMAND_SET_CLOCK_SOURCE,

  // Set the octave.
  COMMAND_SET_OCTAVE,

  // Set the edit mode.
  COMMAND_SET_EDIT_MODE,

  // Set the accent type.
  COMMAND_SET_ACCENT_TYPE,

  // Set the sequence index currently being edited and displayed on the screen.
  COMMAND_SET_EDIT_SEQUENCE,

  // Set the table mode.
  COMMAND_SET_TABLE_MODE,

  // Set the phrase endit index.
  COMMAND_SET_PHRASE_EDIT_INDEX,

  // Set the sequence index of a phrase entry.
  COMMAND_SET_PHRASE_ENTRY,
} command_type_t;

typedef struct {
  command_type_t typ;
  union {
    struct {
      uint8_t note_index;
    } set_note;
    struct {
      uint8_t to_note_index;
      uint8_t progress;
    } glide_note;
    struct {
      step_index_t step_index;
      uint8_t phrase_index;
    } set_playback_index;
    struct {
      step_index_t step_index;
    } set_edit_index;
    struct {
      step_index_t step_index;
      uint8_t note_index;
    } set_step_note;
    struct {
      step_index_t step_index;
    } clear_step_note;
    struct {
      step_index_t step_index;
      uint8_t flags;
    } set_step_flags;
    struct {
      uint8_t flags;
    } set_live_flags;
    struct {
      mode_t mode;
    } set_mode;
    struct {
      bool live;
    } set_live;
    struct {
      setting_field_t setting_field;
    } setting_field;
    struct {
      setting_field_t setting_field;
      uint8_t value;
    } set_field;
    struct {
      uint8_t tempo;
    } set_tempo;
    struct {
      uint8_t gate;
    } set_gate;
    struct {
      uint8_t glide;
    } set_glide;
    struct {
      bool clock_state;
    } set_clock;
    struct {
      clock_source_t clock_source;
    } set_clock_source;
    struct {
      uint8_t octave;
    } set_octave;
    struct {
      edit_mode_t edit_mode;
    } set_edit_mode;
    struct {
      accent_type_t accent_type;
    } set_accent_type;
    struct {
      uint8_t edit_sequence_index;
    } set_edit_sequence;
    struct {
      table_mode_t table_mode;
    } set_table_mode;
    struct {
      uint8_t phrase_edit_index;
    } set_phrase_edit_index;
    struct {
      uint8_t phrase_index;
      uint8_t sequence_index;
    } set_phrase_entry;
  } args;
} command_t;

static inline command_t command_hello(void) {
  return (command_t){.typ = COMMAND_HELLO};
}

static inline command_t command_show_splash(void) {
  return (command_t){.typ = COMMAND_SHOW_SPLASH};
}

static inline command_t command_show_ui(void) {
  return (command_t){.typ = COMMAND_SHOW_UI};
}

static inline command_t command_set_note(uint8_t note_index) {
  return (command_t){.typ = COMMAND_SET_NOTE,
                     .args = {
                       .set_note =
                         {
                           .note_index = note_index,
                         },
                     }};
}

static inline command_t command_set_playback_index(step_index_t step_index, uint8_t phrase_index) {
  return (command_t){.typ = COMMAND_SET_PLAYBACK_INDEX,
                     .args = {
                       .set_playback_index =
                         {
                           .step_index = step_index,
                           .phrase_index = phrase_index,
                         },
                     }};
}

static inline command_t command_set_edit_index(step_index_t step_index) {
  return (command_t){.typ = COMMAND_SET_EDIT_INDEX,
                     .args = {
                       .set_edit_index =
                         {
                           .step_index = step_index,
                         },
                     }};
}

static inline command_t command_set_step_note(step_index_t step_index, uint8_t note_index) {
  return (command_t){.typ = COMMAND_SET_STEP_NOTE,
                     .args = {
                       .set_step_note =
                         {
                           .step_index = step_index,
                           .note_index = note_index,
                         },
                     }};
}

static inline command_t command_clear_step_note(step_index_t step_index) {
  return (command_t){.typ = COMMAND_CLEAR_STEP_NOTE,
                     .args = {
                       .clear_step_note =
                         {
                           .step_index = step_index,
                         },
                     }};
}

static inline command_t command_set_step_flags(step_index_t step_index, uint8_t flags) {
  return (command_t){.typ = COMMAND_SET_STEP_FLAGS,
                     .args = {
                       .set_step_flags =
                         {
                           .step_index = step_index,
                           .flags = flags,
                         },
                     }};
}

static inline command_t command_set_live_flags(uint8_t flags) {
  return (command_t){.typ = COMMAND_SET_LIVE_FLAGS,
                     .args = {
                       .set_live_flags =
                         {
                           .flags = flags,
                         },
                     }};
}

static inline command_t command_clear_sequence(void) {
  return (command_t){.typ = COMMAND_CLEAR_SEQUENCE};
}

static inline command_t command_set_mode(mode_t mode) {
  return (command_t){.typ = COMMAND_SET_MODE,
                     .args = {
                       .set_mode =
                         {
                           .mode = mode,
                         },
                     }};
}

static inline command_t command_set_live(bool live) {
  return (command_t){.typ = COMMAND_SET_LIVE,
                     .args = {
                       .set_live =
                         {
                           .live = live,
                         },
                     }};
}

static inline command_t command_setting_field(setting_field_t setting_field) {
  return (command_t){.typ = COMMAND_SETTING_FIELD,
                     .args = {
                       .setting_field =
                         {
                           .setting_field = setting_field,
                         },
                     }};
}

static inline command_t command_set_field(setting_field_t setting_field, uint8_t value) {
  return (command_t){.typ = COMMAND_SET_FIELD,
                     .args = {
                       .set_field =
                         {
                           .setting_field = setting_field,
                           .value = value,
                         },
                     }};
}

static inline command_t command_set_clock(bool clock_state) {
  return (command_t){.typ = COMMAND_SET_CLOCK,
                     .args = {
                       .set_clock =
                         {
                           .clock_state = clock_state,
                         },
                     }};
}

static inline command_t command_set_clock_source(clock_source_t clock_source) {
  return (command_t){.typ = COMMAND_SET_CLOCK_SOURCE,
                     .args = {
                       .set_clock_source =
                         {
                           .clock_source = clock_source,
                         },
                     }};
}

static inline command_t command_set_octave(uint8_t octave) {
  return (command_t){.typ = COMMAND_SET_OCTAVE,
                     .args = {
                       .set_octave =
                         {
                           .octave = octave,
                         },
                     }};
}

static inline command_t command_set_edit_mode(edit_mode_t edit_mode) {
  return (command_t){.typ = COMMAND_SET_EDIT_MODE,
                     .args = {
                       .set_edit_mode =
                         {
                           .edit_mode = edit_mode,
                         },
                     }};
}

static inline command_t command_set_accent_type(accent_type_t accent_type) {
  return (command_t){.typ = COMMAND_SET_ACCENT_TYPE,
                     .args = {
                       .set_accent_type =
                         {
                           .accent_type = accent_type,
                         },
                     }};
}

static inline command_t command_set_edit_sequence(uint8_t edit_sequence_index) {
  return (command_t){.typ = COMMAND_SET_EDIT_SEQUENCE,
                     .args = {
                       .set_edit_sequence =
                         {
                           .edit_sequence_index = edit_sequence_index,
                         },
                     }};
}

static inline command_t command_set_table_mode(table_mode_t table_mode) {
  return (command_t){.typ = COMMAND_SET_TABLE_MODE,
                     .args = {
                       .set_table_mode =
                         {
                           .table_mode = table_mode,
                         },
                     }};
}

static inline command_t command_set_phrase_edit_index(uint8_t phrase_edit_index) {
  return (command_t){.typ = COMMAND_SET_PHRASE_EDIT_INDEX,
                     .args = {
                       .set_phrase_edit_index =
                         {
                           .phrase_edit_index = phrase_edit_index,
                         },
                     }};
}

static inline command_t command_set_phrase_entry(uint8_t phrase_index, uint8_t sequence_index) {
  return (command_t){.typ = COMMAND_SET_PHRASE_ENTRY,
                     .args = {
                       .set_phrase_entry =
                         {
                           .phrase_index = phrase_index,
                           .sequence_index = sequence_index,
                         },
                     }};
}

uint8_t commands_from_bytes(uint8_t *bytes, command_t *commands);
int command_send(command_t command);
int commands_send(command_t *commands, uint8_t num_commands);
