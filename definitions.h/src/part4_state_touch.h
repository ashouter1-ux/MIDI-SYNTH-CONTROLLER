// ============================================================================
// MIDI CONTROLLER - PART 4: STATE MANAGEMENT & TOUCH HANDLING
// ============================================================================
// File: part4_state_touch.h
// Contains: Preset management, loop length, touch handlers

// ============================================================================
// SECTION 17: PRESET & STATE MANAGEMENT
// ============================================================================

void applyPreset(int presetIndex) {
  if (presetIndex < 0 || presetIndex >= 5) {
    return;
  }

  app.activePreset = presetIndex;
  app.engine = (presetIndex <= 2) ? ENGINE_SYNTH : ENGINE_PADS;
  midiProgramChange(PRESET_PROGRAMS[presetIndex], MidiCfg::SYNTH_CH);

  if (app.page == PAGE_SYNTH) {
    drawHeader();
    for (int i = 8; i <= 11; ++i) {
      drawSynthButton(i);
    }
  } else if (app.page == PAGE_XY) {
    drawPresetButtons();
  }
}

void setLoopLength(uint8_t steps) {
  if (steps != 4 && steps != 8 && steps != 16 && steps != 32) {
    return;
  }

  app.transport.loopSteps = steps;
  
  uint32_t newLoopMs = getLoopLengthMs();
  for (int t = 0; t < 4; ++t) {
    tracks[t].loopLength = newLoopMs;
    if (!tracks[t].recording) {
      tracks[t].eventCount = 0;
    }
  }

  clearPattern();
  app.transport.stepIndex = 0;
  app.transport.lastStepTime = millis();

  if (app.page == PAGE_SYNTH) {
    drawHeader();
    drawStepIndicator();
    for (int i = 12; i <= 15; ++i) {
      drawSynthButton(i);
    }
  } else if (app.page == PAGE_PADS) {
    drawPadsInfo();
  }
}

// ============================================================================
// SECTION 18: TOUCH HANDLING - SYNTH PAGE
// ============================================================================

void handleBarTouch(int x, int y) {
  for (uint8_t i = 0; i < 5; ++i) {
    const int bx = Ui::BAR_X_START + i * (Ui::BAR_W + Ui::BAR_GAP);
    if (x >= bx && x <= bx + Ui::BAR_W && y >= Ui::BAR_Y && y <= Ui::BAR_Y + Ui::BAR_H) {
      const uint8_t value = constrain(map(y, Ui::BAR_Y + Ui::BAR_H, Ui::BAR_Y, 0, 127), 0, 127);
      app.barValues[i] = value;
      drawBar(i);
      midiControlChange(BAR_TARGET_CC[i], value, MidiCfg::SYNTH_CH);
      return;
    }
  }
}

void handleSynthButtons(int x, int y) {
  const int idx = getButtonIndex(synthButtons, 16, x, y);
  if (idx < 0) {
    return;
  }

  switch (idx) {
    case 0:  // REC
      app.transport.record = !app.transport.record;
      if (!app.transport.record) {
        for (int t = 0; t < 4; ++t) {
          tracks[t].recording = false;
        }
      }
      drawSynthButton(0);
      break;

    case 1:  // PLAY
      app.transport.play = !app.transport.play;
      if (app.transport.play) {
        app.transport.lastStepTime = millis();
        for (int t = 0; t < 4; ++t) {
          if (tracks[t].playing) {
            tracks[t].startTime = millis();
          }
        }
      }
      drawSynthButton(1);
      drawStepIndicator();
      break;

    case 2:  // STOP
      stopAllNotes();
      app.transport.play = false;
      app.transport.stepIndex = 0;
      drawSynthPage();
      break;

    case 3:  // CLEAR
      clearTracks();
      clearPattern();
      resetTransport();
      drawSynthPage();
      break;

    default:
      if (idx >= 4 && idx <= 7) {  // T1-T4
        const int t = idx - 4;
        app.activeTrack = t;

        if (app.transport.record) {
          tracks[t].eventCount = 0;
          tracks[t].recording = true;
          tracks[t].playing = true;
          tracks[t].startTime = millis();
          tracks[t].loopLength = getLoopLengthMs();
          app.transport.play = true;
        }

        for (int i = 4; i <= 7; ++i) {
          drawSynthButton(i);
        }
        drawSynthButton(1);
      } else if (idx >= 8 && idx <= 11) {  // P1-P4
        applyPreset(idx - 8);
      } else if (idx >= 12 && idx <= 15) {  // Loop length
        const uint8_t loopSteps[] = {32, 16, 8, 4};
        setLoopLength(loopSteps[idx - 12]);
      }
      break;
  }
}

// ============================================================================
// SECTION 19: TOUCH HANDLING - PADS PAGE
// ============================================================================

void triggerPad(int padIndex) {
  if (padIndex < 0 || padIndex >= 16) {
    return;
  }

  if (app.transport.record && app.transport.play) {
    if (app.transport.stepIndex < app.transport.loopSteps) {
      pattern[app.transport.stepIndex][padIndex] = true;
    }
  } else {
    if (millis() - app.touch.lastPadHitTime > Timing::PAD_DEBOUNCE_MS) {
      midiDrumNote(pads[padIndex].note, 110);
      app.touch.lastPadHitTime = millis();
    }
  }

  app.touch.heldPad = padIndex;
  app.touch.lastRepeatTime = millis();
}

void handlePadsPageTouch(int x, int y) {
  const int transportIdx = getButtonIndex(transportButtons, 4, x, y);
  if (transportIdx >= 0) {
    switch (transportIdx) {
      case 0:  // REC
        app.transport.record = !app.transport.record;
        drawTransportButton(0);
        drawStepIndicator();
        return;
      case 1:  // PLAY
        app.transport.play = !app.transport.play;
        if (app.transport.play) {
          app.transport.lastStepTime = millis();
        }
        drawTransportButton(1);
        drawStepIndicator();
        return;
      case 2:  // STOP
        stopAllNotes();
        app.transport.play = false;
        app.transport.stepIndex = 0;
        drawPadsPage();
        return;
      case 3:  // CLEAR
        clearPattern();
        stopAllNotes();
        app.transport.record = false;
        app.transport.play = false;
        app.transport.stepIndex = 0;
        drawPadsPage();
        return;
    }
  }

  const int padIdx = getPadIndex(x, y);
  if (padIdx >= 0) {
    triggerPad(padIdx);
  }
}

// ============================================================================
// SECTION 20: TOUCH HANDLING - XY PAGE
// ============================================================================

void handleXYTouch(int x, int y) {
  if (x >= Ui::XY_PAD_X && x <= Ui::XY_PAD_X + Ui::XY_PAD_W &&
      y >= Ui::XY_PAD_Y && y <= Ui::XY_PAD_Y + Ui::XY_PAD_H) {
    
    clearXYCursor();

    const int targetX = map(x, Ui::XY_PAD_X, Ui::XY_PAD_X + Ui::XY_PAD_W, 0, 127);
    const int targetY = map(y, Ui::XY_PAD_Y, Ui::XY_PAD_Y + Ui::XY_PAD_H, 0, 127);

    app.xy.smoothX += (targetX - app.xy.smoothX) * app.xy.inertia;
    app.xy.smoothY += (targetY - app.xy.smoothY) * app.xy.inertia;
    app.xy.valueX = constrain(static_cast<int>(app.xy.smoothX), 0, 127);
    app.xy.valueY = constrain(static_cast<int>(app.xy.smoothY), 0, 127);

    if (app.engine == ENGINE_SYNTH) {
      midiControlChange(MidiCfg::CC_CUTOFF, map(app.xy.valueX, 0, 127, 30, 127), MidiCfg::SYNTH_CH);
      midiControlChange(MidiCfg::CC_RESONANCE, map(app.xy.valueX, 0, 127, 10, 110), MidiCfg::SYNTH_CH);
      midiControlChange(MidiCfg::CC_MOD, app.xy.valueY, MidiCfg::SYNTH_CH);
      midiControlChange(MidiCfg::CC_REVERB, map(app.xy.valueY, 0, 127, 20, 100), MidiCfg::SYNTH_CH);
    } else {
      midiControlChange(MidiCfg::CC_REVERB, app.xy.valueX, MidiCfg::SYNTH_CH);
      midiControlChange(MidiCfg::CC_CHORUS, app.xy.valueY, MidiCfg::SYNTH_CH);
    }

    const int px = map(app.xy.valueX, 0, 127, Ui::XY_PAD_X + 2, Ui::XY_PAD_X + Ui::XY_PAD_W - 3);
    const int py = map(app.xy.valueY, 0, 127, Ui::XY_PAD_Y + 2, Ui::XY_PAD_Y + Ui::XY_PAD_H - 3);
    drawXYCursor(px, py);
    return;
  }

  const int presetIdx = getButtonIndex(presetButtons, 5, x, y);
  if (presetIdx >= 0) {
    applyPreset(presetIdx);
  }
}

// ============================================================================
// SECTION 21: TOUCH HANDLING - NAVIGATION
// ============================================================================

void handleTouchPage(int x, int y) {
  if (y >= Ui::NAV_Y && y <= Ui::NAV_Y + Ui::NAV_H) {
    if (x >= Ui::NAV_LEFT_X && x <= Ui::NAV_LEFT_X + Ui::NAV_W) {
      app.page = static_cast<UiPage>((app.page + PAGE_COUNT - 1) % PAGE_COUNT);
      redrawPage();
      return;
    }
    if (x >= Ui::NAV_RIGHT_X && x <= Ui::NAV_RIGHT_X + Ui::NAV_W) {
      app.page = static_cast<UiPage>((app.page + 1) % PAGE_COUNT);
      redrawPage();
      return;
    }
  }

  switch (app.page) {
    case PAGE_SYNTH:
      handleBarTouch(x, y);
      handleSynthButtons(x, y);
      break;
    case PAGE_PADS:
      handlePadsPageTouch(x, y);
      break;
    case PAGE_XY:
      handleXYTouch(x, y);
      break;
    default:
      break;
  }
}
