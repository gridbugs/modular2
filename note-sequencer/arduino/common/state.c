#include "command.h"
#include "state.h"

void state_init(state_t *state) {
  state->mode = MODE_PROGRAM_OR_LIVE;
  state->clock_source = CLOCK_SOURCE_EXTERNAL;
  state->clock_state = false;
  for (int i = 0; i < NUM_SEQUENCES; i++) {
    state->sequences[i].length = MAX_SEQUENCE_LENGTH;
  }
  state->playback_index.step = 0;
  state->playback_index.sequence = 0;
  state->edit_sequence_index = 0;
  state->tempo_bpm = 60;
  state->ticks_per_beat = 4;
  state->setting_field = SETTING_FIELD_NONE;
  state->gate_duration_ratio = 127;
  state->glide_duration_ratio = 16;
  state->octave = 1;
  state->live_flags = 0;
  state->edit_mode = EDIT_MODE_IN_PLACE;
  state->accent_type = ACCENT_TYPE_FLAT;
  state->accent_duration_ratio = 127;
  state->accent_size = 255;
  state->phrase.playback_index = 0;
  state->phrase.edit_index = 0;
  state->phrase.length = 4;
  state->table_mode = TABLE_MODE_SEQUENCE;
}

command_t state_command_increment_playback_index(state_t *state) {
  sequence_t *current_playback_sequence = state_current_playback_sequence(state);
  step_index_t new_playback_index = state->playback_index;
  uint8_t new_phrase_index = state->phrase.playback_index;
  new_playback_index.step += 1;
  if (new_playback_index.step >= current_playback_sequence->length) {
    new_phrase_index = (new_phrase_index + 1) % state->phrase.length;
    new_playback_index.step = 0;
    new_playback_index.sequence = state->phrase.sequence_indices[new_phrase_index];
  }
  return command_set_playback_index(new_playback_index, new_phrase_index);
}

command_t state_command_add_to_edit_index(state_t *state, int8_t delta) {
  switch (state->table_mode) {
    case TABLE_MODE_SEQUENCE: {
      sequence_t *current_edit_sequence = state_current_edit_sequence(state);
      int8_t new_step_index = ((int8_t)state_current_sequence_edit_index(state)) + delta;
      while (new_step_index < 0) {
        new_step_index += current_edit_sequence->length;
      }
      new_step_index = new_step_index % current_edit_sequence->length;
      return command_set_edit_index(step_index(state->edit_sequence_index, new_step_index));
    }
    case TABLE_MODE_PHRASE: {
      int8_t new_index = ((int8_t)state->phrase.edit_index) + delta;
      while (new_index < 0) {
        new_index += state->phrase.length;
      }
      new_index = new_index % state->phrase.length;
      return command_set_phrase_edit_index(new_index);
    }
  }
  __builtin_unreachable();
}

command_t state_command_toggle_flags(state_t *state, uint8_t flags) {
  if (state->mode == MODE_PROGRAM_OR_LIVE && state->live) {
    state->live_flags ^= flags;
    return command_set_live_flags(state->live_flags);
  } else {
    step_t *step = state_current_edit_step_ptr(state);
    step->flags ^= flags;
    return command_set_step_flags(state_edit_index(state), step->flags);
  }
}

command_t state_command_number_key(state_t *state, uint8_t number) {
  switch (state->table_mode) {
    case TABLE_MODE_SEQUENCE:
      return command_set_edit_sequence(number);
    case TABLE_MODE_PHRASE:
      return command_set_phrase_entry(state->phrase.edit_index, number);
  }
  __builtin_unreachable();
}

void state_clear_sequence(state_t *state) {
  state->edit_sequence_index = 0;
  state->playback_index.step = 0;
  state->playback_index.sequence = 0;
  for (int i = 0; i < NUM_SEQUENCES; i++) {
    sequence_t *sequence = &state->sequences[i];
    sequence->edit_step_index = 0;
    for (int j = 0; j < MAX_SEQUENCE_LENGTH; j++) {
      step_t *step = &sequence->steps[j];
      step->flags = 0;
    }
  }
}

step_t *state_current_edit_step_ptr(state_t *state) {
  sequence_t *current_edit_sequence = state_current_edit_sequence(state);
  return &current_edit_sequence->steps[current_edit_sequence->edit_step_index];
}

step_t state_current_playback_step(state_t *state) {
  return state_current_playback_sequence(state)->steps[state->playback_index.step];
}

bool state_current_has_glide(state_t *state) {
  if (state_is_live(state)) {
    return state_live_has_glide(state);
  } else {
    return state_current_playback_step(state).flags & FLAG_GLIDE;
  }
}

bool state_current_has_accent(state_t *state) {
  if (state_is_live(state)) {
    return state_live_has_accent(state);
  } else {
    return state_current_playback_step(state).flags & FLAG_ACCENT;
  }
}

static void set_field(state_t *state, setting_field_t setting_field, uint8_t value) {
  switch (setting_field) {
    case SETTING_FIELD_TEMPO_BPM:
      state->tempo_bpm = value;
      break;
    case SETTING_FIELD_GATE_DURATION_RATIO:
      state->gate_duration_ratio = value;
      break;
    case SETTING_FIELD_GLIDE_DURATION_RATIO:
      state->glide_duration_ratio = value;
      break;
    case SETTING_FIELD_ACCENT_DURATION_RATIO:
      state->accent_duration_ratio = value;
      break;
    case SETTING_FIELD_ACCENT_SIZE:
      state->accent_size = value;
      break;
    case SETTING_FIELD_LENGTH: {
      switch (state->table_mode) {
        case TABLE_MODE_SEQUENCE:
          state_current_edit_sequence(state)->length = value;
          break;
        case TABLE_MODE_PHRASE:
          state->phrase.length = value;
          break;
      }
      break;
    }
    default:
    case SETTING_FIELD_NONE:
      break;
  }
}

void state_apply_command(state_t *state, command_t command) {
  switch (command.typ) {
    case COMMAND_HELLO:
    case COMMAND_SHOW_SPLASH:
    case COMMAND_SHOW_UI:
    case COMMAND_SET_NOTE:
      break;
    case COMMAND_SET_PLAYBACK_INDEX:
      state->playback_index = command.args.set_playback_index.step_index;
      state->phrase.playback_index = command.args.set_playback_index.phrase_index;
      break;
    case COMMAND_SET_EDIT_INDEX:
      step_index_t step_index = command.args.set_edit_index.step_index;
      state->edit_sequence_index = step_index.sequence;
      sequence_t *current_edit_sequence = &state->sequences[step_index.sequence];
      current_edit_sequence->edit_step_index = step_index.step;
      break;
    case COMMAND_SET_STEP_NOTE: {
      step_index_t step_index = command.args.set_step_note.step_index;
      step_t *step = state_get_step(state, step_index);
      step->note_index = command.args.set_step_note.note_index;
      step->flags |= FLAG_ENABLE;
      break;
    }
    case COMMAND_CLEAR_STEP_NOTE: {
      step_index_t step_index = command.args.set_step_note.step_index;
      step_t *step = state_get_step(state, step_index);
      step->flags &= ~FLAG_ENABLE;
      break;
    }
    case COMMAND_SET_STEP_FLAGS: {
      step_index_t step_index = command.args.set_step_flags.step_index;
      step_t *step = state_get_step(state, step_index);
      step->flags = command.args.set_step_flags.flags;
      break;
    }
    case COMMAND_SET_LIVE_FLAGS:
      state->live_flags = command.args.set_live_flags.flags;
      break;
    case COMMAND_CLEAR_SEQUENCE:
      state_clear_sequence(state);
      break;
    case COMMAND_SET_MODE:
      state->mode = command.args.set_mode.mode;
      break;
    case COMMAND_SET_LIVE:
      state->live = command.args.set_live.live;
      break;
    case COMMAND_SETTING_FIELD:
      state->setting_field = command.args.setting_field.setting_field;
      break;
    case COMMAND_SET_FIELD:
      set_field(state, command.args.set_field.setting_field, command.args.set_field.value);
      break;
    case COMMAND_SET_CLOCK:
      state->clock_state = command.args.set_clock.clock_state;
      break;
    case COMMAND_SET_CLOCK_SOURCE:
      state->clock_source = command.args.set_clock_source.clock_source;
      break;
    case COMMAND_SET_OCTAVE:
      state->octave = command.args.set_octave.octave;
      break;
    case COMMAND_SET_EDIT_MODE:
      state->edit_mode = command.args.set_edit_mode.edit_mode;
      break;
    case COMMAND_SET_ACCENT_TYPE:
      state->accent_type = command.args.set_accent_type.accent_type;
      break;
    case COMMAND_SET_EDIT_SEQUENCE:
      state->edit_sequence_index = command.args.set_edit_sequence.edit_sequence_index;
      break;
    case COMMAND_SET_TABLE_MODE:
      state->table_mode = command.args.set_table_mode.table_mode;
      break;
    case COMMAND_SET_PHRASE_EDIT_INDEX:
      state->phrase.edit_index = command.args.set_phrase_edit_index.phrase_edit_index;
      break;
    case COMMAND_SET_PHRASE_ENTRY:
      state->phrase.sequence_indices[command.args.set_phrase_entry.phrase_index] =
        command.args.set_phrase_entry.sequence_index;
      break;
  }
}
