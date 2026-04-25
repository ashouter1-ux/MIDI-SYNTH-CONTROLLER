// ============================================================================
// MIDI CONTROLLER - PART 2: UTILITIES & MIDI FUNCTIONS
// ============================================================================
// File: part2_utilities_midi.h
// Contains: Utility functions, MIDI communication, initialization

// ============================================================================
// SECTION 10: UTILITY FUNCTIONS
// ============================================================================

/**
 * Dim a 16-bit color by factor k (0.0 - 1.0)
 */
uint16_t dimColor(uint16_t c, float k) {
  uint8_t r = ((c >> 11) & 0x1F) * 8;
  uint8_t g = ((c >> 5) & 0x3F) * 4;
  uint8_t b = (c & 0x1F) * 8;
  r = static_cast<uint8_t>(r * k);
  g = static_cast<uint8_t>(g * k);
  b = static_cast<uint8_t>(b * k);
  return tft.color565(r, g, b);
}

void updateStepInterval() {
  app.stepInterval = 60000 / (app.bpm * 4);
}

uint32_t getLoopLengthMs() {
  return app.stepInterval * app.transport.loopSteps;
}

int getButtonIndex(const RectButton *buttons, int count, int x, int y) {
  for (int i = 0; i < count; ++i) {
    if (x >= buttons[i].x && x <= buttons[i].x + buttons[i].w &&
        y >= buttons[i].y && y <= buttons[i].y + buttons[i].h) {
      return i;
    }
  }
  return -1;
}

int getPadIndex(int x, int y) {
  for (int i = 0; i < 16; ++i) {
    if (x >= pads[i].x && x <= pads[i].x + pads[i].w &&
        y >= pads[i].y && y <= pads[i].y + pads[i].h) {
      return i;
    }
  }
  return -1;
}

bool isTickInWindow(uint32_t eventTick, uint32_t windowStart, uint32_t windowEnd, uint32_t loopLength) {
  if (loopLength == 0) return false;
  if (windowStart < windowEnd) {
    return eventTick >= windowStart && eventTick < windowEnd;
  }
  return eventTick >= windowStart || eventTick < windowEnd;
}

// ============================================================================
// SECTION 11: MIDI FUNCTIONS
// ============================================================================

void midiNoteOn(uint8_t note, uint8_t velocity, uint8_t channel = MidiCfg::SYNTH_CH) {
  if (note > 127 || velocity > 127) return;
  MIDI.write(MidiCfg::NOTE_ON | channel);
  MIDI.write(note);
  MIDI.write(velocity);
  app.synthNotesOn[note] = true;
}

void midiNoteOff(uint8_t note, uint8_t channel = MidiCfg::SYNTH_CH) {
  if (note > 127) return;
  MIDI.write(MidiCfg::NOTE_OFF | channel);
  MIDI.write(note);
  MIDI.write(0);
  app.synthNotesOn[note] = false;
}

void midiControlChange(uint8_t cc, uint8_t value, uint8_t channel = MidiCfg::SYNTH_CH) {
  if (cc > 119 || value > 127) return;
  MIDI.write(MidiCfg::CONTROL_CHANGE | channel);
  MIDI.write(cc);
  MIDI.write(value);
}

void midiProgramChange(uint8_t program, uint8_t channel = MidiCfg::SYNTH_CH) {
  program = constrain(program, 0, 127);
  MIDI.write(MidiCfg::PROGRAM_CHANGE | channel);
  MIDI.write(program);
  app.currentProgram = program;
}

void midiDrumNote(uint8_t note, uint8_t velocity) {
  if (note > 127 || velocity > 127) return;
  MIDI.write(MidiCfg::NOTE_ON | MidiCfg::DRUMS_CH);
  MIDI.write(note);
  MIDI.write(velocity);
  MIDI.write(MidiCfg::NOTE_OFF | MidiCfg::DRUMS_CH);
  MIDI.write(note);
  MIDI.write(0);
}

void allNotesOff(uint8_t channel = MidiCfg::SYNTH_CH) {
  for (int n = 0; n < 128; ++n) {
    if (app.synthNotesOn[n]) {
      midiNoteOff(static_cast<uint8_t>(n), channel);
    }
  }
}

void stopAllNotes() {
  allNotesOff(MidiCfg::SYNTH_CH);
  for (int t = 0; t < 4; ++t) {
    memset(trackActiveNotes[t], 0, sizeof(trackActiveNotes[t]));
    recordingNoteInTrack[t] = -1;
  }
}

// ============================================================================
// SECTION 12: INITIALIZATION FUNCTIONS
// ============================================================================

void initPads() {
  int i = 0;
  for (int row = 0; row < 4; ++row) {
    for (int col = 0; col < 4; ++col) {
      pads[i].x = Ui::PAD_START_X + col * (Ui::PAD_W + Ui::PAD_GAP);
      pads[i].y = Ui::PAD_START_Y + row * (Ui::PAD_H + Ui::PAD_GAP);
      pads[i].w = Ui::PAD_W;
      pads[i].h = Ui::PAD_H;
      pads[i].note = PAD_NOTES[i];
      ++i;
    }
  }
}

void clearTracks() {
  for (int t = 0; t < 4; ++t) {
    tracks[t].eventCount = 0;
    tracks[t].recording = false;
    tracks[t].playing = false;
    tracks[t].startTime = 0;
    tracks[t].loopLength = getLoopLengthMs();
  }
}

void clearPattern() {
  memset(pattern, 0, sizeof(pattern));
}

void resetTransport() {
  app.transport.record = false;
  app.transport.play = false;
  app.transport.stepIndex = 0;
  app.transport.lastStepTime = millis();

  for (int t = 0; t < 4; ++t) {
    tracks[t].recording = false;
    tracks[t].playing = false;
  }

  stopAllNotes();
}

void initState() {
  clearPattern();
  memset(app.usbNotes, 0, sizeof(app.usbNotes));
  memset(app.synthNotesOn, 0, sizeof(app.synthNotesOn));
  for (int i = 0; i < 128; ++i) {
    app.noteTrack[i] = -1;
  }

  updateStepInterval();
  clearTracks();
  initPads();

  app.activePreset = 0;
  app.engine = ENGINE_SYNTH;
  midiProgramChange(PRESET_PROGRAMS[0], MidiCfg::SYNTH_CH);

  app.transport.loopSteps = 16;
}
