# Cmaj7 Respiro — un accordo che evolve da solo su Arduino Nano

Uno sketch per Arduino Nano che suona un solo accordo, **Do maj7** (Do – Mi – Sol – Si), e lo fa cambiare da solo nel tempo, all'infinito. Nessuna nota estranea: è sempre lo stesso accordo, ma non suona mai due volte uguale. Pensato come sorgente ambient da mandare in un pedale riverbero o in un mixer.

- **Respiro:** ogni nota sale e scende di volume con un ciclo suo (circa 11, 13, 17 e 23 secondi), quindi le combinazioni non si ripetono. Il Do resta sempre presente.
- **Battimenti:** ogni nota è fatta da due oscillatori appena scordati; ogni 8–20 secondi la velocità del battimento cambia.
- **Voicing che migra:** ogni 15–40 secondi una nota cambia ottava in dissolvenza (per esempio da Do2 a Do3 o da Mi4 a Mi5).
- **Filtro:** un passa-basso si apre e si chiude in circa un minuto e mezzo.
- **Avvio morbido:** il volume sale in circa 5 secondi, senza "tump" all'accensione.
- Ogni accensione parte da un punto diverso del ciclo.

| File | Cosa contiene |
|---|---|
| `cmaj7_respiro/cmaj7_respiro.ino` | lo sketch completo |

---

## 1. Cosa serve

- Arduino Nano (ATmega328P) o compatibile
- un jack mono da 3,5 mm o 6,3 mm
- due fili

Nient'altro: niente condensatori, resistenze o schede audio.

## 2. Collegamenti

| Arduino Nano | Jack |
|---|---|
| D8 | punta (segnale) |
| GND | massa (manicotto) |

Il pin A0 va lasciato **scollegato**: il suo rumore serve a rendere casuale ogni accensione.

Manda il jack a un ingresso di linea: mixer, pedale riverbero, scheda audio. Il segnale è un'onda PWM, quindi è meglio non collegarlo direttamente a cuffie o casse amplificate a volume alto.

## 3. Installazione

1. Apri `cmaj7_respiro/cmaj7_respiro.ino` con l'Arduino IDE.
2. Scegli **Strumenti → Scheda → Arduino Nano** e il processore giusto (ATmega328P oppure ATmega328P Old Bootloader per molti cloni).
3. Scegli la porta e premi **Carica**.

Lo sketch non usa librerie esterne e occupa circa 4,5 KB di flash.

## 4. Uso

Alimenta il Nano (USB o pin 5V) e lascialo suonare. Non ci sono comandi: l'accordo evolve da solo.

## 5. Regolazioni

I tempi sono in cima allo sketch:

| Costante | Cosa regola |
|---|---|
| `lfoInc` | velocità del respiro di ogni nota (più alto = più veloce) |
| `FADE_STEP` | durata delle dissolvenze quando una nota cambia ottava |
| `octMin` / `octMax` | ottave minime e massime di ogni nota |
| `minAmp` | volume minimo di ogni nota durante il respiro |
| `oct` | voicing iniziale (Do2, Sol3, Si3, Mi4) |

## 6. Note tecniche

- Campionamento a 16 kHz, 8 bit, sintesi a tabella con sinusoide più seconda e terza armonica.
- D8 non ha PWM hardware: il PWM (portante a 62,5 kHz, non udibile) lo genera il **Timer2** tramite due interrupt minimi in assembly.
- Il **Timer1** fa da orologio di campionamento; il **Timer0** è spento per non sporcare l'audio, quindi `millis()` e `delay()` non funzionano nello sketch.
- Compilato e verificato con il core Arduino AVR ufficiale, senza errori né warning.

---

Un progetto di **wired.velvet** · [Instagram](https://www.instagram.com/wired.velvet/)
