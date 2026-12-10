#include "command.h"
#include "debug.h"
#include "display.h"
#include "note.h"
#include "note_indices.h"
#include "state.h"
#include "timer.h"
#include "twi.h"
#include "uart.h"
#include "util.h"
#include <avr/interrupt.h>
#include <avr/io.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define DISPLAY_BACKLIGHT_BRIGHTNESS 0x10
#define TWI_ADDRESS 0x42

#define COMMAND_RING_SIZE 32

volatile command_t command_ring[COMMAND_RING_SIZE];
volatile unsigned long int command_ring_next_write_index = 0;
volatile unsigned long int command_ring_prev_read_index = 0;

#define COMMAND_BYTES_SIZE 32
uint8_t command_bytes[COMMAND_BYTES_SIZE];
int command_bytes_index = 0;
command_t command_buf[16];

ISR(TWI_vect) {
  switch (TWSR) {
    case TWI_SR_STATUS_SLAW:
      break;
    case TWI_SR_STATUS_DATA: {
      if (command_bytes_index < COMMAND_BYTES_SIZE) {
        command_bytes[command_bytes_index] = TWDR;
        command_bytes_index++;
      }
      break;
    }
    case TWI_SR_STATUS_STOP: {
      if (command_ring_next_write_index < (command_ring_prev_read_index + COMMAND_RING_SIZE)) {
        int num_commands = commands_from_bytes(command_bytes, command_buf);
        for (int i = 0; i < num_commands; i++) {
          command_ring[command_ring_next_write_index % COMMAND_RING_SIZE] = command_buf[i];
          command_ring_next_write_index++;
        }
      }
      command_bytes_index = 0;
      break;
    }
    default:
      break;
  }

  twi_interrupt_ack();
}

#define SEQUENCE_TOP_Y 24
#define MODE_LEFT_X 80

static void state_render_mode(state_t *state, int fg, int bg) {
  char *text;
  switch (state->mode) {
    case MODE_RUN:
      text = " RUN  ";
      break;
    case MODE_PROGRAM_OR_LIVE:
      if (state->live) {
        text = "LIVE  ";
      } else {
        text = "PROG  ";
      }
      break;
    default:
      return;
  }
  display_text(text, MODE_LEFT_X, 120, fg, bg, 0);
}

static void state_render_live_flags(state_t *state) {
  char accent_char = state_live_has_accent(state) ? 'A' : ' ';
  char glide_char = state_live_has_glide(state) ? 'G' : ' ';
  char buf[3] = {accent_char, glide_char, '\0'};
  display_text(buf, 112, 120, GREEN, BLACK, 0);
}

#define CLOCK_STATE_X 64

static void state_render_clock_state(state_t *state, int fg, int bg) {
  char *text = state->clock_state ? "*" : " ";
  display_text(text, CLOCK_STATE_X, 120, fg, bg, 0);
}

static void state_render_clock_source(state_t *state, int fg, int bg) {
  char buf[16];
  char *source_name = state->clock_source == CLOCK_SOURCE_EXTERNAL ? "EXT" : "INT";
  sprintf(buf, "CK:%s", source_name);
  display_text(buf, 0, 120, fg, bg, 0);
}

static void state_render_edit_mode(state_t *state, int fg, int bg) {
  char buf[16];
  char *mode_string = state->edit_mode == EDIT_MODE_STEP ? "STEP" : "INPL";
  sprintf(buf, "ED:%s", mode_string);
  display_text(buf, 0, 112, fg, bg, 0);
}

static void state_render_accent_type(state_t *state, int fg, int bg) {
  char buf[16];
  char *accent_string = "";
  switch (state->accent_type) {
    case ACCENT_TYPE_RISE:
      accent_string = "RISE";
      break;
    case ACCENT_TYPE_FLAT:
      accent_string = "FLAT";
      break;
    case ACCENT_TYPE_FALL:
      accent_string = "FALL";
      break;
  }
  sprintf(buf, "AC:%s", accent_string);
  display_text(buf, 0, 104, fg, bg, 0);
}

static void state_render_phrase(state_t *state, int fg, int bg) {
  char buf[16];
  sprintf(buf, "PH:%02d/%02d", state->phrase.playback_index + 1, state->phrase.length);
  display_text(buf, 64, 112, fg, bg, 0);
}

static void state_render_sequence(state_t *state, int fg, int bg) {
  char buf[16];
  sequence_t *sequence = state_current_playback_sequence(state);
  sprintf(buf, "SQ:%02d/%02d", state->playback_index.step + 1, sequence->length);
  display_text(buf, 64, 104, fg, bg, 0);
}

static void state_render_indices(state_t *state, int fg, int bg) {
  char buf0[5] = {'E', 'D', ':', '1' + state->edit_sequence_index, '\0'};
  display_text(buf0, 48, 0, fg, bg, 0);
  char buf1[5] = {'P', 'L', ':', '1' + state->playback_index.sequence, '\0'};
  display_text(buf1, 48, 8, fg, bg, 0);
}

static void state_render_octave(state_t *state, int fg, int bg) {
  char buf[2] = {0};
  display_text("OCT:", 88, 0, fg, bg, 0);
  display_text("OCT:", 88, 8, fg, bg, 0);
  buf[0] = '0' + state->octave;
  display_text(buf, 120, 0, fg, bg, 0);
  buf[0]++;
  display_text(buf, 120, 8, fg, bg, 0);
}

static void render_cursor_at(int index, char cursor_char, int fg, int bg) {
  int cursor_x = ((index * 2) / MAX_SEQUENCE_LENGTH) * 64;
  int cursor_y = SEQUENCE_TOP_Y + ((index % (MAX_SEQUENCE_LENGTH / 2)) * 8);
  char buf[] = {cursor_char, '\0'};
  display_text(buf, cursor_x, cursor_y, fg, bg, 0);
}

static void state_render_playback_cursor(state_t *state, char cursor_char, int fg, int bg) {
  int index = 0;
  switch (state->table_mode) {
    case TABLE_MODE_SEQUENCE:
      index = state->playback_index.step;
      break;
    case TABLE_MODE_PHRASE:
      index = state->phrase.playback_index;
      break;
  }
  render_cursor_at(index, cursor_char, fg, bg);
}

static void state_render_step(state_t *state, int step_index, int fg, int bg) {
  int x = ((step_index * 2) / MAX_SEQUENCE_LENGTH) * 64;
  int y = SEQUENCE_TOP_Y + ((step_index % (MAX_SEQUENCE_LENGTH / 2)) * 8);
  sequence_t *sequence = state_current_edit_sequence(state);
  if (step_index >= sequence->length) {
    display_text("        ", x, y, WHITE, BLACK, 0);
    return;
  }
  char buf[16];
  int index_fg = GREY;
  if (state_current_sequence_edit_index(state) == step_index) {
    bg = BLUE;
    index_fg = fg;
  }
  sprintf(buf, "%02d", step_index + 1);
  display_text(buf, x + 8, y, index_fg, bg, 0);
  step_t *step = &sequence->steps[step_index];
  if (step_has_enable(step)) {
    const char *name = note_name(step->note_index);
    uint8_t octave = note_octave(step->note_index);
    sprintf(buf, "%s%d", name, octave);
    display_text(buf, x + 24, y, fg, bg, 0);
  } else {
    display_text(" -  ", x + 24, y, fg, bg, 0);
  }
  char accent = step_has_accent(step) ? 'A' : ' ';
  char glide = step_has_glide(step) ? 'G' : ' ';
  int flag_fg = GREEN;
  sprintf(buf, "%c%c", accent, glide);
  display_text(buf, x + 48, y, flag_fg, bg, 0);
}

static void state_render_setting(state_t *state, int fg, int bg) {
  char buf[16];
  int y = 96;
  switch (state->setting_field) {
    case SETTING_FIELD_NONE:
      // Clear the screen region where the setting is displayed.
      sprintf(buf, "               ");
      break;
    case SETTING_FIELD_TEMPO_BPM:
      sprintf(buf, "TEMPO: %3u BPM", state->tempo_bpm);
      break;
    case SETTING_FIELD_GATE_DURATION_RATIO:
      sprintf(buf, "GATE: %3u/255 ", state->gate_duration_ratio);
      break;
    case SETTING_FIELD_GLIDE_DURATION_RATIO:
      sprintf(buf, "GLIDE: %3u/255", state->glide_duration_ratio);
      break;
    case SETTING_FIELD_ACCENT_DURATION_RATIO:
      sprintf(buf, "ACCDUR: %3u/255", state->accent_duration_ratio);
      break;
    case SETTING_FIELD_ACCENT_SIZE:
      sprintf(buf, "ACCSIZ: %3u/255", state->accent_size);
      break;
    case SETTING_FIELD_LENGTH: {
      switch (state->table_mode) {
        case TABLE_MODE_SEQUENCE:
          sequence_t *sequence = state_current_edit_sequence(state);
          sprintf(buf, "LENGTH: %3u/16", sequence->length);
          break;
        case TABLE_MODE_PHRASE:
          sprintf(buf, "LENGTH: %3u/16", state->phrase.length);
          break;
      }
      break;
    }
  }
  display_text(buf, 0, y, fg, bg, 0);
}

static void state_render_sequence_table(state_t *state) {
  int fg = WHITE;
  int bg = BLACK;
  state_render_mode(state, fg, bg);
  state_render_indices(state, fg, bg);
  state_render_octave(state, fg, bg);
  bool is_playback_cursor_on_current_sequence =
    state->playback_index.sequence == state->edit_sequence_index;
  for (int i = 0; i < MAX_SEQUENCE_LENGTH; i++) {
    state_render_step(state, i, fg, bg);
    if (is_playback_cursor_on_current_sequence) {
      char cursor = (i == state->playback_index.step) ? '>' : ' ';
      render_cursor_at(i, cursor, fg, bg);
    }
  }
  state_render_clock_source(state, fg, bg);
  state_render_accent_type(state, fg, bg);
  state_render_phrase(state, fg, bg);
  state_render_sequence(state, fg, bg);
  state_render_edit_mode(state, fg, bg);
}

static void state_render_phrase_entry(state_t *state, int index, int fg, int bg) {
  int x = ((index * 2) / MAX_SEQUENCE_LENGTH) * 64;
  int y = SEQUENCE_TOP_Y + ((index % (MAX_SEQUENCE_LENGTH / 2)) * 8);
  if (index >= state->phrase.length) {
    display_text("        ", x, y, WHITE, BLACK, 0);
    return;
  }
  char buf[16];
  int index_fg = GREY;
  if (state->phrase.edit_index == index) {
    bg = RED;
    index_fg = fg;
  }
  int sequence_index = state->phrase.sequence_indices[index];
  sprintf(buf, "%02d SQ%02d", index + 1, sequence_index + 1);
  display_text(buf, x + 8, y, index_fg, bg, 0);
}

static void state_render_phrase_table(state_t *state) {
  int fg = WHITE;
  int bg = BLACK;
  state_render_mode(state, fg, bg);
  state_render_indices(state, fg, bg);
  state_render_octave(state, fg, bg);
  for (int i = 0; i < MAX_SEQUENCE_LENGTH; i++) {
    state_render_phrase_entry(state, i, fg, bg);
    char cursor = (i == state->phrase.playback_index) ? '>' : ' ';
    render_cursor_at(i, cursor, fg, bg);
  }
  state_render_clock_source(state, fg, bg);
  state_render_accent_type(state, fg, bg);
  state_render_phrase(state, fg, bg);
  state_render_sequence(state, fg, bg);
  state_render_edit_mode(state, fg, bg);
}

static void state_render(state_t *state) {
  switch (state->table_mode) {
    case TABLE_MODE_SEQUENCE:
      state_render_sequence_table(state);
      break;
    case TABLE_MODE_PHRASE:
      state_render_phrase_table(state);
      break;
  }
}

static void render_splash(void) {
  display_clear(MAGENTA);
  display_text("PURPLE", 20, 20, WHITE, BLACK, 1);
  display_text("EARTH", 30, 40, WHITE, BLACK, 1);
  display_text("HYPOTH-", 10, 60, WHITE, BLACK, 1);
  display_text("ESIS", 50, 80, WHITE, BLACK, 1);
}

static state_t state_curr;

static void handle_command(command_t command) {
  // There's not enough memory to keep a copy of the state in .bss so it's
  // copied from the global current state on each command.
  state_t state_prev;
  memcpy(&state_prev, &state_curr, sizeof(state_t));
  int fg = WHITE;
  int bg = BLACK;
  state_apply_command(&state_curr, command);
  switch (command.typ) {
    case COMMAND_HELLO: {
      dprintf("Hello, World!\n\r");
      break;
    }
    case COMMAND_SHOW_SPLASH: {
      render_splash();
      break;
    }
    case COMMAND_SHOW_UI: {
      display_clear(bg);
      state_render(&state_curr);
      break;
    }
    case COMMAND_SET_NOTE: {
      uint8_t note_index = command.args.set_note.note_index;
      char buf[4];
      sprintf(buf, "%s%d", note_name(note_index), note_octave(note_index));
      display_text(buf, 0, 0, fg, bg, 1);
      break;
    }
    case COMMAND_SET_PLAYBACK_INDEX: {
      // Clear the playback cursor at its previous position.
      state_render_playback_cursor(&state_prev, ' ', fg, bg);
      if (
        state_curr.table_mode == TABLE_MODE_PHRASE ||
        state_curr.playback_index.sequence == state_curr.edit_sequence_index) {
        // Render the playback cursor at its current position but only if the
        // playback cursor in within the currently edited sequence.
        state_render_playback_cursor(&state_curr, '>', fg, bg);
      }
      state_render_phrase(&state_curr, fg, bg);
      state_render_sequence(&state_curr, fg, bg);
      state_render_indices(&state_curr, fg, bg);
      break;
    }
    case COMMAND_SET_EDIT_INDEX: {
      // Clear the edit cursor at its previous position.
      state_render_step(&state_curr, state_current_sequence_edit_index(&state_prev), WHITE, BLACK);
      // Render the edit cursor at its current position.
      state_render_step(&state_curr, state_current_sequence_edit_index(&state_curr), WHITE, BLACK);
      break;
    }
    case COMMAND_SET_STEP_NOTE: {
      uint8_t step_index = command.args.set_step_note.step_index.step;
      state_render_step(&state_curr, step_index, fg, bg);
      break;
    }
    case COMMAND_CLEAR_STEP_NOTE: {
      uint8_t step_index = command.args.set_step_note.step_index.step;
      state_render_step(&state_curr, step_index, fg, bg);
      break;
    }
    case COMMAND_SET_STEP_FLAGS: {
      uint8_t step_index = command.args.set_step_flags.step_index.step;
      state_render_step(&state_curr, step_index, fg, bg);
      break;
    }
    case COMMAND_SET_LIVE_FLAGS: {
      if (state_curr.mode == MODE_PROGRAM_OR_LIVE && state_curr.live) {
        state_render_live_flags(&state_curr);
      }
      break;
    }
    case COMMAND_CLEAR_SEQUENCE: {
      state_render(&state_curr);
      break;
    }
    case COMMAND_SET_MODE: {
      state_render_mode(&state_curr, fg, bg);
      if (state_curr.mode == MODE_PROGRAM_OR_LIVE && state_curr.live) {
        state_render_live_flags(&state_curr);
      }
      break;
    }
    case COMMAND_SET_LIVE: {
      state_render_mode(&state_curr, fg, bg);
      if (state_curr.mode == MODE_PROGRAM_OR_LIVE && state_curr.live) {
        state_render_live_flags(&state_curr);
      }
      break;
    }
    case COMMAND_SETTING_FIELD: {
      state_render_setting(&state_curr, fg, bg);
      break;
    }
    case COMMAND_SET_FIELD: {
      if (command.args.set_field.setting_field == SETTING_FIELD_LENGTH) {
        switch (state_curr.table_mode) {
          case TABLE_MODE_SEQUENCE: {
            sequence_t *sequence_prev = state_current_edit_sequence(&state_prev);
            sequence_t *sequence_curr = state_current_edit_sequence(&state_curr);
            uint8_t original_length = sequence_prev->length;
            uint8_t min_length = MIN_NAIVE(original_length, sequence_curr->length);
            uint8_t max_length = MAX_NAIVE(original_length, sequence_curr->length);
            for (uint8_t i = min_length; i < max_length; i++) {
              state_render_step(&state_curr, i, fg, bg);
            }
            state_render_sequence(&state_curr, fg, bg);
            break;
          }
          case TABLE_MODE_PHRASE: {
            uint8_t original_length = state_prev.phrase.length;
            uint8_t min_length = MIN_NAIVE(original_length, state_curr.phrase.length);
            uint8_t max_length = MAX_NAIVE(original_length, state_curr.phrase.length);
            for (uint8_t i = min_length; i < max_length; i++) {
              state_render_phrase_entry(&state_curr, i, fg, bg);
            }
            state_render_phrase(&state_curr, fg, bg);
            break;
          }
        }
      }
      state_render_setting(&state_curr, fg, bg);
      break;
    }
    case COMMAND_SET_CLOCK: {
      state_render_clock_state(&state_curr, fg, bg);
      break;
    }
    case COMMAND_SET_CLOCK_SOURCE: {
      state_render_clock_source(&state_curr, fg, bg);
      break;
    }
    case COMMAND_SET_OCTAVE: {
      state_render_octave(&state_curr, fg, bg);
      break;
    }
    case COMMAND_SET_EDIT_MODE: {
      state_render_edit_mode(&state_curr, fg, bg);
      break;
    }
    case COMMAND_SET_ACCENT_TYPE: {
      state_render_accent_type(&state_curr, fg, bg);
      break;
    }
    case COMMAND_SET_EDIT_SEQUENCE: {
      state_render(&state_curr);
      break;
    }
    case COMMAND_SET_TABLE_MODE: {
      state_render(&state_curr);
      break;
    }
    case COMMAND_SET_PHRASE_EDIT_INDEX: {
      // Clear the edit cursor at its previous position.
      state_render_phrase_entry(&state_curr, state_prev.phrase.edit_index, WHITE, BLACK);
      // Render the edit cursor at its current position.
      state_render_phrase_entry(&state_curr, state_curr.phrase.edit_index, WHITE, BLACK);
      break;
    }
    case COMMAND_SET_PHRASE_ENTRY: {
      state_render_phrase_entry(&state_curr, command.args.set_phrase_entry.phrase_index, fg, bg);
      break;
    }
  }
}

int main(void) {
  timer2_init_pwm_port_d_bit_3(DISPLAY_BACKLIGHT_BRIGHTNESS);

#ifdef DEBUG_PRINTING
  USART0_init();
#endif

  dprintf("UART initialized\n\r");

  display_init();

  state_init(&state_curr);

  dprintf("Starting TWI event handler...\n\r");

  sei();

  twi_sr(TWI_ADDRESS);

  while (1) {
    while (command_ring_prev_read_index < command_ring_next_write_index) {
      handle_command(command_ring[command_ring_prev_read_index % COMMAND_RING_SIZE]);
      command_ring_prev_read_index++;
    }
  }

  return 0;
}
