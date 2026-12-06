/*
 
  WIRING
  - Keys (12): one side to the pin, the other to GND (INPUT_PULLUP)
      white: 2, 4, 6, 7, A3, 11, 13   (C D E F G A B)
      black: 3, 5, 8, 10, 12          (C# D# F# G# A#)
  - RECORD button: A4 / PLAY button: A5
      (the OTHER side of each one must also go to GND)
  - AUDIO: pin 9 (OC1A, Timer1 PWM) -> tip of a 3.5 mm plug (no capacitor)
           Arduino GND -> sleeve of the plug. The cable goes to an external
           powered speaker (the volume is set on the speaker).
  - Potentiometers (ends on 5V and GND, wiper to the analog input)
      A0: waveform  sine -> triangle -> sawtooth -> square
      A1: detune (second oscillator, "chorus" effect)
      A2: brightness (fully toward 5V = bright, other end = dark)
 
  BUTTONS
  - RECORD (A4): short click = octave up
                 long click  = start recording / stop and save
  - PLAY   (A5): short click = octave down
                 long click  = start playback / stop
  A long click triggers after 0.8 s, with the button still held.
 
  POLYPHONY: up to 4 notes at the same time. Pressing a 5th key makes the
  oldest note give way to the new one.
 
  OCTAVES: low, normal (the one at power-on) and high. The change applies from
  the next note on and also works while recording.
 
  RECORDING: stores every "press" and "release" (key, octave and time since
  the previous event), so chords and overlapping notes are recorded too.
  20 ms resolution, up to 5.1 s between two events, up to 100 notes.
  TIMBRE: the position of the 3 pots at the START of the recording is also
  saved and used on playback. Turning the pots during recording or playback
  does not change the recorded melody; afterwards the keyboard follows the
  pots again.
 
  Debug: open the Serial Monitor at 9600 baud. It shows every button/key
  detected and the pot values.
*/
 
#include <EEPROM.h>
 
// ---------------- Config ----------------
const bool    DEBUG             = true;  // messages on the Serial Monitor
const uint8_t VOLUME_MAX        = 255;   // 0..255 (the real volume is the amplifier's)
const uint8_t ATTACK_STEP      = 40;    // volume rise per ms
const uint8_t RELEASE_STEP      = 8;     // volume fall per ms
const uint8_t DEBOUNCE_KEY_MS = 15;
const uint8_t DEBOUNCE_BUTTON_MS = 30;
const uint16_t LONG_PRESS_MS  = 400;   // hold this long = long click
const int8_t  OCTAVE_MIN        = -1;    // one octave down
const int8_t  OCTAVE_MAX        = 1;     // one octave up
const uint8_t TIME_UNIT_MS        = 20;    // resolution of the recorded time
const uint8_t MAX_EVENTS       = 200;   // 2 per note (press + release)
const uint8_t RADIUS_MAX          = 40;    // brightness: largest wave smoothing (0..40)
const int     POT_MIN           = 0;   // pot turned fully one way
const int     POT_MAX           = 1022;  // pot turned fully the other way
const int     POT_THRESHOLD        = 3;     // minimum change to react (noise filter)
 
// ---------------- Inputs ----------------
const uint8_t NUM_KEYS  = 12;
const uint8_t IDX_RECORD  = 12;
const uint8_t IDX_PLAY   = 13;
const uint8_t NUM_INPUTS  = 14;
 
const uint8_t pins[NUM_INPUTS] = {
  2, 4, 6, 7, A3, 11, 13,      // 0..6  white
  3, 5, 8, 10, 12,             // 7..11 black
  A4,                          // 12 record
  A5                           // 13 play
};
 
const uint16_t noteFreqs[NUM_KEYS] = {
  262, 294, 330, 349, 392, 440, 494,   // C D E F G A B
  277, 311, 370, 415, 466              // C# D# F# G# A#
};
 
bool rawState[NUM_INPUTS];
bool stableState[NUM_INPUTS];
bool justPressed[NUM_INPUTS];
bool justReleased[NUM_INPUTS];
uint32_t tChange[NUM_INPUTS];
 
// ---------------- Audio engine ----------------
// Timer1 in 8-bit phase-correct PWM, no prescaler: 16e6 / 510 = 31372.5 Hz
// 24-bit phase (faster than 32): step = freq * 2^24 / 31372.5
// Computed as (freq * 136902) >> 8
const uint32_t STEP_PER_HZ = 136902UL;
const uint8_t  NUM_VOICES  = 4;     // the interrupt below sums exactly 4
 
// used by the interrupt
volatile __uint24 phase1[NUM_VOICES], phase2[NUM_VOICES];
volatile __uint24 step1[NUM_VOICES], step2[NUM_VOICES];
volatile uint8_t  amp[NUM_VOICES];
const int8_t* volatile activeTable;
 
// used only by the main program
bool     voiceActive[NUM_VOICES];        // true = key held
uint8_t  voiceNote[NUM_VOICES];         // key + octave (see encodeNote)
uint32_t voiceBase[NUM_VOICES];         // step without detune
uint16_t voiceOrder[NUM_VOICES];        // when it started (to find the oldest)
uint16_t orderCounter = 0;
int8_t   voiceOfKey[12];             // voice used by each key, -1 = none
 
int8_t tableA[256];
int8_t tableB[256];
bool   usingA = true;
int8_t sine[256];
 
uint8_t detune = 0;           // 0..254 -> up to ~3 % difference in the 2nd oscillator
int8_t  octave = 0;           // keyboard octave: -1, 0 or +1
 
// adds one voice (2 oscillators); "inline" keeps the interrupt fast
inline __attribute__((always_inline)) void addVoice(const uint8_t v, const int8_t* t, int16_t &sum) {
  uint8_t g = amp[v];
  if (g == 0) return;                // a silent voice costs no processing
  __uint24 f1 = phase1[v];
  __uint24 f2 = phase2[v];
  int16_t mix = ((int16_t)t[(uint8_t)(f1 >> 16)] +
                 (int16_t)t[(uint8_t)(f2 >> 16)]) >> 1;
  phase1[v] = f1 + step1[v];
  phase2[v] = f2 + step2[v];
  sum += (int8_t)((mix * (int16_t)g) >> 8);
}
 
ISR(TIMER1_OVF_vect) {
  const int8_t* t = activeTable;
  int16_t sum = 0;
  addVoice(0, t, sum);
  addVoice(1, t, sum);
  addVoice(2, t, sum);
  addVoice(3, t, sum);
  OCR1A = 128 + (sum >> 2);         // divide by 4: never clips
}
 
// ---------------- Recording / playback ----------------
struct Event {
  uint8_t code;  // bits 0..3: key / 4..5: octave / bit 7: 1 = pressed
  uint8_t delta;   // time since the previous event, in TIME_UNIT_MS
};
 
const uint8_t  BIT_PRESSED  = 0x80;
const uint8_t  NO_NOTE     = 0xFF;
const uint8_t  MAGIC       = 0xB8;  // polyphonic format
const uint16_t ADDR_MAGIC   = 0;
const uint16_t ADDR_COUNT      = 1;
const uint16_t ADDR_DATA    = 2;
 
Event  sequence[MAX_EVENTS];
uint8_t eventCount = 0;
 
bool     recording = false;
uint8_t  openNote[12];             // recorded note not yet released, per key
uint8_t  openCount = 0;
uint32_t tLastEvent = 0;
 
// timbre = position of the 3 pots, each 0..255
struct Timbre {
  uint8_t wave;
  uint8_t detuneAmount;
  uint8_t brightness;
};
 
const uint8_t  TIMBRE_MARK = 0x5C;
const uint16_t ADDR_TIMBRE   = ADDR_DATA + MAX_EVENTS * sizeof(Event);
 
Timbre currentTimbre;                  // pots right now
Timbre recordedTimbre;                // pots at the start of the recording
bool   hasTimbre = false;
bool   usingRecordedTimbre = false;
 
bool     playing = false;
uint8_t  playIdx = 0;
uint32_t tPlay = 0;
 
// ---------------- Note + octave in 1 byte ----------------
// octave code: 0 = normal, 1 = high, 2 = low
// (so old recordings stay valid, in the normal octave)
uint8_t encodeNote(uint8_t key, int8_t oct) {
  uint8_t octCode = (oct > 0) ? 1 : (oct < 0) ? 2 : 0;
  return key | (octCode << 4);
}
 
uint8_t keyOf(uint8_t note) {
  return note & 0x0F;
}
 
int8_t octaveOf(uint8_t note) {
  uint8_t octCode = note >> 4;
  return (octCode == 1) ? 1 : (octCode == 2) ? -1 : 0;
}
 
// ---------------- Waveform ----------------
uint8_t  shapeA = 0, shapeB = 1;
uint16_t shapeFrac = 0;
 
int16_t shape(uint8_t id, uint8_t x) {
  switch (id) {
    case 0: return sine[x];
    case 1: {                                   // triangle
      int16_t v;
      if (x < 64)       v = 2 * (int16_t)x;
      else if (x < 192) v = 256 - 2 * (int16_t)x;
      else              v = 2 * (int16_t)x - 512;
      if (v > 127) v = 127;
      if (v < -127) v = -127;
      return v;
    }
    case 2: return (x < 128) ? (int16_t)x : (int16_t)x - 256;   // sawtooth
    default: return (x < 128) ? 100 : -100;                     // square
  }
}
 
int16_t raw(uint8_t x) {
  int32_t v = (int32_t)shape(shapeA, x) * (256 - shapeFrac)
            + (int32_t)shape(shapeB, x) * shapeFrac;
  return (int16_t)(v >> 8);
}
 
// morph 0..255 sweeps sine -> triangle -> sawtooth -> square
// radius 0..RADIUS_MAX: smooths the table (moving average) and cuts the treble
void buildTable(int8_t* dest, uint8_t morph, uint8_t radius) {
  uint8_t segment = morph / 85;
  if (segment > 2) segment = 2;
  uint16_t frac = (uint16_t)(morph - segment * 85) * 3;
  if (frac > 255) frac = 255;
  shapeA = segment;
  shapeB = segment + 1;
  shapeFrac = frac;
 
  if (radius == 0) {
    for (int16_t i = 0; i < 256; i++) dest[i] = (int8_t)raw((uint8_t)i);
    return;
  }
 
  int16_t window = 2 * (int16_t)radius + 1;
  int16_t sum = 0;
  for (int16_t j = -(int16_t)radius; j <= (int16_t)radius; j++) sum += raw((uint8_t)j);
  for (int16_t i = 0; i < 256; i++) {
    dest[i] = (int8_t)(sum / window);
    sum += raw((uint8_t)(i + radius + 1)) - raw((uint8_t)(i - radius));
  }
}
 
void rebuildTable(uint8_t morph, uint8_t radius) {
  int8_t* dest = usingA ? tableB : tableA;
  buildTable(dest, morph, radius);
  noInterrupts();
  activeTable = dest;
  interrupts();
  usingA = !usingA;
}
 
// ---------------- Voices ----------------
void updateStep(uint8_t v) {
  // 2nd oscillator: up to +3 % (base/32 * detune/256)
  uint32_t extra = ((voiceBase[v] >> 5) * (uint32_t)detune) >> 8;
  __uint24 p1 = voiceBase[v];
  __uint24 p2 = voiceBase[v] + extra;
  noInterrupts();
  step1[v] = p1;
  step2[v] = p2;
  interrupts();
}
 
void updateSteps() {
  for (uint8_t v = 0; v < NUM_VOICES; v++) updateStep(v);
}
 
// picks the voice: 1) the same note still fading  2) the quietest free one
// 3) if all 4 are held, the oldest
uint8_t pickVoice(uint8_t note) {
  for (uint8_t v = 0; v < NUM_VOICES; v++) {
    if (!voiceActive[v] && amp[v] > 0 && voiceNote[v] == note) return v;
  }
  int8_t freeVoice = -1;
  for (uint8_t v = 0; v < NUM_VOICES; v++) {
    if (!voiceActive[v] && (freeVoice < 0 || amp[v] < amp[freeVoice])) freeVoice = v;
  }
  if (freeVoice >= 0) return freeVoice;
  uint8_t oldest = 0;
  for (uint8_t v = 1; v < NUM_VOICES; v++) {
    if ((uint16_t)(orderCounter - voiceOrder[v]) >
        (uint16_t)(orderCounter - voiceOrder[oldest])) oldest = v;
  }
  return oldest;
}
 
// starts playing the note (key + octave) and returns the voice used
uint8_t startVoice(uint8_t note) {
  uint8_t v = pickVoice(note);
  uint32_t p = (uint32_t)noteFreqs[keyOf(note)] * STEP_PER_HZ;
  if (octaveOf(note) > 0) p <<= 1;   // octave up: double the frequency
  if (octaveOf(note) < 0) p >>= 1;   // octave down: half
  voiceBase[v] = p >> 8;
  voiceNote[v] = note;
  voiceOrder[v] = ++orderCounter;
  voiceActive[v] = true;
  if (amp[v] == 0) {                 // start from zero to avoid a click
    noInterrupts();
    phase1[v] = 0;
    phase2[v] = 0;
    interrupts();
  }
  updateStep(v);
  if (DEBUG) {
    Serial.print(F("Note "));
    Serial.print(keyOf(note));
    Serial.print(F("  octave "));
    Serial.print(octaveOf(note));
    Serial.print(F("  voice "));
    Serial.println(v);
  }
  return v;
}
 
// releases all notes (the volume ramps down)
void releaseAll() {
  for (uint8_t v = 0; v < NUM_VOICES; v++) voiceActive[v] = false;
  for (uint8_t i = 0; i < NUM_KEYS; i++) voiceOfKey[i] = -1;
}
 
// delta = +1 up, -1 down; stops at the limits (does not wrap around)
void changeOctave(int8_t delta) {
  int8_t next = octave + delta;
  if (next > OCTAVE_MAX) next = OCTAVE_MAX;
  if (next < OCTAVE_MIN) next = OCTAVE_MIN;
  octave = next;
  Serial.print(F("Octave: "));
  Serial.println(octave);
}
 
void updateEnvelope() {
  static uint32_t last = 0;
  uint32_t now = millis();
  if (now == last) return;
  uint16_t k = now - last;
  last = now;
  if (k > 20) k = 20;
  for (uint8_t i = 0; i < NUM_VOICES; i++) {
    int16_t v = amp[i];
    if (voiceActive[i]) {
      v += (int16_t)ATTACK_STEP * k;
      if (v > VOLUME_MAX) v = VOLUME_MAX;
    } else {
      v -= (int16_t)RELEASE_STEP * k;
      if (v < 0) v = 0;
    }
    amp[i] = (uint8_t)v;
  }
}
 
// ---------------- Timbre ----------------
void applyDetune(uint8_t v) {
  detune = ((uint16_t)v * v) >> 8;        // smooth curve: finer at the start
  updateSteps();
}
 
void applyWave(uint8_t morph, uint8_t brightness) {   // brightness 255 = bright
  uint8_t radius = ((uint16_t)(255 - brightness) * RADIUS_MAX) / 255;
  rebuildTable(morph, radius);
}
 
void useRecordedTimbre() {
  if (!hasTimbre) return;       // old recording: follows the pots
  applyDetune(recordedTimbre.detuneAmount);
  applyWave(recordedTimbre.wave, recordedTimbre.brightness);
  usingRecordedTimbre = true;
}
 
void useCurrentTimbre() {
  if (!usingRecordedTimbre) return;
  usingRecordedTimbre = false;
  applyDetune(currentTimbre.detuneAmount);
  applyWave(currentTimbre.wave, currentTimbre.brightness);
}
 
// after playback, waits for the sound to end (or a new key) to go back
// to the pots' timbre
void updateTimbre() {
  if (playing || !usingRecordedTimbre) return;
  bool keyHeld = false, silent = true;
  for (uint8_t v = 0; v < NUM_VOICES; v++) {
    if (voiceActive[v]) keyHeld = true;
    if (amp[v] > 0) silent = false;
  }
  if (keyHeld || silent) useCurrentTimbre();
}
 
// ---------------- EEPROM ----------------
void saveEEPROM() {
  EEPROM.update(ADDR_MAGIC, MAGIC);
  EEPROM.update(ADDR_COUNT, eventCount);
  for (uint8_t i = 0; i < eventCount; i++) {
    EEPROM.put(ADDR_DATA + i * sizeof(Event), sequence[i]);
  }
  EEPROM.update(ADDR_TIMBRE, TIMBRE_MARK);
  EEPROM.put(ADDR_TIMBRE + 1, recordedTimbre);
}
 
void loadEEPROM() {
  eventCount = 0;
  hasTimbre = false;
  if (EEPROM.read(ADDR_MAGIC) != MAGIC) return;
  uint8_t n = EEPROM.read(ADDR_COUNT);
  if (n > MAX_EVENTS) return;
  for (uint8_t i = 0; i < n; i++) {
    Event e;
    EEPROM.get(ADDR_DATA + i * sizeof(Event), e);
    uint8_t note = e.code & ~BIT_PRESSED;
    if (keyOf(note) >= NUM_KEYS ||
        (note >> 4) > 2) {                       // invalid data: discard everything
      eventCount = 0;
      return;
    }
    sequence[i] = e;
  }
  eventCount = n;
  if (EEPROM.read(ADDR_TIMBRE) == TIMBRE_MARK) {
    EEPROM.get(ADDR_TIMBRE + 1, recordedTimbre);
    hasTimbre = true;
  }
}
 
// ---------------- Recording ----------------
uint8_t toUnits(uint32_t ms) {
  uint32_t u = (ms + TIME_UNIT_MS / 2) / TIME_UNIT_MS;
  return (u > 255) ? 255 : (uint8_t)u;
}
 
void recordEvent(uint8_t code) {
  if (eventCount >= MAX_EVENTS) return;
  uint32_t now = millis();
  uint8_t d = 0;
  if (eventCount > 0 && (int32_t)(now - tLastEvent) > 0) {
    d = toUnits(now - tLastEvent);
  }
  // very short note: ensure at least 1 unit between press and release
  if (d == 0 && !(code & BIT_PRESSED)) {
    for (int16_t j = (int16_t)eventCount - 1; j >= 0; j--) {
      if (sequence[j].code == (code | BIT_PRESSED)) { d = 1; break; }
      if (sequence[j].delta != 0) break;
    }
  }
  // advance in whole steps so the rounding error does not accumulate
  if (eventCount == 0 || d == 255) tLastEvent = now;
  else tLastEvent += (uint32_t)d * TIME_UNIT_MS;
  sequence[eventCount].code = code;
  sequence[eventCount].delta = d;
  eventCount++;
}
 
void recordPress(uint8_t key, uint8_t note) {
  // only accepts if this event and the "release" of every open note fit
  if ((uint16_t)eventCount + openCount + 2 > MAX_EVENTS) return;
  recordEvent(note | BIT_PRESSED);
  openNote[key] = note;
  openCount++;
}
 
void recordRelease(uint8_t key) {
  if (openNote[key] == NO_NOTE) return;   // was not recorded
  recordEvent(openNote[key]);
  openNote[key] = NO_NOTE;
  openCount--;
}
 
void stopPlayback() {
  playing = false;
  releaseAll();
}
 
void stopRecording() {
  for (uint8_t i = 0; i < NUM_KEYS; i++) recordRelease(i);
  recording = false;
  saveEEPROM();
  Serial.print(F("Recording saved. Notes: "));
  Serial.println(eventCount / 2);
}
 
void toggleRecording() {
  if (recording) {
    stopRecording();
    return;
  }
  if (playing) stopPlayback();
  useCurrentTimbre();
  recordedTimbre = currentTimbre;
  hasTimbre = true;
  recording = true;
  eventCount = 0;
  openCount = 0;
  for (uint8_t i = 0; i < NUM_KEYS; i++) openNote[i] = NO_NOTE;
  Serial.println(F("Recording... (play the keys; long-click RECORD to save)"));
}
 
// ---------------- Playback ----------------
void togglePlayback() {
  if (recording) {
    Serial.println(F("Finish recording before playing."));
    return;
  }
  if (playing) {
    stopPlayback();
    Serial.println(F("Playback stopped."));
    return;
  }
  if (eventCount == 0) {
    Serial.println(F("Nothing recorded."));
    return;
  }
  releaseAll();
  useRecordedTimbre();
  playing = true;
  playIdx = 0;
  tPlay = millis();
  Serial.println(F("Playing..."));
}
 
void updatePlayback() {
  uint32_t now = millis();
  while (playIdx < eventCount) {
    uint32_t wait = (uint32_t)sequence[playIdx].delta * TIME_UNIT_MS;
    if (now - tPlay < wait) return;
    tPlay += wait;
    uint8_t code = sequence[playIdx].code;
    uint8_t note = code & ~BIT_PRESSED;
    if (code & BIT_PRESSED) {
      startVoice(note);
    } else {
      for (uint8_t v = 0; v < NUM_VOICES; v++) {
        if (voiceActive[v] && voiceNote[v] == note) voiceActive[v] = false;
      }
    }
    playIdx++;
  }
  stopPlayback();
  Serial.println(F("End."));
}
 
// ---------------- Inputs ----------------
void readInputs() {
  uint32_t now = millis();
  for (uint8_t i = 0; i < NUM_INPUTS; i++) {
    justPressed[i] = false;
    justReleased[i] = false;
    uint8_t db = (i >= NUM_KEYS) ? DEBOUNCE_BUTTON_MS : DEBOUNCE_KEY_MS;
    bool reading = digitalRead(pins[i]);
    if (reading != rawState[i]) {
      rawState[i] = reading;
      tChange[i] = now;
    } else if (reading != stableState[i] && (now - tChange[i]) >= db) {
      stableState[i] = reading;
      if (reading == LOW) justPressed[i] = true;
      else             justReleased[i] = true;
    }
  }
}
 
// Tells short and long clicks apart on the RECORD and PLAY buttons.
// A short click is only recognised on release; a long one as soon as the time is reached.
const uint8_t NO_CLICK   = 0;
const uint8_t SHORT_CLICK = 1;
const uint8_t LONG_CLICK = 2;
 
uint8_t readClick(uint8_t i) {
  static uint32_t startTime[2];
  static bool pending[2] = { false, false };
  uint8_t b = i - NUM_KEYS;                   // 0 = RECORD, 1 = PLAY
  if (justPressed[i]) {
    startTime[b] = millis();
    pending[b] = true;
  }
  if (!pending[b]) return NO_CLICK;        // nothing pressed or already handled
  if (millis() - startTime[b] >= LONG_PRESS_MS) {
    pending[b] = false;                      // ignore the release afterwards
    return LONG_CLICK;
  }
  if (justReleased[i]) {
    pending[b] = false;
    return SHORT_CLICK;
  }
  return NO_CLICK;
}
 
// polyphonic: each pressed key takes a voice until released
void processKeys() {
  // releases first, to free voices before the new ones
  for (uint8_t i = 0; i < NUM_KEYS; i++) {
    if (justReleased[i] && voiceOfKey[i] >= 0) {
      voiceActive[voiceOfKey[i]] = false;
      voiceOfKey[i] = -1;
      if (recording) recordRelease(i);
    }
  }
  for (uint8_t i = 0; i < NUM_KEYS; i++) {
    if (!justPressed[i]) continue;
    uint8_t note = encodeNote(i, octave);
    uint8_t v = startVoice(note);
    for (uint8_t j = 0; j < NUM_KEYS; j++) {  // was the voice another key's?
      if (voiceOfKey[j] == v) {
        voiceOfKey[j] = -1;
        if (recording) recordRelease(j);
      }
    }
    voiceOfKey[i] = v;
    if (recording) recordPress(i, note);
  }
}
 
// ---------------- Potentiometers ----------------
// reading with the 1st sample discarded (the ADC multiplexer needs to settle)
int readAnalog(uint8_t pin) {
  analogRead(pin);
  return (analogRead(pin) + analogRead(pin)) >> 1;
}
 
// converts the real reading range POT_MIN..POT_MAX to 0..255
uint8_t normalize(int a) {
  long v = ((long)a - POT_MIN) * 255L / (POT_MAX - POT_MIN);
  if (v < 0) v = 0;
  if (v > 255) v = 255;
  return (uint8_t)v;
}
 
void readPots(bool force) {
  static uint32_t lastRead = 0, lastPrint = 0;
  static int u0 = -1000, u1 = -1000, u2 = -1000;
  static bool changed = false;
  uint32_t now = millis();
  if (!force && (now - lastRead) < 20) return;
  lastRead = now;
 
  int a0 = readAnalog(A0);
  int a1 = readAnalog(A1);
  int a2 = readAnalog(A2);
 
  bool rebuild = false;
  if (abs(a0 - u0) > POT_THRESHOLD) { u0 = a0; rebuild = true; }
  if (abs(a2 - u2) > POT_THRESHOLD) { u2 = a2; rebuild = true; }
  if (abs(a1 - u1) > POT_THRESHOLD) {
    u1 = a1;
    currentTimbre.detuneAmount = normalize(u1);
    // while the recorded timbre is in use, the turn only counts afterwards
    if (!usingRecordedTimbre) applyDetune(currentTimbre.detuneAmount);
    changed = true;
  }
  if (rebuild) {
    currentTimbre.wave = normalize(u0);
    currentTimbre.brightness = normalize(u2);
    if (!usingRecordedTimbre) applyWave(currentTimbre.wave, currentTimbre.brightness);
    changed = true;
  }
 
  // at most 3 messages per second, so the serial does not choke
  if (DEBUG && changed && (force || (now - lastPrint) >= 300)) {
    lastPrint = now;
    changed = false;
    Serial.print(F("Pots  A0="));
    Serial.print(u0);
    Serial.print(F("  A1="));
    Serial.print(u1);
    Serial.print(F("  A2="));
    Serial.println(u2);
  }
}
 
// ---------------- Setup / loop ----------------
void setup() {
  Serial.begin(9600);
  for (uint8_t i = 0; i < NUM_INPUTS; i++) {
    pinMode(pins[i], INPUT_PULLUP);
    rawState[i] = HIGH;
    stableState[i] = HIGH;
    tChange[i] = 0;
  }
  pinMode(9, OUTPUT);
  releaseAll();
 
  for (int i = 0; i < 256; i++) {
    sine[i] = (int8_t)round(127.0 * sin(i * 2.0 * PI / 256.0));
  }
  activeTable = tableA;
  readPots(true);
 
  loadEEPROM();
 
  TCCR1A = _BV(COM1A1) | _BV(WGM10);   // 8-bit phase-correct PWM
  TCCR1B = _BV(CS10);                  // no prescaler
  OCR1A = 128;
  TIMSK1 = _BV(TOIE1);
 
  Serial.println(F("=== SYNTHESIZER STARTED ==="));
  Serial.print(F("Notes in memory: "));
  Serial.println(eventCount / 2);
  if (DEBUG) {
    // at rest both should show 1; if one shows 0, the button is shorted
    Serial.print(F("RECORD button (A4) = "));
    Serial.println(digitalRead(A4));
    Serial.print(F("PLAY button   (A5) = "));
    Serial.println(digitalRead(A5));
  }
}
 
void loop() {
  readInputs();
  readPots(false);
 
  uint8_t recordClick = readClick(IDX_RECORD);
  if (recordClick == SHORT_CLICK) {
    if (DEBUG) Serial.println(F("[RECORD short]"));
    changeOctave(+1);
  } else if (recordClick == LONG_CLICK) {
    if (DEBUG) Serial.println(F("[RECORD long]"));
    toggleRecording();
  }
 
  uint8_t playClick = readClick(IDX_PLAY);
  if (playClick == SHORT_CLICK) {
    if (DEBUG) Serial.println(F("[PLAY short]"));
    changeOctave(-1);
  } else if (playClick == LONG_CLICK) {
    if (DEBUG) Serial.println(F("[PLAY long]"));
    togglePlayback();
  }
 
  if (playing) updatePlayback();
  else              processKeys();
 
  // memory full: ends the recording by itself
  if (recording && openCount == 0 && eventCount + 2 > MAX_EVENTS) {
    Serial.println(F("Memory full."));
    stopRecording();
  }
 
  updateEnvelope();
  updateTimbre();
}
 