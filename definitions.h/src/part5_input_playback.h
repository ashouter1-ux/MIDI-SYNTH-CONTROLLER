// ============================================================================
// MIDI CONTROLLER - PART 5: INPUT & PLAYBACK
// ============================================================================
// File: part5_input_playback.h
// Contains: Encoder input, USB MIDI handler, playback engine

// ============================================================================
// SECTION 22: ENCODER INPUT HANDLING
// ============================================================================

void updateEncoder() {
  const uint32_t now = millis();
  if (now - app.encoder.lastChange < Timing::DEBOUNCE_MS) {
    return;
  }

  const int a = digitalRead(Pins::ENC_A);
  const int b = digitalRead(Pins::ENC_B);

  if (app.encoder.lastA == LOW && a == HIGH) {
    const int dir = (b != a) ? 1 : -1;
    app.bpm = constrain(app.bpm + dir * app.bpmStep, 20, 300);
    updateStepInterval();
    
    uint32_t newLoopMs = getLoopLengthMs();
    for (int t = 0; t < 4; ++t) {
      if (!tracks[t].recording) {
        tracks[t].loopLength = newLoopMs;
      }
    }
    
    if (app.page == PAGE_PADS) {
      drawPadsInfo();
    }
    app.encoder.lastChange = now;
  }

  app.encoder.lastA = a;
}

void updateEncoderButton() {
  const uint32_t now = millis();
  if (now - app.encoder.lastButtonChange < Timing::DEBOUNCE_MS) {
    return;
  }

  const int sw = digitalRead(Pins::ENC_SW);
  if (app.encoder.buttonState == HIGH && sw == LOW) {
    if (app.bpmStep == 1) {
      app.bpmStep = 5;
    } else if (app.bpmStep == 5) {
      app.bpmStep = 10;
    } else if (app.bpmStep == 10) {
      app.bpmStep = 20;
    } else {
      app.bpmStep = 1;
    }

    if (app.page == PAGE_PADS) {
      drawPadsInfo();
    }

    app.encoder.lastButtonChange = now;
  }

  app.encoder.buttonState = sw;
}

// ============================================================================
// SECTION 23: USB MIDI HANDLER
// ============================================================================

void onMidiMessage(const uint8_t (&data)[4]) {
  const uint8_t cin = data[0] & 0x0F;
  const uint8_t d1 = data[2];
  const uint8_t d2 = data[3];

  // NOTE ON
  if (cin == 0x9 && d2 > 0) {
    if (d1 >= 128) return;

    app.usbNotes[d1] = true;
    midiNoteOn(d1, d2, MidiCfg::SYNTH_CH);

    const int t = app.activeTrack;
    if (t >= 0 && t < 4 && tracks[t].recording) {
      
      // Close previous note if still open
      if (recordingNoteInTrack[t] >= 0 && recordingNoteInTrack[t] != d1) {
        for (int i = tracks[t].eventCount - 1; i >= 0; --i) {
          TrackEvent &event = tracks[t].events[i];
          if (event.note == recordingNoteInTrack[t] && event.duration == 0) {
            uint32_t nowTick = millis() - tracks[t].startTime;
            event.duration = max(1UL, nowTick - event.startTick);
            break;
          }
        }
      }

      // Add new note
      if (tracks[t].eventCount < 96) {
        TrackEvent &event = tracks[t].events[tracks[t].eventCount++];
        const uint32_t nowTick = millis() - tracks[t].startTime;
        event.note = d1;
        event.velocity = d2;
        event.startTick = min(nowTick, tracks[t].loopLength);
        event.duration = 0;
        
        recordingNoteInTrack[t] = d1;
        app.noteTrack[d1] = t;
      }
    }
    return;
  }

  // NOTE OFF
  if (cin == 0x8 || (cin == 0x9 && d2 == 0)) {
    if (d1 >= 128) return;

    app.usbNotes[d1] = false;
    midiNoteOff(d1, MidiCfg::SYNTH_CH);

    const int t = app.noteTrack[d1];
    if (t >= 0 && t < 4 && tracks[t].recording) {
      for (int i = tracks[t].eventCount - 1; i >= 0; --i) {
        TrackEvent &event = tracks[t].events[i];
        
        if (event.note == d1 && event.duration == 0) {
          uint32_t nowTick = millis() - tracks[t].startTime;
          event.duration = max(1UL, nowTick - event.startTick);
          
          if (recordingNoteInTrack[t] == d1) {
            recordingNoteInTrack[t] = -1;
          }
          break;
        }
      }
    }
    
    app.noteTrack[d1] = -1;
    return;
  }

  // CONTROL CHANGE
  if (cin == 0xB) {
    if (d1 == 10) {
      midiProgramChange(d2, MidiCfg::SYNTH_CH);
      if (app.page == PAGE_SYNTH) {
        drawHeader();
      }
      return;
    }

    for (uint8_t i = 0; i < 5; ++i) {
      if (d1 == BAR_SOURCE_CC[i]) {
        app.barValues[i] = d2;
        if (app.page == PAGE_SYNTH) {
          drawBar(i);
        }
        midiControlChange(BAR_TARGET_CC[i], d2, MidiCfg::SYNTH_CH);
        return;
      }
    }

    if (d1 == MidiCfg::CC_RESONANCE || d1 == MidiCfg::CC_MOD || d1 == MidiCfg::CC_VOLUME) {
      midiControlChange(d1, d2, MidiCfg::SYNTH_CH);
    }
    return;
  }

  // PROGRAM CHANGE
  if (cin == 0xC) {
    midiProgramChange(d1, MidiCfg::SYNTH_CH);
    if (app.page == PAGE_SYNTH) {
      drawHeader();
    }
    return;
  }

  // PITCH BEND
  if (cin == 0xE) {
    MIDI.write(MidiCfg::PITCH_BEND | MidiCfg::SYNTH_CH);
    MIDI.write(d1);
    MIDI.write(d2);
  }
}

// ============================================================================
// SECTION 24: TRACK PLAYBACK
// ============================================================================

void updateTrackPlayback() {
  if (!app.transport.play) {
    return;
  }

  const uint32_t now = millis();
  if (now - app.transport.lastStepTime < app.stepInterval) {
    return;
  }

  app.transport.lastStepTime = now;

  for (int t = 0; t < 4; ++t) {
    if (!tracks[t].playing || tracks[t].loopLength == 0) {
      continue;
    }

    const uint32_t tick = (now - tracks[t].startTime) % tracks[t].loopLength;
    const uint32_t prevTick = (tick + tracks[t].loopLength - app.stepInterval) % tracks[t].loopLength;

    for (uint8_t i = 0; i < tracks[t].eventCount; ++i) {
      const TrackEvent &event = tracks[t].events[i];
      const uint32_t offTick = (event.startTick + event.duration) % tracks[t].loopLength;

      bool shouldNoteOn = isTickInWindow(event.startTick, prevTick, tick, tracks[t].loopLength);
      bool shouldNoteOff = isTickInWindow(offTick, prevTick, tick, tracks[t].loopLength);

      if (shouldNoteOn && !trackActiveNotes[t][event.note]) {
        midiNoteOn(event.note, event.velocity, MidiCfg::SYNTH_CH);
        trackActiveNotes[t][event.note] = true;
      }

      if (shouldNoteOff && trackActiveNotes[t][event.note]) {
        midiNoteOff(event.note, MidiCfg::SYNTH_CH);
        trackActiveNotes[t][event.note] = false;
      }
    }
  }

  if (app.transport.stepIndex < app.transport.loopSteps) {
    for (int p = 0; p < 16; ++p) {
      if (pattern[app.transport.stepIndex][p]) {
        midiDrumNote(pads[p].note, 110);
      }
    }
  }

  app.transport.stepIndex = (app.transport.stepIndex + 1) % app.transport.loopSteps;

  if (app.page == PAGE_SYNTH || app.page == PAGE_PADS) {
    drawStepIndicator();
  }

  if (app.page == PAGE_PADS) {
    drawPadsGrid();
  }
}

// ============================================================================
// SECTION 25: PAD HOLD HANDLING
// ============================================================================

void updateHeldPad(bool touchedNow) {
  if (app.touch.heldPad < 0) {
    return;
  }

  if (!touchedNow) {
    app.touch.heldPad = -1;
    if (app.page == PAGE_PADS) {
      drawPadsGrid();
    }
    return;
  }

  const TS_Point p = touch.getPoint();
  const int hx = constrain(map(p.x, TouchCal::MIN_X, TouchCal::MAX_X, 0, 319), 0, 319);
  const int hy = constrain(map(p.y, TouchCal::MIN_Y, TouchCal::MAX_Y, 0, 239), 0, 239);

  const Pad &heldPad = pads[app.touch.heldPad];
  if (!(hx >= heldPad.x && hx <= heldPad.x + heldPad.w &&
        hy >= heldPad.y && hy <= heldPad.y + heldPad.h)) {
    app.touch.heldPad = -1;
    if (app.page == PAGE_PADS) {
      drawPadsGrid();
    }
    return;
  }

  if (millis() - app.touch.lastRepeatTime > Timing::PAD_DEBOUNCE_MS) {
    midiDrumNote(pads[app.touch.heldPad].note, 110);
    app.touch.lastRepeatTime = millis();
  }
}
