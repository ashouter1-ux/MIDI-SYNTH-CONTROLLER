// ============================================================================
// MIDI CONTROLLER - PART 6: MAIN (SETUP & LOOP)
// ============================================================================
// File: main.cpp
// Contains: Complete main program with includes and Arduino entry points

#include "part1_definitions.h"
#include "part2_utilities_midi.h"
#include "part3_drawing.h"
#include "part4_state_touch.h"
#include "part5_input_playback.h"

// ============================================================================
// SECTION 26: SETUP & LOOP
// ============================================================================

/**
 * Arduino setup function
 */
void setup() {
  Serial.begin(115200);
  delay(Timing::STARTUP_DELAY_MS);

  // Initialize MIDI output
  MIDI.begin(MidiCfg::BAUD_RATE, SERIAL_8N1, -1, Pins::MIDI_TX);
  delay(Timing::STARTUP_DELAY_MS);

  // Initialize TFT display
  SPI.begin(Pins::TFT_SCK, Pins::TFT_MISO, Pins::TFT_MOSI, Pins::TFT_CS);
  tft.begin();
  tft.setRotation(1);

  // Initialize touch screen
  touchSPI.begin(Pins::TOUCH_CLK, Pins::TOUCH_MISO, Pins::TOUCH_MOSI, Pins::TOUCH_CS);
  touch.begin(touchSPI);
  touch.setRotation(1);

  // Initialize encoder pins
  pinMode(Pins::ENC_A, INPUT_PULLUP);
  pinMode(Pins::ENC_B, INPUT_PULLUP);
  pinMode(Pins::ENC_SW, INPUT_PULLUP);

  // Initialize USB MIDI
  usbMidi.onMidiMessage(onMidiMessage);
  usbMidi.begin();

  // Initialize application state
  initState();

  // Send initialization MIDI messages
  midiControlChange(MidiCfg::CC_VOLUME, 100, MidiCfg::SYNTH_CH);

  // Play startup test note
  midiNoteOn(60, 100, MidiCfg::SYNTH_CH);
  delay(Timing::TEST_NOTE_DURATION_MS);
  midiNoteOff(60, MidiCfg::SYNTH_CH);

  // Draw initial screen
  drawSynthPage();
}

/**
 * Arduino main loop
 */
void loop() {
  // Update USB MIDI
  usbMidi.update();

  // Update encoder
  updateEncoder();
  updateEncoderButton();

  // Update sequencer playback
  updateTrackPlayback();

  // Handle touch input
  const bool touchedNow = touch.touched();

  if (touchedNow) {
    const TS_Point p = touch.getPoint();
    const int x = constrain(map(p.x, TouchCal::MIN_X, TouchCal::MAX_X, 0, 319), 0, 319);
    const int y = constrain(map(p.y, TouchCal::MIN_Y, TouchCal::MAX_Y, 0, 239), 0, 239);

    // Special handling for XY page (continuous tracking)
    if (app.page == PAGE_XY) {
      if (y >= Ui::NAV_Y && y <= Ui::NAV_Y + Ui::NAV_H) {
        handleTouchPage(x, y);
      } else if (x != app.touch.lastX || y != app.touch.lastY) {
        handleXYTouch(x, y);
        app.touch.lastX = x;
        app.touch.lastY = y;
      }
    } else if (!app.touch.locked) {
      // Other pages use touch lock to prevent multi-touch issues
      handleTouchPage(x, y);
      app.touch.locked = true;
    }
  } else {
    app.touch.locked = false;
    app.touch.lastX = -1;
    app.touch.lastY = -1;
  }

  // Update held pad state
  updateHeldPad(touchedNow);
}
