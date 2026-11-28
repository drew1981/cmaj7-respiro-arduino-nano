/*
  Cmaj7 che respira — Arduino Nano
  Collegamenti: D8 -> punta del jack, GND -> massa. Nient'altro.

  Suona sempre e solo Do - Mi - Sol - Si, ed evolve da solo:
   - ogni nota "respira" con un LFO di volume a periodo diverso
     (circa 11, 13, 17, 23 s): non si riallineano mai uguali
   - ogni nota e' fatta da due oscillatori appena scordati
     (battimenti lenti che cambiano nel tempo)
   - ogni 15-40 s una nota cambia ottava in dissolvenza
     (stesso accordo, voicing diverso)
   - un filtro passa-basso si apre e si chiude in circa un minuto e mezzo

  Nota tecnica: D8 non ha PWM hardware, quindi il PWM lo fa il Timer2
  via interrupt (portante a 62,5 kHz, non udibile).
  millis() e delay() non funzionano: il Timer0 e' spento per non sporcare l'audio.
*/

#include <avr/interrupt.h>

#define FS        16000UL   // frequenza di campionamento
#define CTRL_HZ   250UL     // aggiornamenti lenti: ogni 64 campioni
#define FADE_STEP 90        // dissolvenza cambio ottava: ~3 s fuori + ~3 s dentro

int8_t wave[256];   // forma d'onda calda: sinusoide + 2a e 3a armonica
int8_t sinT[256];   // sinusoide pura per gli LFO

// Do2 Mi2 Sol2 Si2: le ottave si contano da qui
const float   baseHz[4] = {65.406, 82.407, 97.999, 123.471};
const uint8_t octMin[4] = {0, 1, 1, 1};       // Do: Do2-Do3; Mi, Sol, Si: ottave 3-5
const uint8_t octMax[4] = {1, 3, 3, 3};
const uint8_t minAmp[4] = {140, 30, 30, 30};  // il Do resta sempre presente
const uint8_t lfoInc[4] = {24, 20, 15, 11};   // periodi del respiro ~11, 13, 17, 23 s

uint16_t incTab[4][4];            // [nota][ottava 2..5]
uint8_t  oct[4] = {0, 2, 1, 1};   // voicing iniziale: Do2 Sol3 Si3 Mi4
uint8_t  det[4] = {1, 2, 1, 3};   // scordatura del secondo oscillatore
uint16_t incA[4], incB[4], phA[4], phB[4];
uint16_t lfoPh[4];
uint16_t fade[4] = {65535, 65535, 65535, 65535};
volatile uint8_t amp[4];

uint16_t rngState = 1;
uint16_t rnd(uint16_t n) {        // casuale 0..n-1 (xorshift16, veloce)
  rngState ^= rngState << 7;
  rngState ^= rngState >> 9;
  rngState ^= rngState << 8;
  return rngState % n;
}

void setInc(uint8_t v) {
  incA[v] = incTab[v][oct[v]];
  incB[v] = incA[v] + det[v];
}

// PWM software su D8 (PB0): alto a inizio ciclo, basso al valore di OCR2A
ISR(TIMER2_OVF_vect, ISR_NAKED) {
  asm volatile("sbi %0, 0" :: "I" (_SFR_IO_ADDR(PORTB)));
  reti();
}
ISR(TIMER2_COMPA_vect, ISR_NAKED) {
  asm volatile("cbi %0, 0" :: "I" (_SFR_IO_ADDR(PORTB)));
  reti();
}

void setup() {
  for (uint8_t i = 0; i < 16; i++) rngState = (rngState << 1) ^ analogRead(A0);  // A0 scollegato = rumore
  if (rngState == 0) rngState = 1;

  for (int i = 0; i < 256; i++) {
    float x = i * TWO_PI / 256.0;
    wave[i] = (int8_t)(110.0 * (sin(x) + 0.30 * sin(2 * x) + 0.12 * sin(3 * x)));
    sinT[i] = (int8_t)(127.0 * sin(x));
  }
  for (uint8_t n = 0; n < 4; n++) {
    for (uint8_t o = 0; o < 4; o++)
      incTab[n][o] = (uint16_t)(baseHz[n] * (1 << o) * 65536.0 / FS + 0.5);
    setInc(n);
    lfoPh[n] = rnd(65535);        // ogni accensione parte da un punto diverso
  }

  pinMode(8, OUTPUT);
  TIMSK0 = 0;                     // spegne l'interrupt di millis(): niente jitter

  // Timer1: orologio di campionamento a 16 kHz (letto a polling)
  TCCR1A = 0;
  TCCR1B = _BV(WGM12) | _BV(CS10);
  OCR1A  = F_CPU / FS - 1;
  TIMSK1 = 0;

  // Timer2: fast PWM a 62,5 kHz, pin hardware scollegati
  OCR2A  = 16;
  TCCR2A = _BV(WGM21) | _BV(WGM20);
  TCCR2B = _BV(CS20);
  TIMSK2 = _BV(TOIE2) | _BV(OCIE2A);

  for (uint8_t v = 16; v < 128; v++) {  // sale piano a meta' tensione: niente "tump"
    OCR2A = v;
    delayMicroseconds(4000);
  }
}

void loop() {
  uint8_t  sc = 0;
  uint32_t tick = 0;
  uint32_t nextMove = CTRL_HZ * 20;
  uint32_t nextDet  = CTRL_HZ * 12;
  int8_t   moving = -1;           // nota che sta cambiando ottava
  bool     fadingIn = false;
  uint8_t  newOct = 0;
  uint16_t cutPh = 0, masterAcc = 0;
  uint8_t  cut = 255, master = 0;
  int16_t  lp = 0;

  for (;;) {
    while (!(TIFR1 & _BV(OCF1A))) {}   // aspetta il prossimo campione
    TIFR1 = _BV(OCF1A);

    // ---------- audio, 16000 volte al secondo ----------
    int16_t mix = 0;
    for (uint8_t v = 0; v < 4; v++) {
      phA[v] += incA[v];
      phB[v] += incB[v];
      int8_t s = (wave[phA[v] >> 8] + wave[phB[v] >> 8]) >> 1;
      mix += ((int16_t)s * amp[v]) >> 8;
    }
    lp += (int16_t)(((int32_t)(mix - lp) * cut) >> 8);   // passa-basso a un polo
    int16_t o = 128 + (lp >> 2);
    if (o < 16) o = 16; else if (o > 240) o = 240;
    OCR2A = o;

    // ---------- evoluzione, 250 volte al secondo ----------
    if (++sc & 63) continue;
    tick++;

    // entrata dolce all'accensione (~5 s)
    if (masterAcc < 65535 - 52) masterAcc += 52;
    master = masterAcc >> 8;

    // filtro che si apre e si chiude (~90 s)
    cutPh += 3;
    cut = 48 + (((uint16_t)(uint8_t)(sinT[cutPh >> 8] + 128) * 207) >> 8);

    // respiro di ogni nota
    for (uint8_t v = 0; v < 4; v++) {
      lfoPh[v] += lfoInc[v];
      uint8_t l = sinT[lfoPh[v] >> 8] + 128;
      uint8_t b = minAmp[v] + (((uint16_t)l * (255 - minAmp[v])) >> 8);
      uint16_t a = ((uint16_t)b * (fade[v] >> 8)) >> 8;
      amp[v] = (a * master) >> 8;
    }

    // una nota cambia ottava, in dissolvenza
    if (moving >= 0) {
      if (!fadingIn) {
        if (fade[moving] > FADE_STEP) fade[moving] -= FADE_STEP;
        else { fade[moving] = 0; oct[moving] = newOct; setInc(moving); fadingIn = true; }
      } else {
        if (fade[moving] < 65535 - FADE_STEP) fade[moving] += FADE_STEP;
        else { fade[moving] = 65535; moving = -1; }
      }
    } else if (tick >= nextMove) {
      moving = rnd(4);
      do newOct = octMin[moving] + rnd(octMax[moving] - octMin[moving] + 1);
      while (newOct == oct[moving]);
      fadingIn = false;
      nextMove = tick + CTRL_HZ * 15 + rnd(CTRL_HZ * 25);   // prossimo tra 15 e 40 s
    }

    // i battimenti cambiano velocita' ogni tanto
    if (tick >= nextDet) {
      uint8_t v = rnd(4);
      det[v] = rnd(4);
      setInc(v);
      nextDet = tick + CTRL_HZ * 8 + rnd(CTRL_HZ * 12);      // tra 8 e 20 s
    }
  }
}
