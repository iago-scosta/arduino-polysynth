# Arduino based polyphonic synthesizer

A 12-key musical keyboard built on an Arduino Uno/Nano, with **4 simultaneous voices**, **3 octaves**, **adjustable waveforms**, a **chorus** effect and a **melody recorder** that saves what you played, tone included, to the EEPROM.

The audio is generated directly by the microcontroller, with no sound modules: a fast PWM on Timer1 produces the signal, which goes through a 3.5 mm audio cable to an external speaker. 

![Photo of the assembled project](docs/images/project-photo.png)


---

## Features

- **4-voice polyphony**: (Pressing a fifth key makes the oldest note give way to the new one.)
- **3 octaves**: middle (default), one below and one above.
- **Continuous waveform**: one potentiometer sweeps sine → triangle → sawtooth → square.
- **Chorus**: each note uses two oscillators, and a second potentiometer sets the detune between them (up to about 3 %).
- **Brightness**: a third potentiometer smooths the wave, from bright to dark.
- **Recorder**: record up to 100 notes, including chords and overlapping notes, and play them back. The melody is kept when powered off.
- **Recorded tone**: the melody always plays with the sound it had when the recording started, even if you turn the potentiometers afterwards.
- **Serial Monitor** debugging (9600 baud).

---

## Parts

| Qty | Item                                                                |
| -----| ---------------------------------------------------------------------|
| 1   | Arduino Uno or Nano (ATmega328)                                     |
| 12  | Buttons or keys (7 white and 5 black)                               |
| 2   | Extra buttons for rec and play / octave change (mechanical keyboard switches were used but any will do)                                     |
| 3   | Potentiometers (e.g. 10 kΩ linear)                                  |
| 1   | 3.5 mm audio cable (plug on one end, wired straight to the Arduino) |
| 1   | External powered speaker with a 3.5 mm input                        |
| 1   | 3D-printed case (see below)                                         |
| 3 | Potentiometer knob caps (optional)
|2|PC keyboard keycaps (optional)
| — | Hookup wire for the direct connections between the parts (prefer male to male or male to female jumpers)|


## 3D-printed case

The files for the case (STL/STEP) are available here:

**[Download the 3D files](https://www.printables.com/model/305419-arduino-piano-sound-board) by Dsk001**

**The 3D models were designed for a different project, modifications had to be made including cutting/melting new holes and freeing up internal space**

![3D-printed case](docs/images/case.webp)


---

## Wiring


![Wiring diagram](docs/images/wiring-diagram.png) **for reference only, in the real project no breadboard was used**

### Keys (12)

Each key connects its pin to **GND**. The code uses `INPUT_PULLUP`, so no resistors are needed.

| Note | Pin | | Note | Pin |
|---|---|---|---|---|
| C | 2 | | C# | 3 |
| D | 4 | | D# | 5 |
| E | 6 | | F# | 8 |
| F | 7 | | G# | 10 |
| G | A3 | | A# | 12 |
| A | 11 | | | |
| B | 13 | | | |

### Control buttons

| Button | Pin | Wiring |
|---|---|---|
| RECORD | A4 | other side to GND |
| PLAY | A5 | other side to GND |

### Potentiometers

Outer pins to **5V** and **GND**, wiper to the analog input.

*If potentiometer behaves opposite to what you expected in the assembled project, swap 5v and gnd*

| Pin | Controls |
|---|---|
| A0 | Waveform (sine → triangle → sawtooth → square) |
| A1 | Chorus detune |
| A2 | Brightness (5V side = bright, GND side = dark) |

### Audio output

The output goes straight to a 3.5 mm audio cable. The other end of the cable plugs into an external powered speaker.

```
Arduino pin 9 (OC1A) ───── 3.5 mm plug, tip
Arduino GND          ───── 3.5 mm plug, sleeve
```

- With a stereo plug, you can join pin 9 to both the tip (left) and the ring (right) to get sound on both channels.
- The signal is a PWM output that idles at about 2.5 V DC. Powered speakers usually tolerate this, but if you hear a click when connecting it or notice a hum, a 1 to 10 µF capacitor in series (+ on the Arduino side) removes the DC component.

---

## How to use

**Potentiometers left to right:**

*Waveform (square -> sawtooth -> triangle), Chorus, Brightness(High-cut/Low-pass)*

### Buttons

Both buttons respond to a **short click** and a **long click** (hold for 0.8 s).

| Button | Short click | Long click |
|---|---|---|
| **RECORD** | Octave up | Start recording / stop and save |
| **PLAY** | Octave down | Start playback / stop |

- Octaves go from −1 to +1 and stop at the ends (they do not wrap around). At power-on the keyboard starts in the middle octave.
- An octave change applies from the next note on and also works while recording.
- During playback, a short click only changes the keyboard octave.

### Recording and playing back

1. **Long-click RECORD**. Recording starts and the current potentiometer tone is registered.
2. Play your melody, with chords and octave changes if you like.
3. **Long-click RECORD** again to stop and save to the EEPROM.
4. **Long-click PLAY** to play it back. Another long click stops it.

When playback ends, the keyboard goes back to the potentiometer sound.

---

## Limits and technical details

| Item | Value |
|---|---|
| Voices | 4 |
| Note range | roughly 131 Hz to 988 Hz (3 octaves) |
| Recording | up to 100 notes (200 "press" and "release" events) |
| Time resolution | 20 ms |
| Maximum time between two events | 5.1 s |
| Audio rate | 31372.5 Hz, 8-bit PWM |

**How the audio is generated:** Timer1 runs in 8-bit *phase-correct* PWM with no prescaler. On every PWM cycle, an interrupt sums the 4 voices (two oscillators per voice, read from a 256-point wave table) and updates `OCR1A`. An attack/release envelope avoids clicks.

**Volume:** since the 4 voices are summed without clipping, a single note comes out quieter. Compensate with the speaker volume.

**Memory:** the recording is kept in the EEPROM and survives power-off. Recordings made by earlier versions of the code are not compatible and are ignored; nothing is erased until the next recording.

---

## Installation

1. Install the [Arduino IDE](https://www.arduino.cc/en/software).
2. Clone this repository or download the code:
   ```bash
   git clone https://github.com/iago-scosta/arduino_polysynth.git
   ```
3. Open `polyphonic_synth/polyphonic_synth.ino` in the Arduino IDE.
4. Select the board (Arduino Uno or Nano) and the port.
5. Upload.
6. *(Optional)* Open a Serial Monitor at 9600 baud to see keys, buttons and potentiometer values.

To turn the debug messages off, set `DEBUG` to `false` at the top of the code.

---

## Project structure

```
.
├── polyphonic_synth/
│   └── polyphonic_synth.ino    # Arduino sketch (the whole firmware)
├── docs/
│   └── images/                 # images used in this README
├── README.md                   # documentation (English)
├── README.pt-BR.md             # documentation (Portuguese)
└── LICENSE                     # GNU GPL v3 license text
```

The Arduino IDE requires the sketch folder and the `.ino` file to have the same name, so keep them as they are.

---

## Tweaking the code

The parameters are at the top of the file.

| Constant | What it does |
|---|---|
| `LONG_PRESS_MS` | Time for a long click (default 800 ms) |
| `ATTACK_STEP` / `RELEASE_STEP` | Speed at which each note's volume rises and falls |
| `RADIUS_MAX` | Maximum strength of the brightness smoothing |
| `POT_MIN` / `POT_MAX` | Real range read from the potentiometers (useful if yours does not reach the ends) |
| `DEBOUNCE_KEY_MS` / `DEBOUNCE_BUTTON_MS` | Contact noise filter |
| `DEBUG` | Turns the Serial Monitor messages on or off |

---

## Troubleshooting

- **No sound:** check the cable wiring (pin 9 to the tip, GND to the sleeve), the speaker input selection and the speaker volume.
- **A button behaves as if always pressed:** at startup the Serial Monitor prints the state of A4 and A5. At rest they should show `1`. If one shows `0`, the button is shorted or its other side is not wired to GND.
- **Odd sound or missing notes with 4 keys:** this may be the processor limit. Try lowering the brightness or detune and report it in the *issues*.
- **Jittery potentiometers:** raise `POT_THRESHOLD` or check that the outer pins are on 5V and GND.

---

## Gallery

| | |
|---|---|
| ![Caption 1](docs/images/gallery-1.jpeg) | ![Caption 2](docs/images/gallery-2.jpeg) |
| ![Caption 3](docs/images/gallery-3.jpeg) | ![Caption 4](docs/images/gallery-4.jpeg) |

*Some images feature a battery and internal amplifier, ive removed those from the project due to space constraints*

---

## License

This project is licensed under the **GNU General Public License v3.0 (GPL-3.0)**. See the `LICENSE` file for the full text.


3D files by Dsk001 licensed under the **Creative Commons (4.0 International License)**
