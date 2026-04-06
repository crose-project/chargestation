/*
 * ============================================================
 *  Charge Station -- Arduino Pro Micro
 * ============================================================
 *
 *  4 independent output channels, each controlled by one button.
 *  Button press cycle per channel:
 *    1st press  ->  ON       (immediate power)
 *    2nd press  ->  WAIT     (90-minute countdown, then ON)
 *    3rd press  ->  OFF
 *    (cycle repeats; FULL behaves like OFF for the next press)
 *
 *  I2C LCD 2x16 layout (7 chars per channel, '|' as separator):
 *    Col:  0123456 7 89012345
 *          1 on120 | 2 on 65
 *          3 wt 90 | 4 off
 *
 *  Channel format (7 chars, space-padded):
 *    ON  : "N on123"   (N = ch number, 1-3 digit minutes elapsed)
 *    OFF : "N off  "
 *    WAIT: "N wt 90"   (1-3 digit countdown minutes)
 *    FULL: "N full "   (auto-off after 600 minutes ON)
 *
 *  Backlight:
 *    - Button press  -> on for 2 minutes
 *    - State change  -> on for 20 seconds
 *    (whichever deadline is later wins)
 *
 *  Auto-off: channel transitions to FULL after 600 minutes ON.
 *
 * -- Pin assignments --------------------------------------------
 *  Channel outputs (HIGH = ON):  4, 6, 9, 10
 *  Button inputs (INPUT_PULLUP): A0, A1, A2, A3
 *  LCD I2C: hardware SDA (pin 2) / SCL (pin 3) on Pro Micro
 * ============================================================
 *
 *  Required library: LiquidCrystal_I2C (Frank de Brabander)
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// -- Pin definitions ------------------------------------------
static const uint8_t CH_PIN[4]  = {  4,  6,  9, 10 };  // channel outputs
static const uint8_t BTN_PIN[4] = { A0, A1, A2, A3 };  // button inputs

// -- Timing constants -----------------------------------------
static const uint16_t DELAY_MINUTES  = 90;
static const uint16_t MAX_ON_MINUTES = 600;
static const uint32_t MINUTE_MS      = 60000UL;
static const uint32_t DEBOUNCE_MS    = 50UL;
static const uint32_t DISPLAY_MS     = 1000UL;               // LCD refresh interval
static const uint32_t BL_BTN_MS      = 2UL * 60UL * 1000UL; // 2 min
static const uint32_t BL_CHANGE_MS   = 20UL * 1000UL;        // 20 s

// -- LCD ------------------------------------------------------
// Change address to 0x3F if 0x27 does not work
LiquidCrystal_I2C lcd(0x27, 16, 2);

// -- Channel state --------------------------------------------
enum State : uint8_t {
    OFF  = 0,  // manually switched off (or never started)
    ON,        // powered on, counting elapsed minutes
    WAIT,      // countdown active; turns ON when minutes reach 0
    FULL       // auto-off after MAX_ON_MINUTES; distinct from OFF
};

struct Channel {
    State    state;
    uint16_t minutes;  // ON: elapsed minutes; WAIT: remaining minutes
};

Channel ch[4];

// -- Button debounce ------------------------------------------
bool     btnRaw[4];
bool     btnStable[4];
uint32_t btnDebounceAt[4];

// -- Backlight ------------------------------------------------
bool     blOn    = false;
uint32_t blOffAt = 0;

// -- Timers ---------------------------------------------------
uint32_t lastMinuteTick    = 0;
uint32_t lastDisplayUpdate = 0;

// -------------------------------------------------------------
//  Backlight helpers
// -------------------------------------------------------------
void backlightExtend(uint32_t durationMs)
{
    uint32_t candidate = millis() + durationMs;
    // Keep whichever deadline is further in the future
    if (!blOn || (int32_t)(candidate - blOffAt) > 0) {
        blOffAt = candidate;
    }
    if (!blOn) {
        lcd.backlight();
        blOn = true;
    }
}

void backlightTick()
{
    if (blOn && (int32_t)(millis() - blOffAt) >= 0) {
        lcd.noBacklight();
        blOn = false;
    }
}

// -------------------------------------------------------------
//  Channel transitions
// -------------------------------------------------------------
void setChannelOutput(uint8_t i)
{
    digitalWrite(CH_PIN[i], ch[i].state == ON ? HIGH : LOW);
}

void transitionTo(uint8_t i, State newState)
{
    ch[i].state   = newState;
    ch[i].minutes = (newState == WAIT) ? DELAY_MINUTES : 0;
    setChannelOutput(i);
    backlightExtend(BL_CHANGE_MS);
    lastDisplayUpdate = 0;  // force immediate LCD refresh
}

// Called on a confirmed button press for channel i.
// Cycle: OFF/FULL -> ON -> WAIT -> OFF -> ...
void handlePress(uint8_t i)
{
    backlightExtend(BL_BTN_MS);

    switch (ch[i].state) {
        case OFF:
        case FULL: transitionTo(i, ON);   break;
        case ON:   transitionTo(i, WAIT); break;
        case WAIT: transitionTo(i, OFF);  break;
    }
}

// -------------------------------------------------------------
//  LCD formatting
// -------------------------------------------------------------
// Writes exactly 7 characters into buf.
// buf must be at least 8 bytes (7 chars + null terminator).
void formatChannel(char* buf, uint8_t i)
{
    uint16_t m = ch[i].minutes;
    if (m > 999) m = 999;

    switch (ch[i].state) {
        case OFF:
            // "N off  "  (2 trailing spaces)
            snprintf(buf, 8, "%d off  ", i + 1);
            break;
        case ON:
            // "N on  1" ... "N on999"  right-justified 3-digit field
            snprintf(buf, 8, "%d on%3u", i + 1, m);
            break;
        case WAIT:
            // "N wt  1" ... "N wt 90"  right-justified 3-digit field
            snprintf(buf, 8, "%d wt%3u", i + 1, m);
            break;
        case FULL:
            // "N full "  (1 trailing space)
            snprintf(buf, 8, "%d full ", i + 1);
            break;
    }
}

void updateDisplay()
{
    char a[8], b[8];
    char line[17];

    // Line 0 -- channels 1 & 2
    formatChannel(a, 0);
    formatChannel(b, 1);
    snprintf(line, 17, "%7s|%7s", a, b);
    lcd.setCursor(0, 0);
    lcd.print(line);

    // Line 1 -- channels 3 & 4
    formatChannel(a, 2);
    formatChannel(b, 3);
    snprintf(line, 17, "%7s|%7s", a, b);
    lcd.setCursor(0, 1);
    lcd.print(line);
}

// -------------------------------------------------------------
//  setup()
// -------------------------------------------------------------
void setup()
{
    for (uint8_t i = 0; i < 4; i++) {
        // Channel outputs -- start OFF
        pinMode(CH_PIN[i], OUTPUT);
        digitalWrite(CH_PIN[i], LOW);
        ch[i] = { OFF, 0 };

        // Button inputs with internal pull-up
        pinMode(BTN_PIN[i], INPUT_PULLUP);
        btnRaw[i]        = HIGH;
        btnStable[i]     = HIGH;
        btnDebounceAt[i] = 0;
    }

    Wire.begin();
    lcd.init();
    lcd.clear();

    // Backlight on at startup (2 minutes)
    backlightExtend(BL_BTN_MS);
    updateDisplay();

    uint32_t now      = millis();
    lastMinuteTick    = now;
    lastDisplayUpdate = now;
}

// -------------------------------------------------------------
//  loop()
// -------------------------------------------------------------
void loop()
{
    uint32_t now = millis();

    // -- Button debounce & edge detection ---------------------
    for (uint8_t i = 0; i < 4; i++) {
        bool raw = digitalRead(BTN_PIN[i]);

        if (raw != btnRaw[i]) {
            // Level changed -- start / restart debounce timer
            btnRaw[i]        = raw;
            btnDebounceAt[i] = now;
        }

        if ((now - btnDebounceAt[i]) >= DEBOUNCE_MS) {
            // Signal has been stable for DEBOUNCE_MS
            if (raw != btnStable[i]) {
                btnStable[i] = raw;
                if (raw == LOW) {       // falling edge = press
                    handlePress(i);
                }
            }
        }
    }

    // -- Minute tick (drift-free) -----------------------------
    if ((now - lastMinuteTick) >= MINUTE_MS) {
        lastMinuteTick += MINUTE_MS;

        for (uint8_t i = 0; i < 4; i++) {
            if (ch[i].state == ON) {
                ch[i].minutes++;
                if (ch[i].minutes >= MAX_ON_MINUTES) {
                    transitionTo(i, FULL);  // auto-off -> show 'full'
                }
            } else if (ch[i].state == WAIT) {
                if (ch[i].minutes > 0) {
                    ch[i].minutes--;
                }
                if (ch[i].minutes == 0) {
                    transitionTo(i, ON);    // countdown reached zero
                }
            }
        }
    }

    // -- LCD refresh ------------------------------------------
    if ((now - lastDisplayUpdate) >= DISPLAY_MS) {
        lastDisplayUpdate = now;
        updateDisplay();
    }

    // -- Backlight timeout ------------------------------------
    backlightTick();
}
