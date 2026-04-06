# Charge Station

* 4 channel station with time delayed power on charger
* Arduino Pro Micro (=Arduino leonardo integrated USB)
* TFT 2x16
* 4 x closing button
  
# Charge Station (Claude prompt)

An Arduino Pro Micro firmware that controls four independent charging channels. Each channel is operated by a dedicated button and monitored on an I2C LCD display.

---

## Features

- **4 independent channels** — each with its own on/wait/off state
- **3-press button cycle** — immediate on → delayed on → off → repeat
- **90-minute delayed start** — countdown displayed in real time
- **600-minute auto-off** — channels shut down automatically after 10 hours
- **I2C LCD 2×16** — live status of all four channels at a glance
- **Smart backlight** — activates on button press or state change, auto-off
- **Drift-free minute timer** — stays accurate over long run times

---

## Hardware

### Components

| Component | Description |
|---|---|
| Arduino Pro Micro | ATmega32U4, 5 V |
| 4× relay or MOSFET module | One per channel |
| 4× momentary push button | One per channel, wired to GND |
| I2C LCD 2×16 | Address `0x27` (fallback `0x3F`) |

### Pin Assignment

| Function | Pin | Notes |
|---|---|---|
| Channel 1 output | 4 | HIGH = on |
| Channel 2 output | 6 | HIGH = on |
| Channel 3 output | 9 | HIGH = on |
| Channel 4 output | 10 | HIGH = on |
| Button 1 | A0 | INPUT_PULLUP, active LOW |
| Button 2 | A1 | INPUT_PULLUP, active LOW |
| Button 3 | A2 | INPUT_PULLUP, active LOW |
| Button 4 | A3 | INPUT_PULLUP, active LOW |
| LCD SDA | 2 | Hardware I2C |
| LCD SCL | 3 | Hardware I2C |

### Wiring Diagram

```
Arduino Pro Micro
                    ┌─────────────────┐
          Button 1 ─┤ A0          D4  ├─ Channel 1
          Button 2 ─┤ A1          D6  ├─ Channel 2
          Button 3 ─┤ A2          D9  ├─ Channel 3
          Button 4 ─┤ A3         D10  ├─ Channel 4
                    │                 │
         LCD SDA   ─┤ D2 (SDA)        │
         LCD SCL   ─┤ D3 (SCL)        │
             GND   ─┤ GND         GND ├─ Buttons (other leg)
             5V    ─┤ VCC         VCC ├─ LCD VCC
                    └─────────────────┘
```

> **Note:** Each button is wired between its input pin and GND. The internal pull-up resistor is enabled in firmware — no external resistor needed.

---

## Channel Logic

### Button Press Cycle

Each button press advances its channel through a fixed three-step cycle:

```
[ OFF ] ──1st press──▶ [ ON  ] ──2nd press──▶ [ WAIT ] ──3rd press──▶ [ OFF ]
                                                    │
                                            countdown reaches 0
                                                    │
                                                    ▼
                                                 [ ON ]
```

| Press | Transition | Behaviour |
|---|---|---|
| 1st | OFF → ON | Channel powers on immediately |
| 2nd | ON → WAIT | 90-minute countdown starts; channel turns on when it reaches zero |
| 3rd | WAIT → OFF | Channel powers off; cycle resets |

### Auto-off

A channel that has been **ON for 600 minutes** (10 hours) switches off automatically.

---

## LCD Display

### Layout

The 16-column display is split into two 7-character fields with a `|` separator at column 7:

```
Col:  0 1 2 3 4 5 6 7 8 9 A B C D E F
      [  channel 1  ] | [  channel 2  ]
      [  channel 3  ] | [  channel 4  ]
```

### Channel Format

Each channel occupies exactly **7 characters**, space-padded:

| State | Format | Example | Description |
|---|---|---|---|
| OFF | `N off  ` | `1 off  ` | 2 trailing spaces |
| ON | `N onMMM` | `1 on120` | `MMM` = elapsed minutes, right-justified |
| WAIT | `N wtMMM` | `1 wt 90` | `MMM` = remaining minutes, right-justified |
| FULL | `N full` | `1 full ` | 600 minutes after ON / Delayed ON.  |

State labels: `on` (2 chars) · `off` (3 chars) · `wt` (2 chars for *wait*)

### Full Display Examples

```
1 on120|2 on 65
3 wt 90|4 off
```
```
1 off  |2 off  
3 off  |4 off  
```
```
1 on600|2 wt  1
3 on 42|4 off  
```
```
1 full |2 full
3 full |4 full  
```

The display refreshes every **1 second**.

---

## Backlight

| Event | Backlight duration |
|---|---|
| Any button press | 2 minutes |
| Any channel state change | 20 seconds |

When both events are active at the same time, the backlight stays on until the **later** deadline. It turns off automatically when no deadline is active.

---

## Getting Started

### Prerequisites

Install the following library via the Arduino Library Manager:

- **LiquidCrystal_I2C** by Frank de Brabander

### Installation

1. Clone or download this repository.
2. Open `charge_station.ino` in the Arduino IDE.
3. Select **Tools → Board → Arduino Leonardo** (the Pro Micro uses the same driver).
4. Select the correct port under **Tools → Port**.
5. Click **Upload**.

### I2C Address

The default LCD address is `0x27`. If the display stays blank, change the address in the source file:

```cpp
// Line near the top of charge_station.ino
LiquidCrystal_I2C lcd(0x27, 16, 2);  // change to 0x3F if needed
```

You can scan for the correct address by running an [I2C scanner sketch](https://playground.arduino.cc/Main/I2cScanner/).

---

## Project Structure

```
charge-station/
├── charge_station.ino   # Main firmware
└── README.md            # This file
```

---

## License

MIT License — free to use, modify, and distribute.
