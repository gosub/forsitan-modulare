# Medulla: documento di design

Nome: **Medulla** (latino: midollo, nucleo). Il modulo estrae il nucleo tonale di un suono e lo separa dalla sua scorza rumorosa.

## 1. Sommario

Modulo VCV Rack non-realtime nell'analisi e realtime nella riproduzione. Registra (mono/stereo) o carica un file audio fino a 60 s, lo separa in componenti armonica (H), percussiva/rumorosa (P) e residua (R) con HPSS a filtro mediano, poi le riproduce con time-stretch, direzione e pitch shift indipendenti per componente: phase vocoder per H, overlap-add per P e R.

Funzione distintiva: lo stretch di H e P può divergere (Δ), anche con una componente sotto 1x e l'altra sopra 1x. Ne risulta un phasing tra corpo tonale e parte rumorosa dello stesso suono.

## 2. Riferimenti

- Fitzgerald, D. (2010). *Harmonic/Percussive Separation Using Median Filtering*. DAFx-10.
- Driedger, J., Müller, M., Ewert, S. (2014). *Improving Time-Scale Modification of Music Signals Using Harmonic-Percussive Separation*. IEEE Signal Processing Letters 21(1).
- Driedger, J., Müller, M., Disch, S. (2014). *Extending Harmonic-Percussive Separation of Audio Signals*. ISMIR 2014. (margine β, componente residua)
- Driedger, J., Müller, M. (2016). *A Review of Time-Scale Modification of Music Signals*. Applied Sciences 6(2).
- Laroche, J., Dolson, M. (1999). *Improved Phase Vocoder Time-Scale Modification of Audio*. IEEE TSAP 7(3). (identity phase locking)
- Laroche, J., Dolson, M. (1999). *New Phase-Vocoder Techniques for Real-Time Pitch Shifting, Chorusing, Harmonizing, and Other Exotic Audio Modifications*. JAES 47(11). (pitch shift per spostamento dei picchi)
- Nasca, P. *Paul's Extreme Sound Stretch*. (randomizzazione delle fasi)

Ispirazioni di interfaccia: iZotope RX Deconstruct (gain per componente, bilanciamento tonale/rumoroso), Bitwig Transient Split (bias di analisi), FluCoMa HPSS (modalità di maschera), Tonecarver Blur e PaulXStretch (buffer con testina e freeze).

## 3. Flusso

```
IN L/R ──REC──┐
FILE ──LOAD───┴─> buffer originale ──(worker)── HPSS ──> H, P, R (durata originale)
                                                              │
           STRETCH, Δ, REVERSE, FREEZE, POS, LOOP ──> 3 testine realtime
                                                              │
                              PITCH ──> PV(H)  OLA(P)  OLA(R) ──> uscite + MIX
```

La separazione non dipende da stretch, direzione e pitch: si calcola una volta per buffer e per set di parametri di analisi. Stretch, direzione e pitch sono interamente realtime e quindi modulabili via CV.

## 4. Stati

| Stato | Descrizione | Uscite audio |
|---|---|---|
| EMPTY | nessun buffer | silenzio |
| RECORDING | scrittura del buffer in corso | ultimo buffer analizzato, se esiste, altrimenti silenzio |
| LOADING | lettura file nel worker | come sopra |
| ANALYZING | HPSS nel worker | come sopra |
| READY | buffer e componenti disponibili | riproduzione |

Transizioni:
- REC start: EMPTY/READY → RECORDING.
- REC stop o raggiungimento della durata massima: RECORDING → ANALYZING.
- LOAD: qualsiasi stato tranne RECORDING → LOADING → ANALYZING. Un LOAD durante RECORDING viene ignorato.
- Modifica di un parametro di analisi in READY: debounce 500 ms, poi ANALYZING. Un'analisi in corso viene annullata e riavviata.
- Fine analisi: swap atomico dei buffer → READY. Le testine mantengono la posizione relativa (frazione del loop).
- CLEAR: → EMPTY.

## 5. Architettura

### 5.1 Thread

- **Audio thread** (`process()`): registrazione, testine, PV, OLA, mix. Nessuna allocazione, nessun lock bloccante, nessun I/O.
- **Worker thread** (uno per istanza, avviato nel costruttore, fermato nel distruttore): coda di job `LOAD`, `ANALYZE`, `SAVE`, `EXPORT_STEMS`, `EXPORT_RENDER`, `RESAMPLE`. Ogni job controlla un flag atomico di cancellazione.
- **Pubblicazione dei risultati**: il worker costruisce una struttura immutabile `Analysis { original, H, P, R, channels, length, sampleRate }` e la pubblica con un puntatore atomico. L'audio thread la legge all'inizio di ogni blocco. La struttura precedente non viene liberata dall'audio thread: torna al worker tramite una coda lock-free per la deallocazione.
- **Buffer di registrazione**: preallocato alla durata massima corrente all'avvio della registrazione (allocazione fatta dal worker su richiesta, con stato RECORDING attivato solo a buffer pronto; latenza trascurabile).

### 5.2 Formato interno

- Campioni `float`, in volt (±5 V nominali). Il file caricato è scalato da ±1.0 a ±5 V; il salvataggio fa l'inverso.
- Mono o stereo. Il numero di canali è fissato all'inizio della registrazione (IN R collegato = stereo) o dal file (canali oltre il secondo ignorati).
- Frequenza di campionamento: quella del motore Rack. I file con frequenza diversa vengono convertiti al caricamento (`dsp::SampleRateConverter`).

## 6. Analisi (HPSS)

Per ogni canale (o sul mid, vedi 6.4):

1. STFT: finestra Hann, dimensione N_a (menu, default 4096), hop N_a/4.
2. Spettrogramma di ampiezza |X|.
3. **Stima armonica** H̃: filtro mediano lungo il tempo, lunghezza `H LEN` convertita in frame (`round(ms·sr/1000/hop)`, forzata dispari, minimo 3).
4. **Stima percussiva** P̃: filtro mediano lungo la frequenza, lunghezza `P LEN` convertita in bin (`round(Hz·N_a/sr)`, forzata dispari, minimo 3).
5. **Bias**: P̃ ← P̃ · 4^BIAS. BIAS > 0 sposta la classificazione verso P, BIAS < 0 verso H.
6. **Maschere** (β = MARGIN ≥ 1):
   - **Soft** (default):
     `M_H = H̃² / (H̃² + (β·P̃)²)`,
     `M_P = P̃² / (P̃² + (β·H̃)²)`,
     `M_R = 1 − M_H − M_P` (sempre ≥ 0 per β ≥ 1).
   - **Binaria**:
     `M_H = [H̃ / (P̃+ε) > β]`,
     `M_P = [P̃ / (H̃+ε) ≥ β]`,
     `M_R = 1 − M_H − M_P`.
   - Con β = 1 si ha M_R = 0 in entrambe le modalità: R è silenzio.
7. Applicazione delle maschere allo spettro complesso X, ISTFT (overlap-add con normalizzazione della finestra), troncamento alla lunghezza originale.

Proprietà attesa: H + P + R = originale, a meno di errore numerico.

### 6.1 Costi

60 s stereo a 48 kHz, N_a = 4096, hop 1024: circa 2800 frame per canale. Il filtro mediano domina; con una finestra mobile (es. due heap o `std::nth_element` su finestre piccole) l'analisi deve restare entro pochi secondi su una CPU desktop. Obiettivo: < 5 s per 60 s stereo.

### 6.2 Progresso

Il worker aggiorna un `std::atomic<float> progress` (0..1) letto dal display.

### 6.3 Parametri di analisi senza CV

H LEN, P LEN, BIAS, MARGIN e le opzioni di analisi del menu non hanno ingressi CV: ogni modifica richiede un'analisi offline. Le manopole sono normali parametri Rack (salvati con la patch).

### 6.4 Stereo

Menu `Stereo mask`:
- **Linked (mid)** (default): H̃ e P̃ calcolati su |X_L + X_R|/2; le stesse maschere applicate a L e R. Evita ondeggiamenti dell'immagine stereo.
- **Independent**: maschere per canale.

## 7. Riproduzione, stretch, direzione e pitch

### 7.1 Testine

Tre testine, una per componente: `pos_H`, `pos_P`, `pos_R` (in campioni, `double`). A ogni campione di uscita la testina avanza di `d_k/α_k`, dove α_k è il fattore di stretch della componente (α > 1 = più lento) e d_k ∈ {+1, −1} la direzione (7.10).

### 7.2 Fattori di stretch

- `S` = STRETCH (manopola + CV) in ottave: `log2(S) = knob + V_stretch` (1 V = raddoppio della durata).
- `Δ` = DELTA (manopola + CV) in ottave: `Δ = knob + V_delta`.
- `α_H = S · 2^(+Δ/2)`, `α_P = S · 2^(−Δ/2)`.
- `α_R = α_P` oppure `α_H` (menu `R follows`, default P).
- Clamp finale di ogni α_k in [1/16, 64].

Esempio: S = 1x, Δ = +2 → H a 2x, P a 0.5x.

### 7.3 Loop

- LOOP START e LOOP END: frazione 0..1 della durata del buffer, con CV (0..10 V → 0..1, sommato alla manopola). Se START > END, vengono scambiati. Lunghezza minima del loop: N_pv campioni.
- Menu `Loop mode`:
  - **Independent** (default): ogni testina cicla per conto proprio.
  - **Sync to H**: al wrap di H, P e R vengono riportate a LOOP START.
  - **One-shot**: ogni testina si ferma a LOOP END. Comportamento a fine corsa da menu `One-shot end`: **Silence** (default) o **Hold** (freeze sull'ultimo frame).
- RESET (trigger): tutte le testine a LOOP START.

### 7.4 Freeze

Ingresso FREEZE polifonico: canale 1 → H, canale 2 → P, canale 3 → R. Con un cavo mono il gate vale per tutte. Più il pulsante FREEZE sul pannello (latch, vale per tutte, in OR con il gate). In freeze la testina non avanza; il motore continua a sintetizzare frame dalla stessa posizione.

### 7.5 Scrub (POS)

Se l'ingresso POS è collegato, le testine non avanzano liberamente: la posizione è `LOOP START + V/10 · (LOOP END − LOOP START)`. Ingresso polifonico: canali 1, 2, 3 → H, P, R; mono → tutte.

Menu `Δ in scrub`:
- **Ignore** (default): con POS mono le tre testine sono allineate.
- **Offset**: P e R spostate rispetto a H di `Δ · 5%` della lunghezza del loop (con wrap).

In scrub i motori PV e OLA lavorano allo stesso modo: sintetizzano dalla posizione corrente a ogni hop. Lo stretch effettivo è determinato dalla velocità di variazione di POS.

### 7.6 Phase vocoder (H)

Streaming, a velocità variabile, robusto a freeze e scrub.

- Finestra Hann N_pv (menu, default 4096), hop di sintesi Hs = N_pv/4.
- A ogni hop di sintesi, con testina in posizione p:
  1. analisi di due frame alla sorgente: in p − Hs e in p;
  2. frequenza istantanea per bin dalla differenza di fase tra i due frame (con correzione di unwrapping rispetto alla frequenza del bin);
  3. fase di uscita: `φ_out += ω · Hs`;
  4. ampiezza: quella del frame in p;
  5. pitch shift nel dominio spettrale, se ρ_H ≠ 1 (7.11);
  6. IFFT, finestra di sintesi, overlap-add con normalizzazione.
- La frequenza istantanea è stimata sempre dai frame in p − Hs e p, indipendentemente dalla direzione: in reverse cambia solo il verso in cui avanza p.
- Perché il frame dietro p e non davanti: a 1x la testina avanza proprio di Hs, quindi l'avanzamento di fase applicato è quello che l'ingresso ha fatto tra i due frame e la fase di uscita coincide con quella d'ingresso, anche per il rumore. Con il frame in p + Hs ogni hop applica l'avanzamento dell'hop successivo: sui toni stazionari non cambia nulla, ma il contenuto non stazionario di H si rimescola (misurato: MIX − ingresso a −20 dB invece di −65 dB).
- Menu `PV phase`:
  - **Standard**: propagazione per bin.
  - **Phase locked** (default): identity phase locking (Laroche-Dolson). Si trovano i picchi dello spettro; i bin nella regione di un picco mantengono la relazione di fase originale con il picco.
  - **Random**: fasi di uscita casuali a ogni frame (PaulStretch). Indicato per α > 8 con N_pv = 8192.
- Menu `Stereo phase`:
  - **Linked** (default): propagazione calcolata sul mid; per ciascun canale `φ_c,out = φ_mid,out + (φ_c,in − φ_mid,in)`. Conserva le differenze di fase interaurali.
  - **Independent**.
- FFT: `dsp::RealFFT` di Rack (pffft).

### 7.7 Overlap-add (P, R)

- Finestra Hann N_ola (menu, default 512), hop di sintesi N_ola/2.
- A ogni hop: lettura del segmento di sorgente centrato in p (con jitter), di lunghezza `N_ola · ρ_k` e ricampionato a N_ola campioni (interpolazione cubica; con ρ = 1 è una copia), finestra, overlap-add. Nessuna FFT. Il ricampionamento del grano realizza il pitch shift (7.11).
- In reverse il grano può essere letto al contrario (menu `OLA reverse grains`, 7.10).
- Menu `OLA jitter`: **Off**, **Low** (±N_ola/4), **High** (±N_ola). Offset casuale della posizione di lettura a ogni frame. Riduce la periodicità udibile a stretch elevati e in freeze. Default Low.
- Nota: a α > 2 l'OLA ripete i transienti (flam) e rende granulari le code rumorose. È un comportamento atteso, documentato nel manuale.
- Nota: i grani si incontrano con fasi arbitrarie, quindi un sinusoide puro in P non esce alla frequenza trasposta (a ρ = 2, 440 Hz escono a circa 815 Hz). Su rumore e transienti, che sono il contenuto di P e R, lo spettro si sposta del fattore ρ (verificato sul baricentro spettrale).

### 7.8 Allineamento

Ogni frame (PV) o grano (OLA) è centrato sulla testina e scritto a partire dal campione di uscita corrente, quindi il PV ha latenza N_pv/2 e l'OLA N_ola/2. Le uscite P e R vengono ritardate di `(N_pv − N_ola)/2` campioni (linea di ritardo preallocata) così che a S = 1x, Δ = 0 le tre componenti siano allineate e MIX ≈ originale ritardato di N_pv/2.

### 7.9 Costi realtime

Per hop di sintesi del PV (1024 campioni con N_pv = 4096) e per canale: 2 FFT + 1 IFFT. Per stereo: 6 trasformate ogni 1024 campioni. Il pitch shift spettrale aggiunge una scansione lineare dei bin. L'OLA, anche con ricampionamento dei grani, è trascurabile. Atteso ben sotto l'1% di un core per istanza.

### 7.10 Direzione (reverse)

- Pulsante REVERSE (latch, vale per tutte) e ingresso REVERSE polifonico: canali 1, 2, 3 → H, P, R; mono → tutte. Gate alto = all'indietro. Pulsante e gate in XOR: con il pulsante attivo, un gate alto riporta la componente in avanti.
- d_k = −1 in reverse. Il cambio di direzione è immediato; per evitare click, il PV prosegue con la propria accumulazione di fase e l'OLA con il proprio overlap-add, senza reset.
- Loop in reverse:
  - **Independent**: la testina che scende sotto LOOP START riparte da LOOP END.
  - **Sync to H**: al wrap di H, P e R vengono riportate al punto di partenza della propria direzione (LOOP START se avanti, LOOP END se indietro).
  - **One-shot**: la testina si ferma a LOOP START.
  - RESET: ogni testina va al punto di partenza della propria direzione.
  - EOC: emesso a ogni wrap o fine corsa, in entrambe le direzioni.
- PV in reverse: le ampiezze seguono la testina all'indietro, quindi gli inviluppi risultano invertiti (attacchi lenti, chiusure secche). La struttura armonica di ogni frame resta quella originale.
- OLA in reverse, menu `OLA reverse grains`:
  - **On** (default): ogni grano viene letto al contrario. Il risultato equivale a un nastro rovesciato e allungato.
  - **Off**: i grani restano in avanti, solo la sequenza procede all'indietro. Il risultato è un reverse granulare, con attacchi che restano riconoscibili.
- Scrub: con POS collegato la direzione è data dal verso di variazione di POS; REVERSE agisce solo su `OLA reverse grains` (grani rovesciati quando POS scende).

### 7.11 Pitch shift

- Manopola PITCH: −24..+24 semitoni, default 0, valida per tutte le componenti.
- Ingresso PITCH polifonico, 1 V/oct, sommato alla manopola: canali 1, 2, 3 → H, P, R; mono → tutte.
- Fattore: `ρ_k = 2^(PITCH/12 + V_k)`, clamp in [1/4, 4].
- Menu `Pitch quantize`: **Off** (default) / **Semitones**. Arrotonda `PITCH/12 + V_k` al semitono più vicino.
- Indipendente dallo stretch: pitch e durata sono separati.
- **H (PV)**:
  - con `PV phase` = Phase locked: spostamento dei picchi (Laroche-Dolson 1999, JAES). Ogni regione di picco viene traslata in blocco alla frequenza `ρ · f_picco`, con correzione di fase della regione; l'inviluppo di ampiezza della regione è conservato.
  - con Standard e Random: scalatura dei bin. Ampiezza e frequenza istantanea del bin k vengono assegnate al bin `round(k · ρ)` con frequenza `ρ · ω_k`; collisioni sommate in ampiezza, buchi lasciati a zero.
- **P e R (OLA)**: ricampionamento del grano (7.7). Con ρ > 1 il grano copre più sorgente e i transienti si accorciano; con ρ < 1 il contrario.
- Nessuna conservazione delle formanti: lo spettro intero viene traslato. Effetto voluto (timbro "chipmunk" o "gigante").
- Il pitch non modifica la velocità delle testine: con ρ ≠ 1 il segmento letto dall'OLA è più lungo o più corto, ma è sempre centrato su p.

## 8. Mix

- LEVEL H, LEVEL P, LEVEL R: 0..2 (0..+6 dB), default 1. CV 0..10 V sommato (10 V = +1).
- MIX L/R = Σ level_k · componente_k.
- Con buffer mono, le uscite R (destre) replicano le sinistre.

## 9. Registrazione

- Pulsante REC e ingresso REC. Menu `REC input`: **Gate** (default: registra finché il gate è alto) o **Toggle** (ogni trigger avvia/ferma).
- La registrazione parte sempre dall'inizio del buffer e si ferma da sola alla durata massima.
- Canali: stereo se IN R è collegato all'avvio, altrimenti mono.
- A fine registrazione: buffer marcato **unsaved**, analisi automatica.
- Menu `Normalize`: **Off** (default) / **On**. Se attivo, normalizza il picco a ±5 V dopo registrazione o caricamento, prima dell'analisi.

## 10. File e persistenza

### 10.1 Regola

L'audio non viene mai salvato automaticamente con la patch. La patch conserva solo il percorso del file associato al buffer, se esiste.

- Buffer da file caricato: percorso salvato; ricaricato all'apertura della patch.
- Registrazione live non salvata: persa alla chiusura della patch. Il display mostra un indicatore **UNSAVED**.
- Registrazione salvata con `Save buffer as...`: il percorso del file salvato diventa il percorso associato; l'indicatore UNSAVED si spegne.

### 10.2 Caricamento

- Drag&drop sul modulo (`onPathDrop`) e menu `Load audio...` (osdialog).
- Formati: WAV, FLAC, MP3 (dr_wav, dr_flac, dr_mp3).
- File più lungo della durata massima: troncato; il display mostra **TRUNCATED** per alcuni secondi.
- File mancante all'apertura della patch: stato EMPTY, il display mostra **FILE MISSING** e il nome del file. Il percorso resta salvato fino a CLEAR o a un nuovo caricamento.

### 10.3 Salvataggio ed export

- `Save buffer as...`: buffer originale, WAV 32 bit float, frequenza del motore.
- `Export stems...`: H, P, R non allungati come `<nome>_H.wav`, `<nome>_P.wav`, `<nome>_R.wav` (R solo se β > 1).
- `Export stretched render...`: render offline nel worker con i valori correnti di S, Δ, direzione, pitch, loop, livelli e opzioni, senza modulazioni CV. Durata: un passaggio completo della testina H sul loop (con `Loop mode` One-shot o Sync: identico; con Independent: P e R ciclano nel frattempo). File: `<nome>_render.wav` (MIX) più opzionalmente gli stem allungati (sottovoce `Include stretched stems`).

### 10.4 JSON della patch

```json
{
  "filePath": "/percorso/file.wav",
  "maxLength": 60,
  "recInputMode": "gate",
  "normalize": false,
  "fftSizeAnalysis": 4096,
  "maskType": "soft",
  "stereoMask": "linked",
  "pvSize": 4096,
  "pvPhase": "locked",
  "stereoPhase": "linked",
  "olaSize": 512,
  "olaJitter": "low",
  "loopMode": "independent",
  "oneShotEnd": "silence",
  "rFollows": "P",
  "deltaInScrub": "ignore",
  "olaReverseGrains": true,
  "pitchQuantize": false,
  "freezeLatch": false,
  "reverseLatch": false
}
```

I parametri a manopola sono salvati da Rack.

## 11. Memoria e limiti

- Menu `Max length`: 15, 30, 45, 60 s (default 60). La modifica vale per la prossima registrazione o caricamento; il buffer corrente non viene troncato.
- Occupazione a 60 s, stereo, 48 kHz: circa 23 MB per buffer; originale + H + P + R ≈ 92 MB. A 96 kHz il doppio. Più un buffer di registrazione e, durante una nuova analisi, una seconda `Analysis` temporanea.
- Cambio di frequenza del motore (`onSampleRateChange`): job RESAMPLE sul buffer originale, poi nuova analisi.

## 12. Pannello

### 12.1 Controlli

| Controllo | Tipo | Range | Default | CV |
|---|---|---|---|---|
| REC | pulsante con LED | | | REC |
| CLEAR | pulsante | | | no |
| H LEN | manopola | 50..1000 ms | 200 ms | no |
| P LEN | manopola | 100..4000 Hz | 500 Hz | no |
| BIAS | manopola | −1..+1 | 0 | no |
| MARGIN (β) | manopola | 1..4 | 1 | no |
| STRETCH | manopola, log | 1/8x..32x | 1x | sì, 1 V/oct |
| DELTA | manopola | −4..+4 oct | 0 | sì, 1 V/oct |
| LOOP START | manopola | 0..1 | 0 | sì |
| LOOP END | manopola | 0..1 | 1 | sì |
| FREEZE | pulsante latch con LED | | off | FREEZE (poly) |
| REVERSE | pulsante latch con LED | | off | REVERSE (poly) |
| PITCH | manopola | −24..+24 st | 0 | sì, 1 V/oct (poly) |
| LEVEL H | manopola | 0..2 | 1 | sì |
| LEVEL P | manopola | 0..2 | 1 | sì |
| LEVEL R | manopola | 0..2 | 1 | sì |

### 12.2 Ingressi

| Ingresso | Note |
|---|---|
| IN L | audio |
| IN R | audio; collegato = registrazione stereo |
| REC | gate o toggle (menu) |
| RESET | trigger |
| FREEZE | gate, poly (H, P, R) |
| REVERSE | gate, poly (H, P, R); XOR con il pulsante |
| PITCH | 1 V/oct, poly (H, P, R) |
| POS | 0..10 V, poly (H, P, R); collegato = scrub |
| STRETCH | 1 V/oct |
| DELTA | 1 V/oct |
| LOOP START | 0..10 V |
| LOOP END | 0..10 V |
| LEVEL H, LEVEL P, LEVEL R | 0..10 V |

### 12.3 Uscite

| Uscita | Note |
|---|---|
| H L, H R | componente armonica allungata |
| P L, P R | componente percussiva/rumorosa allungata |
| R L, R R | residuo allungato; silenzio con β = 1 |
| MIX L, MIX R | somma pesata |
| POS | 0..10 V, poly 3 canali (H, P, R), posizione nel loop |
| EOC | trigger 1 ms, poly 3 canali, a ogni wrap o fine corsa |

### 12.4 Display

- Forma d'onda dell'originale (min/max per colonna), con H e P sovrapposti in due colori.
- Tre testine colorate, regione di loop evidenziata; una freccia sulla testina indica la direzione.
- Riga di stato: EMPTY, REC + secondi, LOADING, ANALYZING + percentuale, READY; indicatori UNSAVED, TRUNCATED, FILE MISSING; nome del file.

Gruppi del pannello, dall'alto: display; buffer (REC, CLEAR, IN L/R, REC in); analisi (H LEN, P LEN, BIAS, MARGIN); tempo (STRETCH, DELTA, REVERSE, FREEZE, LOOP START/END, RESET, POS); pitch (PITCH); mix (LEVEL H/P/R); uscite. Larghezza: quella richiesta dal layout, senza vincoli e senza expander. Tutti i controlli e i jack restano sul modulo principale; ogni manopola con CV ha il proprio jack accanto.

## 13. Menu contestuale

```
Load audio...
Save buffer as...
Export stems...
Export stretched render...
  └ Include stretched stems  [on/off]
Clear buffer
───
Max length            15 s / 30 s / 45 s / 60 s
REC input             Gate / Toggle
Normalize             Off / On
───
Analysis
  FFT size            2048 / 4096 / 8192
  Mask                Soft / Binary
  Stereo mask         Linked (mid) / Independent
Stretch engine
  PV window           2048 / 4096 / 8192
  PV phase            Standard / Phase locked / Random
  Stereo phase        Linked / Independent
  OLA window          256 / 512 / 1024
  OLA jitter          Off / Low / High
  OLA reverse grains  On / Off
  Pitch quantize      Off / Semitones
Playback
  Loop mode           Independent / Sync to H / One-shot
  One-shot end        Silence / Hold
  R follows           P / H
  Δ in scrub          Ignore / Offset
```

Le opzioni di `Analysis` riavviano l'analisi. Le opzioni di `Stretch engine` vengono applicate dall'audio thread al successivo hop: i buffer di lavoro sono preallocati per la dimensione massima (8192 per PV, 1024 per OLA), quindi il cambio non alloca.

## 14. Casi limite

- REC con buffer READY: la riproduzione continua sul buffer precedente fino alla fine della nuova analisi.
- REC premuto durante LOADING o ANALYZING: l'analisi viene annullata, parte la registrazione.
- LOAD durante RECORDING: ignorato.
- Buffer più corto di N_pv: rifiutato, il display mostra **TOO SHORT**.
- Tutte le uscite senza buffer: 0 V.
- Patch duplicata (modulo clonato): il clone eredita il percorso del file e lo ricarica; una registrazione non salvata non viene clonata.
- Modulo rimosso durante un job: il distruttore imposta la cancellazione e fa join del worker.

## 15. Criteri di accettazione

1. Con S = 1x, Δ = 0, maschere soft, MIX è percettivamente identico all'ingresso; differenza RMS < −30 dB rispetto all'originale ritardato.
2. H + P + R dell'analisi (prima dello stretch) ricostruisce l'originale a meno di errore numerico (< −80 dB).
3. Nessuna allocazione e nessun lock bloccante in `process()` (verifica con strumenti di profiling o allocatore instrumentato in debug).
4. Analisi di 60 s stereo a 48 kHz in < 5 s.
5. Freeze su H produce un suono stazionario senza click periodici.
6. Δ = +2 con S = 1x: H a metà velocità, P a velocità doppia, verificabile dalle uscite POS.
7. Salvataggio e riapertura di una patch con file caricato: stato READY con gli stessi parametri. Con registrazione non salvata: stato EMPTY.
8. File mancante: stato EMPTY con FILE MISSING, nessun crash.
9. Cambio di sample rate del motore durante la riproduzione: nessun crash, nuova analisi, riproduzione ripresa.
10. REVERSE a S = 1x, PITCH = 0, `OLA reverse grains` On: MIX percettivamente equivalente all'originale rovesciato.
11. Inversione di direzione durante la riproduzione: nessun click udibile.
12. PITCH = +12 su un sinusoide a 440 Hz caricato da file: uscita H a 880 Hz (±1 Hz), durata invariata. Su P e R: baricentro spettrale di un rumore risonante moltiplicato per ρ (±5%).
13. PITCH poly con canali diversi (es. H +7, P −12): ogni uscita trasposta del proprio valore, POS invariato.

## 16. Dipendenze

- `dsp::RealFFT` (Rack, pffft).
- `dsp::SampleRateConverter` (Rack, speexdsp).
- dr_wav, dr_flac, dr_mp3 (header singoli, pubblico dominio / MIT-0).
- osdialog (Rack) per i dialoghi file.

## 17. Questioni aperte

- Conservazione delle formanti nel pitch shift di H (inviluppo spettrale via cepstrum), come opzione di menu.
- Disposizione definitiva del pannello, da decidere in fase di layout.
