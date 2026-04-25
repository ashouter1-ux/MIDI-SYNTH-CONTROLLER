// ============================================================================
// MIDI CONTROLLER - PART 1: DEFINITIONS & STRUCTURES
// ============================================================================
// File: main_part1_definitions.h
// Contains: Pins, constants, structures, global variables

#include <Arduino.h>
#include "UsbMidi.h"
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <XPT2046_Touchscreen.h>

/*
  Stable MIDI Controller with Loop Recording
  Features:
  - 4 tracks with overdubbing
  - Variable loop length (4/8/16/32 steps)
  - XY pad control
  - Touch interface
  - MIDI I/O
*/

// ============================================================================
// SECTION 1: PIN DEFINITIONS
// ============================================================================

namespace Pins {
  constexpr uint8_t ENC_A = 4;
  constexpr uint8_t ENC_B = 5;
  constexpr uint8_t ENC_SW = 6;

  constexpr uint8_t TFT_CS = 14;
  constexpr uint8_t TFT_DC = 47;
  constexpr uint8_t TFT_RST = 21;
  constexpr uint8_t TFT_SCK = 3;
  constexpr uint8_t TFT_MOSI = 45;
  constexpr uint8_t TFT_MISO = 46;

  constexpr uint8_t TOUCH_CS = 1;
  constexpr uint8_t TOUCH_CLK = 42;
  constexpr uint8_t TOUCH_MOSI = 2;
  constexpr uint8_t TOUCH_MISO = 41;
  constexpr int8_t TOUCH_IRQ = -1;

  constexpr uint8_t MIDI_TX = 17;
}

// ============================================================================
// SECTION 2: TOUCH CALIBRATION
// ============================================================================

namespace TouchCal {
  constexpr int MIN_X = 300;
  constexpr int MAX_X = 3800;
  constexpr int MIN_Y = 300;
  constexpr int MAX_Y = 3800;
}

// ============================================================================
// SECTION 3: MIDI CONFIGURATION
// ============================================================================

namespace MidiCfg {
  constexpr uint8_t SYNTH_CH = 0;
  constexpr uint8_t DRUMS_CH = 9;

  constexpr uint8_t CC_REVERB = 91;
  constexpr uint8_t CC_REVERB_TIME = 80;
  constexpr uint8_t CC_CUTOFF = 74;
  constexpr uint8_t CC_VOLUME = 7;
  constexpr uint8_t CC_CHORUS = 93;
  constexpr uint8_t CC_RESONANCE = 71;
  constexpr uint8_t CC_MOD = 1;

  constexpr uint8_t NOTE_ON = 0x90;
  constexpr uint8_t NOTE_OFF = 0x80;
  constexpr uint8_t CONTROL_CHANGE = 0xB0;
  constexpr uint8_t PROGRAM_CHANGE = 0xC0;
  constexpr uint8_t PITCH_BEND = 0xE0;

  constexpr uint32_t BAUD_RATE = 31250;
}

// ============================================================================
// SECTION 4: TIMING CONSTANTS
// ============================================================================

namespace Timing {
  constexpr uint32_t DEBOUNCE_MS = 50;
  constexpr uint32_t PAD_DEBOUNCE_MS = 120;
  constexpr uint32_t STARTUP_DELAY_MS = 300;
  constexpr uint32_t TEST_NOTE_DURATION_MS = 200;
}

// ============================================================================
// SECTION 5: HARDWARE OBJECTS
// ============================================================================

Adafruit_ILI9341 tft(Pins::TFT_CS, Pins::TFT_DC, Pins::TFT_RST);
SPIClass touchSPI(FSPI);
XPT2046_Touchscreen touch(Pins::TOUCH_CS, Pins::TOUCH_IRQ);
HardwareSerial MIDI(1);
UsbMidi usbMidi;

// ============================================================================
// SECTION 6: ENUMERATIONS
// ============================================================================

enum UiPage : uint8_t {
  PAGE_SYNTH = 0,
  PAGE_PADS = 1,
  PAGE_XY = 2,
  PAGE_COUNT = 3
};

enum EngineMode : uint8_t {
  ENGINE_SYNTH = 0,
  ENGINE_PADS = 1
};

// ============================================================================
// SECTION 7: DATA STRUCTURES
// ============================================================================

struct RectButton {
  int x, y, w, h;
  const char *label;
};

struct Pad {
  int x, y, w, h;
  uint8_t note;
};

struct TrackEvent {
  uint8_t note;
  uint8_t velocity;
  uint32_t startTick;
  uint32_t duration;
};

struct TrackState {
  TrackEvent events[96];
  uint8_t eventCount;
  bool recording, playing;
  uint32_t startTime, loopLength;
};

struct EncoderState {
  int lastA, lastB, buttonState;
  uint32_t lastChange, lastButtonChange;
  EncoderState() : lastA(HIGH), lastB(HIGH), buttonState(HIGH), lastChange(0), lastButtonChange(0) {}
};

struct TransportState {
  bool record, play;
  uint8_t stepIndex, loopSteps;
  uint32_t lastStepTime;
  TransportState() : record(false), play(false), stepIndex(0), loopSteps(16), lastStepTime(0) {}
};

struct XyState {
  int valueX, valueY;
  float smoothX, smoothY, inertia;
  int lastCursorPX, lastCursorPY;
  XyState() : valueX(64), valueY(64), smoothX(64.0f), smoothY(64.0f), 
              inertia(0.12f), lastCursorPX(-1), lastCursorPY(-1) {}
};

struct TouchState {
  bool locked;
  int lastX, lastY, heldPad;
  uint32_t lastPadHitTime, lastRepeatTime;
  TouchState() : locked(false), lastX(-1), lastY(-1), heldPad(-1), lastPadHitTime(0), lastRepeatTime(0) {}
};

struct AppState {
  UiPage page;
  EngineMode engine;
  uint8_t currentProgram;
  int activePreset;
  uint16_t bpm;
  uint8_t bpmStep;
  uint16_t stepInterval;
  uint8_t barValues[5];
  int activeTrack;
  int noteTrack[128];
  bool usbNotes[128];
  bool synthNotesOn[128];
  TransportState transport;
  XyState xy;
  TouchState touch;
  EncoderState encoder;

  AppState() : page(PAGE_SYNTH), engine(ENGINE_SYNTH), currentProgram(0), activePreset(0),
               bpm(120), bpmStep(1), stepInterval(125), activeTrack(0) {
    memset(barValues, 64, sizeof(barValues));
    barValues[3] = 100;
    memset(noteTrack, -1, sizeof(noteTrack));
    memset(usbNotes, 0, sizeof(usbNotes));
    memset(synthNotesOn, 0, sizeof(synthNotesOn));
  }
};

// ============================================================================
// SECTION 8: GLOBAL STATE & CONSTANTS
// ============================================================================

AppState app;
TrackState tracks[4];
Pad pads[16];
bool pattern[32][16];

// Tracking note playback state
bool trackActiveNotes[4][128] = {false};
int recordingNoteInTrack[4] = {-1, -1, -1, -1};

constexpr uint8_t LOOP_LENGTHS[4] = {4, 8, 16, 32};
constexpr uint8_t BAR_SOURCE_CC[5] = {21, 22, 23, 7, 1};
constexpr uint8_t BAR_TARGET_CC[5] = {
  MidiCfg::CC_REVERB, MidiCfg::CC_REVERB_TIME, MidiCfg::CC_CUTOFF, 
  MidiCfg::CC_VOLUME, MidiCfg::CC_MOD
};

uint16_t barColors[5] = {
  ILI9341_BLUE, ILI9341_GREEN, ILI9341_ORANGE, ILI9341_RED, ILI9341_MAGENTA
};

constexpr uint8_t PAD_NOTES[16] = {
  36, 38, 42, 46, 41, 43, 45, 49,
  51, 53, 55, 57, 59, 60, 62, 64
};

constexpr uint8_t PRESET_PROGRAMS[5] = {81, 82, 95, 89, 102};

const char *gmNames[128] = {
  "Piano", "Bright", "EPiano", "Honky", "EP1", "EP2", "Harpsi", "Clavi",
  "Celesta", "Glock", "Box", "Vibe", "Marimba", "Xylo", "Bells", "Dulci",
  "Organ1", "Organ2", "Organ3", "Church", "Reed", "Accord", "Harm", "Tango",
  "Guitar", "Steel", "Jazz", "Clean", "Mute", "OD", "Dist", "Harmo",
  "Bass", "FBass", "PBass", "Fret", "Slap1", "Slap2", "SynBass1", "SynBass2",
  "Violin", "Viola", "Cello", "Contra", "Trem", "Pizz", "Harp", "Timp",
  "Strings", "Slow", "SynStr", "Choir", "Voice", "SynChoir", "Hit", "Trumpet",
  "Trombone", "Tuba", "MuteTrp", "Horn", "Brass", "SynBrass", "SopSax", "Alto",
  "Tenor", "Bari", "Oboe", "EngHorn", "Bassoon", "Clar", "Piccolo", "Flute",
  "Record", "Pan", "Bottle", "Shaku", "Whistle", "Ocarina", "Lead1", "Lead2",
  "Calliope", "Chiff", "Charang", "VoiceLd", "Fifths", "BassLd", "NewAge",
  "Warm", "Poly", "ChoirPd", "Bowed", "Metal", "Halo", "Sweep", "Rain",
  "Sound", "Crystal", "Atmos", "Bright2", "Goblin", "Echo", "SciFi", "Sitar",
  "Banjo", "Shami", "Koto", "Kalimba", "Bagpipe", "Fiddle", "Shanai", "Tinkle",
  "Agogo", "SteelDr", "Wood", "Taiko", "Tom", "SynthDr", "RevCym", "Noise",
  "Breath", "Sea", "Bird", "Phone", "Heli", "Applause", "Gun", "User"
};

// ============================================================================
// SECTION 9: UI CONSTANTS
// ============================================================================

namespace Ui {
  constexpr int SCREEN_W = 320, SCREEN_H = 240, HEADER_H = 30;
  constexpr int NAV_Y = 215, NAV_W = 40, NAV_H = 20;
  constexpr int NAV_LEFT_X = 230, NAV_RIGHT_X = 275;

  constexpr int BAR_X_START = 250, BAR_W = 13, BAR_GAP = 1;
  constexpr int BAR_Y = 39, BAR_H = 155;

  constexpr int STEP_X = 10, STEP_Y = BAR_Y + BAR_H + 8;
  constexpr int STEP_W = 14, STEP_H = 10, STEP_GAP = 4;

  constexpr int PAD_W = 71, PAD_H = 38, PAD_GAP = 8;
  constexpr int PAD_START_X = 10, PAD_START_Y = 40;

  constexpr int XY_PAD_X = 10, XY_PAD_Y = 30;
  constexpr int XY_PAD_W = 230, XY_PAD_H = 180;
}

// UI Button arrays
RectButton synthButtons[16] = {
  {10, 40, 55, 35, "REC"}, {70, 40, 55, 35, "PLAY"},
  {130, 40, 55, 35, "STOP"}, {190, 40, 55, 35, "CLEAR"},
  {10, 80, 55, 35, "T1"}, {70, 80, 55, 35, "T2"},
  {130, 80, 55, 35, "T3"}, {190, 80, 55, 35, "T4"},
  {10, 120, 55, 35, "P1"}, {70, 120, 55, 35, "P2"},
  {130, 120, 55, 35, "P3"}, {190, 120, 55, 35, "P4"},
  {10, 160, 55, 35, "L32"}, {70, 160, 55, 35, "L16"},
  {130, 160, 55, 35, "L8"}, {190, 160, 55, 35, "L4"}
};

RectButton transportButtons[4] = {
  {10, 5, 70, 30, "REC"}, {90, 5, 70, 30, "PLAY"},
  {170, 5, 70, 30, "STOP"}, {250, 5, 70, 30, "CLEAR"}
};

RectButton presetButtons[5] = {
  {250, 30, 60, 30, "P1"}, {250, 68, 60, 30, "P2"},
  {250, 106, 60, 30, "P3"}, {250, 144, 60, 30, "P4"},
  {250, 182, 60, 30, "P5"}
};
