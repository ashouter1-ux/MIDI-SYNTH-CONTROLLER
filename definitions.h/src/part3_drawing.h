// ============================================================================
// MIDI CONTROLLER - PART 3: DRAWING FUNCTIONS
// ============================================================================
// File: part3_drawing.h
// Contains: All UI drawing functions for all pages

// ============================================================================
// SECTION 13: DRAWING FUNCTIONS - COMMON
// ============================================================================

void drawCenteredLabel(const RectButton &button, uint16_t foreground) {
  int16_t x1, y1;
  uint16_t tw, th;
  tft.setTextSize(2);
  tft.setTextColor(foreground);
  tft.getTextBounds(button.label, 0, 0, &x1, &y1, &tw, &th);
  tft.setCursor(button.x + (button.w - tw) / 2, button.y + (button.h - th) / 2);
  tft.print(button.label);
}

void drawHeader() {
  tft.fillRect(0, 0, Ui::SCREEN_W, Ui::HEADER_H, tft.color565(144, 238, 144));
  tft.setTextSize(2);
  tft.setTextColor(tft.color565(0, 80, 0));
  tft.setCursor(5, 5);
  tft.print("PRG:");
  tft.print(app.currentProgram);
  tft.print(" ");
  if (app.currentProgram < 128) {
    tft.print(gmNames[app.currentProgram]);
  }
  
  tft.setCursor(200, 5);
  tft.print("Loop:");
  tft.print(app.transport.loopSteps);
}

void drawNavButtons() {
  tft.fillRoundRect(Ui::NAV_LEFT_X, Ui::NAV_Y, Ui::NAV_W, Ui::NAV_H, 5, ILI9341_DARKGREY);
  tft.drawRoundRect(Ui::NAV_LEFT_X, Ui::NAV_Y, Ui::NAV_W, Ui::NAV_H, 5, ILI9341_WHITE);
  tft.fillRoundRect(Ui::NAV_RIGHT_X, Ui::NAV_Y, Ui::NAV_W, Ui::NAV_H, 5, ILI9341_DARKGREY);
  tft.drawRoundRect(Ui::NAV_RIGHT_X, Ui::NAV_Y, Ui::NAV_W, Ui::NAV_H, 5, ILI9341_WHITE);

  tft.setTextSize(2);
  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(Ui::NAV_LEFT_X + 14, Ui::NAV_Y + 4);
  tft.print("<");
  tft.setCursor(Ui::NAV_RIGHT_X + 14, Ui::NAV_Y + 4);
  tft.print(">");
}

// ============================================================================
// SECTION 14: DRAWING FUNCTIONS - SYNTH PAGE
// ============================================================================

void drawBar(uint8_t barIndex) {
  if (barIndex >= 5) return;

  const int x = Ui::BAR_X_START + barIndex * (Ui::BAR_W + Ui::BAR_GAP);
  tft.fillRect(x, Ui::BAR_Y, Ui::BAR_W, Ui::BAR_H, tft.color565(200, 250, 200));

  const int fill = map(app.barValues[barIndex], 0, 127, 0, Ui::BAR_H);
  if (fill > 0) {
    for (int y = 0; y < fill; ++y) {
      const float k = 0.4f + 0.6f * static_cast<float>(y) / static_cast<float>(fill);
      tft.drawFastHLine(x, Ui::BAR_Y + Ui::BAR_H - y, Ui::BAR_W, 
                       dimColor(barColors[barIndex], k));
    }
  }

  tft.drawRect(x, Ui::BAR_Y, Ui::BAR_W, Ui::BAR_H, ILI9341_DARKGREY);
}

void drawAllBars() {
  for (uint8_t i = 0; i < 5; ++i) {
    drawBar(i);
  }
}

void drawStepIndicator() {
  for (int i = 0; i < app.transport.loopSteps; ++i) {
    uint16_t color = ILI9341_DARKGREY;
    if (i == app.transport.stepIndex) {
      color = app.transport.record ? ILI9341_RED : ILI9341_GREEN;
    }

    int stepX = Ui::STEP_X + i * (Ui::STEP_W + Ui::STEP_GAP);
    
    tft.fillRoundRect(stepX, Ui::STEP_Y, Ui::STEP_W, Ui::STEP_H, 2, color);
  }
  
  for (int i = app.transport.loopSteps; i < 32; ++i) {
    int stepX = Ui::STEP_X + i * (Ui::STEP_W + Ui::STEP_GAP);
    tft.fillRect(stepX, Ui::STEP_Y, Ui::STEP_W, Ui::STEP_H, ILI9341_BLACK);
  }
}

void drawSynthButton(int idx) {
  if (idx < 0 || idx >= 16) return;

  uint16_t color = ILI9341_BLUE;

  if (idx == 0) {
    color = app.transport.record ? ILI9341_RED : ILI9341_BLUE;
  } else if (idx == 1) {
    color = app.transport.play ? ILI9341_GREEN : ILI9341_BLUE;
  } else if (idx >= 4 && idx <= 7) {
    const int t = idx - 4;
    if (tracks[t].recording) {
      color = ILI9341_RED;
    } else if (tracks[t].playing) {
      color = ILI9341_GREEN;
    } else if (app.activeTrack == t) {
      color = ILI9341_YELLOW;
    }
  } else if (idx >= 8 && idx <= 11) {
    color = (app.activePreset == idx - 8) ? ILI9341_YELLOW : ILI9341_BLUE;
  } else if (idx >= 12 && idx <= 15) {
    const uint8_t loopVal = LOOP_LENGTHS[3 - (idx - 12)];
    if (app.transport.loopSteps == loopVal) {
      color = ILI9341_YELLOW;
    } else {
      color = ILI9341_BLUE;
    }
  }

  tft.fillRect(synthButtons[idx].x, synthButtons[idx].y, 
               synthButtons[idx].w, synthButtons[idx].h, color);
  tft.drawRect(synthButtons[idx].x, synthButtons[idx].y, 
               synthButtons[idx].w, synthButtons[idx].h, ILI9341_WHITE);
  
  uint16_t fgColor = (color == ILI9341_YELLOW) ? ILI9341_BLACK : ILI9341_WHITE;
  drawCenteredLabel(synthButtons[idx], fgColor);
}

void drawSynthButtons() {
  for (int i = 0; i < 16; ++i) {
    drawSynthButton(i);
  }
}

void drawSynthPage() {
  tft.fillScreen(ILI9341_BLACK);
  drawHeader();
  drawSynthButtons();
  drawAllBars();
  drawStepIndicator();
  drawNavButtons();
}

// ============================================================================
// SECTION 15: DRAWING FUNCTIONS - PADS PAGE
// ============================================================================

void drawTransportButton(int idx) {
  if (idx < 0 || idx >= 4) return;

  uint16_t color = ILI9341_DARKGREY;
  if (idx == 0 && app.transport.record) {
    color = ILI9341_RED;
  } else if (idx == 1 && app.transport.play) {
    color = ILI9341_GREEN;
  } else if (idx >= 2) {
    color = ILI9341_NAVY;
  }

  tft.fillRoundRect(transportButtons[idx].x, transportButtons[idx].y,
                    transportButtons[idx].w, transportButtons[idx].h, 5, color);
  tft.drawRoundRect(transportButtons[idx].x, transportButtons[idx].y,
                    transportButtons[idx].w, transportButtons[idx].h, 5, ILI9341_WHITE);
  drawCenteredLabel(transportButtons[idx], ILI9341_WHITE);
}

void drawPadsGrid() {
  for (int i = 0; i < 16; ++i) {
    const uint16_t color = ILI9341_DARKCYAN;
    tft.fillRoundRect(pads[i].x, pads[i].y, pads[i].w, pads[i].h, 8, color);
    tft.drawRoundRect(pads[i].x, pads[i].y, pads[i].w, pads[i].h, 8, ILI9341_WHITE);
  }
}

void drawPadsInfo() {
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_GREEN, ILI9341_BLACK);
  tft.setCursor(10, Ui::PAD_START_Y + 4 * (Ui::PAD_H + Ui::PAD_GAP) - 2);
  tft.print("BPM: ");
  tft.print(app.bpm);
  tft.print(" Step:");
  tft.print(app.bpmStep);
  tft.print(" Loop:");
  tft.print(app.transport.loopSteps);
  tft.print("  ");
}

void drawPadsPage() {
  tft.fillScreen(ILI9341_BLACK);
  for (int i = 0; i < 4; ++i) {
    drawTransportButton(i);
  }
  drawPadsGrid();
  drawPadsInfo();
  drawNavButtons();
}

// ============================================================================
// SECTION 16: DRAWING FUNCTIONS - XY PAGE
// ============================================================================

void drawXYBackground() {
  for (int i = 0; i < Ui::XY_PAD_W; ++i) {
    for (int j = 0; j < Ui::XY_PAD_H; ++j) {
      const uint8_t r = map(i, 0, Ui::XY_PAD_W, 0, 255);
      const uint8_t g = map(j, 0, Ui::XY_PAD_H, 0, 255);
      tft.drawPixel(Ui::XY_PAD_X + i, Ui::XY_PAD_Y + j, tft.color565(r, g, 128));
    }
  }
  tft.drawRect(Ui::XY_PAD_X, Ui::XY_PAD_Y, Ui::XY_PAD_W, Ui::XY_PAD_H, ILI9341_WHITE);
}

void drawXYCursor(int px, int py) {
  px = constrain(px, Ui::XY_PAD_X + 2, Ui::XY_PAD_X + Ui::XY_PAD_W - 3);
  py = constrain(py, Ui::XY_PAD_Y + 2, Ui::XY_PAD_Y + Ui::XY_PAD_H - 3);
  tft.fillCircle(px, py, 6, ILI9341_BLACK);
  tft.fillCircle(px, py, 4, ILI9341_YELLOW);
  app.xy.lastCursorPX = px;
  app.xy.lastCursorPY = py;
}

void clearXYCursor() {
  if (app.xy.lastCursorPX < 0 || app.xy.lastCursorPY < 0) {
    return;
  }

  for (int dx = -7; dx <= 7; ++dx) {
    for (int dy = -7; dy <= 7; ++dy) {
      const int px = app.xy.lastCursorPX + dx;
      const int py = app.xy.lastCursorPY + dy;

      if (px < Ui::XY_PAD_X || px > Ui::XY_PAD_X + Ui::XY_PAD_W ||
          py < Ui::XY_PAD_Y || py > Ui::XY_PAD_Y + Ui::XY_PAD_H) {
        continue;
      }

      const uint8_t r = map(px - Ui::XY_PAD_X, 0, Ui::XY_PAD_W, 0, 255);
      const uint8_t g = map(py - Ui::XY_PAD_Y, 0, Ui::XY_PAD_H, 0, 255);
      tft.drawPixel(px, py, tft.color565(r, g, 128));
    }
  }
}

void drawPresetButtons() {
  for (int i = 0; i < 5; ++i) {
    const bool active = (i == app.activePreset);
    const uint16_t fill = active ? ILI9341_YELLOW : ILI9341_BLUE;
    const uint16_t fg = active ? ILI9341_BLACK : ILI9341_WHITE;

    tft.fillRoundRect(presetButtons[i].x, presetButtons[i].y, 
                      presetButtons[i].w, presetButtons[i].h, 4, fill);
    tft.drawRoundRect(presetButtons[i].x, presetButtons[i].y, 
                      presetButtons[i].w, presetButtons[i].h, 4, ILI9341_WHITE);
    drawCenteredLabel(presetButtons[i], fg);
  }
}

void drawXYPage() {
  tft.fillScreen(ILI9341_BLACK);
  drawXYBackground();
  drawPresetButtons();
  const int px = map(app.xy.valueX, 0, 127, Ui::XY_PAD_X + 2, Ui::XY_PAD_X + Ui::XY_PAD_W - 3);
  const int py = map(app.xy.valueY, 0, 127, Ui::XY_PAD_Y + 2, Ui::XY_PAD_Y + Ui::XY_PAD_H - 3);
  drawXYCursor(px, py);
  drawNavButtons();
}

void redrawPage() {
  switch (app.page) {
    case PAGE_SYNTH:
      drawSynthPage();
      break;
    case PAGE_PADS:
      drawPadsPage();
      break;
    case PAGE_XY:
      drawXYPage();
      break;
    default:
      break;
  }
}
