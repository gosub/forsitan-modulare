# Medulla: documento di design

Nome: **Medulla** (latino: midollo, nucleo). Il modulo estrae il nucleo tonale di un suono e lo separa dalla sua scorza rumorosa.

Stato: costruito il 2026-11-13 sul branch `medulla`. Il 2026-11-13 la componente residua (R, MARGIN) e DELTA sono stati tolti: nelle prove R non ha mai prodotto nulla di utile e gli stretch divergenti di H e P non interessano. Al loro posto la modalità **BEAT** (sezione 8). Il manuale è `doc/medulla.md`, il motore `src/medulla/`, le misure `test/medulla_probe` e `test/smoke_medulla`.

## 1. Sommario

Modulo VCV Rack non-realtime nell'analisi e realtime nella riproduzione. Registra (mono/stereo) o carica un file audio fino a 60 s e lo separa in componente armonica (H) e percussiva/rumorosa (P) con HPSS a filtro mediano. Due modalità di riproduzione:

- **FREE**: due testine, una per componente, con time-stretch, direzione e pitch: phase vocoder per H, overlap-add per P. Adatta a qualsiasi materiale.
- **BEAT**: orientata ai loop ritmici. Il buffer viene tagliato a ogni attacco; i colpi escono copiati campione per campione, ciascuno sulla posizione che gli spetta nel nuovo tempo, e lo stretch lo assorbono soltanto le code tra un colpo e l'altro. Per ciascuna componente si sceglie se la sua coda si allunga (H con il phase vocoder, P con l'overlap-add) o suona naturale e viene troncata dal colpo successivo. Un ingresso CLOCK può fissare il tempo.

## 2. Riferimenti

- Fitzgerald, D. (2010). *Harmonic/Percussive Separation Using Median Filtering*. DAFx-10.
- Driedger, J., Müller, M., Ewert, S. (2014). *Improving Time-Scale Modification of Music Signals Using Harmonic-Percussive Separation*. IEEE Signal Processing Letters 21(1).
- Driedger, J., Müller, M. (2016). *A Review of Time-Scale Modification of Music Signals*. Applied Sciences 6(2).
- Laroche, J., Dolson, M. (1999). *Improved Phase Vocoder Time-Scale Modification of Audio*. IEEE TSAP 7(3). (identity phase locking)
- Laroche, J., Dolson, M. (1999). *New Phase-Vocoder Techniques for Real-Time Pitch Shifting, Chorusing, Harmonizing, and Other Exotic Audio Modifications*. JAES 47(11). (pitch shift per spostamento dei picchi)
- Nasca, P. *Paul's Extreme Sound Stretch*. (randomizzazione delle fasi)
- Bello, J. P. et al. (2005). *A Tutorial on Onset Detection in Music Signals*. IEEE TSAP 13(5). (spectral flux, soglia adattiva)

Ispirazioni: iZotope RX Deconstruct (gain per componente), Bitwig Transient Split (bias di analisi), FluCoMa HPSS, Tonecarver Blur e PaulXStretch (buffer con testina e freeze). Per BEAT: la dimostrazione "Stretching a drum loop, not its hits" (teropa, novembre 2026): colpi a ×1, code allungate, parte rumorosa delle code in overlap-add e parte tonale in phase vocoder, ogni colpo sulla griglia scalata.

## 3. Flusso

```
IN L/R ──REC──┐
FILE ──LOAD───┴─> buffer originale ──(worker)── HPSS ──> H, P (durata originale)
                                         └──── ATTACCHI ──> colpi, bpm sorgente
                                                              │
   STRETCH, CLOCK, REVERSE, FREEZE, POS, LOOP, MODE ──> testine / cursore BEAT
                                                              │
                        PITCH, CODE ──> PV(H)  OLA(P)  copia dei colpi ──> uscite + MIX
```

La separazione e gli attacchi non dipendono da stretch, direzione e pitch: si calcolano una volta per buffer e per set di parametri di analisi. Stretch, direzione e pitch sono realtime e modulabili via CV.

## 4. Stati

| Stato | Descrizione | Uscite audio |
|---|---|---|
| EMPTY | nessun buffer | silenzio |
| RECORDING | scrittura del buffer in corso | ultimo buffer analizzato, se esiste, altrimenti silenzio |
| LOADING | lettura file nel worker | come sopra |
| ANALYZING | HPSS e attacchi nel worker | come sopra |
| READY | buffer, componenti e colpi disponibili | riproduzione |

Transizioni:
- REC start: EMPTY/READY → RECORDING.
- REC stop o raggiungimento della durata massima: RECORDING → ANALYZING.
- LOAD: qualsiasi stato tranne RECORDING → LOADING → ANALYZING. Un LOAD durante RECORDING viene ignorato.
- Modifica di un parametro di analisi in READY: debounce 500 ms, poi ANALYZING. Un'analisi in corso viene annullata e riavviata. Se cambiano solo SENS o HIT si ricalcolano solo gli attacchi (pochi ms).
- Fine analisi: swap atomico dei buffer → READY. Le testine mantengono la posizione relativa (frazione del loop).
- CLEAR: → EMPTY.

## 5. Architettura

### 5.1 Thread

- **Audio thread** (`process()`): registrazione, testine, PV, OLA, copia dei colpi, mix. Nessuna allocazione, nessun lock bloccante, nessun I/O.
- **Worker thread** (uno per istanza, avviato nel costruttore, fermato nel distruttore): job `LOAD`, `ANALYZE`, `ONSETS`, `SAVE`, `EXPORT_STEMS`, `EXPORT_RENDER`, `RESAMPLE`. Ogni job controlla un flag atomico di cancellazione.
- **Pubblicazione dei risultati**: il worker costruisce una struttura immutabile `Analysis { original, H, P, colpi, bpm, channels, length, sampleRate }` e la pubblica con un puntatore atomico. L'audio thread la legge all'inizio di ogni blocco. La struttura precedente non viene liberata dall'audio thread: torna al worker tramite slot atomici; il worker è l'unico thread che libera memoria.
- **Buffer di registrazione**: allocato dal worker su richiesta alla durata massima corrente; lo stato RECORDING si attiva solo a buffer pronto.

### 5.2 Formato interno

- Campioni `float`, in volt (±5 V nominali). Il file caricato è scalato da ±1.0 a ±5 V; il salvataggio fa l'inverso.
- Mono o stereo. Il numero di canali è fissato all'inizio della registrazione (IN R collegato = stereo) o dal file (canali oltre il secondo ignorati).
- Frequenza di campionamento: quella del motore Rack. I file con frequenza diversa vengono convertiti al caricamento (speex, tramite `dsp::SampleRateConverter`).

## 6. Analisi

### 6.1 HPSS

Per ogni canale (o sul mid, vedi 6.4):

1. STFT: finestra Hann, dimensione N_a (menu, default 4096), hop N_a/4.
2. Spettrogramma di ampiezza |X|.
3. **Stima armonica** H̃: filtro mediano lungo il tempo, lunghezza `H LEN` convertita in frame (`round(ms·sr/1000/hop)`, forzata dispari, minimo 3).
4. **Stima percussiva** P̃: filtro mediano lungo la frequenza, lunghezza `P LEN` convertita in bin (`round(Hz·N_a/sr)`, forzata dispari, minimo 3).
5. **Bias**: P̃ ← P̃ · 4^BIAS. BIAS > 0 sposta la classificazione verso P, BIAS < 0 verso H. Su un tono pieno l'effetto è lieve (misurato: P cresce di pochi punti percentuali a BIAS +1).
6. **Maschera** soft: `M_H = H̃² / (H̃² + P̃²)`.
7. H = ISTFT di `M_H · X` (overlap-add con divisione per la somma dei quadrati della finestra, campione per campione); **P = originale − H** nel tempo.

Proprietà: H + P = originale per costruzione (misurato −193 dB).

### 6.2 Costi

60 s stereo a 48 kHz, N_a = 4096: circa 2800 frame per canale. Il filtro mediano domina; finestra mobile ordinata (si sostituisce il valore uscente con l'entrante e lo si sposta al suo posto). Misurato: 0.8 s ai default, 2.3 s con le mediane più lunghe. Obiettivo: < 5 s.

### 6.3 Progresso e parametri senza CV

Il worker aggiorna un `std::atomic<float> progress` (0..1) letto dal display. H LEN, P LEN, BIAS, SENS, HIT e le opzioni di analisi del menu non hanno ingressi CV: ogni modifica richiede un'analisi offline.

### 6.4 Stereo

Menu `Stereo mask`:
- **Linked (mid)** (default): H̃ e P̃ calcolati su |X_L + X_R|/2; la stessa maschera applicata a L e R. Evita ondeggiamenti dell'immagine stereo.
- **Independent**: maschera per canale.

### 6.5 Attacchi (per BEAT)

Calcolati dopo l'HPSS, sul mid dell'originale e sulla componente P.

1. **Funzione di novità**: STFT Hann 1024, hop 128 (2.7 ms a 48 kHz). Spectral flux su ampiezze compresse, `Σ_k max(0, log(1 + 100|X_t|) − log(1 + 100|X_{t−1}|))`, normalizzata al suo massimo.
2. **Soglia adattiva**: mediana mobile della novità su ±50 ms più un offset δ. SENS (0..1, default 0.5) mappa δ da 0.30 (pochi colpi, solo i netti) a 0.02 (anche le ghost note).
3. **Picchi**: massimi locali sopra la soglia, distanza minima 30 ms (a parità, vince il più alto).
4. **Posizione al campione**: dentro ±1 hop dal picco, il punto in cui l'inviluppo dell'originale (valore assoluto, smussato 0.5 ms) sale più ripido; l'attacco viene anticipato di 1 ms (pre-roll) perché il colpo copiato contenga tutto il fronte.
5. **Durata del colpo**: dall'attacco finché l'inviluppo di P (smussato 5 ms) non scende 12 dB sotto il proprio picco locale; almeno 10 ms, al massimo HIT (10..200 ms, default 60 ms), mai oltre l'attacco successivo meno 2 ms.
6. **Bpm sorgente**: dall'autocorrelazione della funzione di novità sull'intero buffer, picco tra 60 e 180 bpm, raffinato per interpolazione parabolica. Ne segue il numero di battute del buffer, `beats = round(durata · bpm / 60)`, arrotondato alla potenza di 2 più vicina se ci si trova entro il 10%. Il display lo mostra.

Costo: una STFT piccola e qualche scansione lineare, pochi ms per un minuto.

## 7. Riproduzione FREE

### 7.1 Testine

Due testine, `pos_H` e `pos_P` (in campioni, `double`). A ogni campione di uscita la testina avanza di `d_k/α`, dove α è il fattore di stretch (α > 1 = più lento) e d_k ∈ {+1, −1} la direzione (7.8).

### 7.2 Stretch

- `S` = STRETCH (manopola + CV) in ottave: `log2(S) = knob + V_stretch` (1 V = raddoppio della durata). Clamp in [1/16, 64].
- Con CLOCK collegato S viene dal clock (9).

### 7.3 Loop

- LOOP START e LOOP END: frazione 0..1 della durata del buffer, con CV (0..10 V → 0..1, sommato alla manopola). Se START > END, vengono scambiati. Lunghezza minima del loop: una finestra PV alla dimensione massima (8192 campioni).
- Menu `Loop mode`:
  - **Independent** (default): ogni testina cicla per conto proprio.
  - **Sync to H**: al wrap di H, P viene riportata al punto di partenza della sua direzione (conta quando le due testine hanno direzione o freeze diversi).
  - **One-shot**: ogni testina si ferma alla fine. Comportamento a fine corsa da menu `One-shot end`: **Silence** (default) o **Hold** (freeze sull'ultimo frame). Una testina ferma riparte se la sua direzione si gira.
- RESET (trigger): tutte le testine al punto di partenza della propria direzione.

### 7.4 Freeze

Ingresso FREEZE polifonico: canale 1 → H, canale 2 → P; con un cavo mono il gate vale per entrambe. Più il pulsante FREEZE (latch, in OR con il gate). In freeze la testina non avanza; il motore continua a sintetizzare dalla stessa posizione.

### 7.5 Scrub (POS)

Se l'ingresso POS è collegato, le testine non avanzano liberamente: la posizione è `LOOP START + V/10 · (LOOP END − LOOP START)`. Polifonico: canali 1, 2 → H, P; mono → entrambe. Lo stretch effettivo è la velocità di variazione di POS, la direzione il suo verso; REVERSE in scrub non ha effetto.

### 7.6 Phase vocoder (H)

Streaming, a velocità variabile, robusto a freeze e scrub.

- Finestra Hann N_pv (menu, default 4096), hop di sintesi Hs = N_pv/4.
- A ogni hop di sintesi, con testina in posizione p:
  1. analisi di due frame alla sorgente: in p − Hs e in p;
  2. frequenza istantanea per bin dalla differenza di fase tra i due frame (con correzione di unwrapping rispetto alla frequenza del bin);
  3. fase di uscita: `φ_out += ω · Hs`;
  4. ampiezza: quella del frame in p;
  5. pitch shift nel dominio spettrale, se ρ ≠ 1 (7.9);
  6. IFFT, finestra di sintesi, overlap-add con normalizzazione.
- Perché il frame dietro p e non davanti: a 1x la testina avanza proprio di Hs, quindi l'avanzamento di fase applicato è quello che l'ingresso ha fatto tra i due frame e la fase di uscita coincide con quella d'ingresso, anche per il rumore. Con il frame in p + Hs ogni hop applica l'avanzamento dell'hop successivo: sui toni stazionari non cambia nulla, ma il contenuto non stazionario di H si rimescola (misurato: MIX − ingresso a −20 dB invece di −65 dB).
- Menu `PV phase`: **Standard** (propagazione per bin), **Phase locked** (default, identity phase locking di Laroche-Dolson: i bin nella regione di un picco mantengono la relazione di fase originale con il picco), **Random** (fasi casuali a ogni frame, PaulStretch; indicato per α > 8 con N_pv = 8192).
- Menu `Stereo phase`: **Linked** (default; propagazione sul mid, ogni canale conserva il proprio scarto di fase dal mid) o **Independent**.
- FFT: pffft (la libreria dietro `dsp::RealFFT`).

### 7.7 Overlap-add (P)

- Finestra Hann N_ola (menu, default 512), hop di sintesi N_ola/2.
- A ogni hop: lettura del segmento di sorgente centrato in p (con jitter), di lunghezza `N_ola · ρ` e ricampionato a N_ola campioni (Catmull-Rom; con ρ = 1 è una copia), finestra, overlap-add. Il ricampionamento del grano realizza il pitch shift.
- Menu `OLA jitter`: **Off**, **Low** (±N_ola/4, default), **High** (±N_ola).
- Nota: a α > 2 l'OLA ripete i transienti (flam) e rende granulari le code rumorose. È atteso, ed è ciò che BEAT evita.
- Nota: i grani si incontrano con fasi arbitrarie, quindi un sinusoide puro in P non esce alla frequenza trasposta (a ρ = 2, 440 Hz escono a circa 815 Hz). Su rumore e transienti lo spettro si sposta del fattore ρ (verificato sul baricentro spettrale).

### 7.8 Allineamento, direzione

- Ogni frame (PV) o grano (OLA) è centrato sulla testina e scritto a partire dal campione di uscita corrente: latenza N_pv/2 e N_ola/2. P viene ritardata di `(N_pv − N_ola)/2` così che a 1x MIX ≈ originale ritardato di N_pv/2.
- REVERSE: pulsante latch e ingresso polifonico (canali 1, 2 → H, P), in XOR. Il cambio di direzione è immediato, senza reset di fase o di overlap-add. In reverse le ampiezze di H seguono la testina all'indietro (attacchi lenti, chiusure secche); per P, menu `OLA reverse grains`: **On** (default, nastro rovesciato) o **Off** (sequenza all'indietro, grani in avanti).

### 7.9 Pitch shift

- Manopola PITCH: −24..+24 semitoni. Ingresso PITCH polifonico, 1 V/oct (canali 1, 2 → H, P). `ρ_k = 2^(PITCH/12 + V_k)`, clamp in [1/4, 4]. Menu `Pitch quantize`: **Off** / **Semitones**.
- H: con Phase locked, spostamento dei picchi (ogni regione di picco traslata in blocco a `round(ρ · k_picco)`, fase avanzata a ρ volte la frequenza del picco); con Standard e Random, scalatura dei bin.
- P: ricampionamento del grano.
- Nessuna conservazione delle formanti.

### 7.10 Costi

PV stereo linked: 3 FFT + 2 IFFT per hop. Misurato: 0.8% di un core a 48 kHz (linked), 1.3% (independent).

## 8. Riproduzione BEAT

Interruttore MODE sul pannello: **FREE** / **BEAT**. Con i colpi non ancora calcolati, o un buffer senza attacchi, BEAT si comporta come FREE.

### 8.1 La mappa del tempo

Il loop [s, e) viene diviso in segmenti dai colpi che contiene: i confini sono s, ogni attacco o_i in (s, e), ed e. Un segmento che comincia con un attacco ha un **colpo** (lunghezza h_i, 6.5) seguito dalla **coda**; il primo segmento, se s non è un attacco, è tutto coda.

Con lunghezza di sorgente `L_i` e fattore α, il segmento dura in uscita `L_i · α`: ogni attacco cade esattamente su `s + (o_i − s) · α`, cioè sulla griglia scalata, e il groove si conserva. Dentro il segmento:

- **colpo**: i primi `min(h_i, L_i·α − 2 ms)` campioni di uscita sono il colpo copiato campione per campione (`sorgente = o_i + u`, con u il campione di uscita dall'inizio del segmento);
- **coda**: il resto. La coda di sorgente `[o_i + h_i, o_i + L_i)` riempie l'uscita rimanente con il fattore locale `d_i = (L_i·α − h_i) / (L_i − h_i)`.

Se α è così piccolo che il segmento in uscita è più corto del colpo, il colpo viene troncato con una dissolvenza di 2 ms: la velocità richiesta vince sull'integrità del colpo.

### 8.2 Il cursore

Lo stato di riproduzione è un cursore (segmento i, campione u). A ogni campione u += 1; quando u raggiunge `L_i·α` (ricalcolato a ogni campione, quindi STRETCH e CLOCK sono modulabili) si passa al segmento successivo. La posizione di sorgente corrente `p(i, u)` è data dalla mappa. Il loop si chiude come in FREE (`Loop mode`: Independent e Sync to H coincidono, One-shot si ferma all'ultimo segmento).

### 8.3 Le code: Stretch o Natural

Interruttore CODE a tre posizioni: **H**, **H+P** (default), **P**: quali componenti hanno la coda allungata. Le altre suonano **naturali**.

- **Stretch**: la componente segue la mappa; H nel phase vocoder alla posizione `p(i, u)`, P nell'overlap-add alla stessa posizione. È lo stretch "colpi intatti, code allungate".
- **Natural**: la componente viene copiata a 1x da `o_i + u`: la coda dura quanto nell'originale. Rallentando, dopo la coda c'è silenzio fino al colpo successivo, come un batterista che suona più lento; accelerando, la coda viene troncata dal colpo successivo. In entrambi i casi la copia si ferma con una dissolvenza di 5 ms prima di `o_{i+1}`, perché non si risenta l'inizio del colpo successivo.

Esempio: CODE su H con un loop di batteria rallentato: il ronzio dei tom e del kick si allunga, hi-hat e rullante restano secchi.

### 8.4 Cuciture e latenza

- Durante il colpo l'uscita è la copia di H e P (`level_H · H + level_P · P`, che a livelli unitari è l'originale). PV e OLA continuano a sintetizzare per tutto il tempo, anche durante il colpo, così che entrando nella coda le fasi e l'overlap-add sono già a regime.
- Il passaggio colpo → coda è un crossfade di 3 ms che finisce a `h_i`; quello coda → colpo successivo uno di 2 ms che finisce all'attacco (che ha già 1 ms di pre-roll). Poiché H + P = originale e PV e OLA a regime riproducono la posizione corrente, la cucitura non si sente.
- **Latenza zero**: la mappa è nota in anticipo, quindi il PV viene alimentato con la posizione che la mappa darà fra N_pv/2 campioni e l'OLA con quella fra N_ola/2. Le loro uscite cadono allora sul campione giusto, e colpi copiati e code sono allineati senza ritardare nulla. Se STRETCH o CLOCK cambiano, la previsione sbaglia di poco per mezzo frame: è un errore di posizione, non un click.

### 8.5 Gli altri controlli in BEAT

- **REVERSE**: i segmenti vengono suonati in ordine inverso, ogni segmento in avanti (colpo, poi coda). È un reverse del ritmo, non del suono. Con un cavo polifonico vale il canale 1.
- **FREEZE**: il cursore si ferma. Dentro una coda allungata, PV e OLA tengono quel punto; dentro un colpo o una coda naturale l'uscita passa in 5 ms a PV e OLA sulla posizione corrente, e al rilascio torna alla copia. Con un cavo polifonico vale il canale 1.
- **POS**: scrub attraverso la mappa: la tensione dà una frazione del loop in uscita, da cui segmento e u. Con un cavo polifonico vale il canale 1.
- **PITCH**: solo sulle code allungate (H nel PV, P nell'OLA). I colpi e le code naturali restano come sono.
- **RESET**: cursore al primo segmento (all'ultimo in reverse).
- **EOC**: a ogni giro del loop, sui due canali.
- **POS out**: la frazione del loop in uscita, sui due canali.

### 8.6 L'uscita HIT

Un trigger di 1 ms a ogni colpo suonato: in BEAT all'inizio di ogni segmento che comincia con un attacco; in FREE quando la testina H passa su un attacco. Utile per far suonare altro sui colpi del loop.

## 9. CLOCK

Ingresso CLOCK, valido in entrambe le modalità. Menu `Clock` per gli impulsi per battuta: **1** (default), **2**, **4**, **24**.

- Il periodo T è la media degli ultimi 4 intervalli tra fronti di salita. Senza fronti per più di 2 s il clock si considera fermo e lo stretch torna alla manopola.
- Con il clock attivo, `α = beats_loop · T_battuta / durata_loop · 2^round(STRETCH + V_stretch)`, dove `beats_loop` è il numero di battute del loop dal bpm sorgente (6.5), oppure dal menu `Loop beats`: **Auto** (default), 1, 2, 4, 8, 16, 32. La manopola STRETCH diventa un moltiplicatore a passi di ×2: a metà, il loop dura esattamente le sue battute al tempo del clock.
- Aggancio di fase: il modulo conta le battute del clock da RESET; a ogni giro di loop atteso (ogni `beats_loop · moltiplicatore` battute) il cursore, se non è già entro 5 ms dall'inizio del loop, viene riportato lì. Tra un giro e l'altro scorre libero sul periodo misurato.

## 10. Mix e uscite

- LEVEL H, LEVEL P: 0..2 (0..+6 dB), default 1. CV 0..10 V sommato (10 V = +1).
- MIX L/R = Σ level_k · componente_k. In BEAT i colpi copiati sono anch'essi pesati per componente.
- Le uscite H e P portano ciascuna la propria componente intera (colpo e coda) a livello unitario.
- Con buffer mono, le uscite R (destre) replicano le sinistre.

## 11. Registrazione

- Pulsante REC (toggle) e ingresso REC. Menu `REC input`: **Gate** (default: registra finché il gate è alto) o **Toggle**.
- La registrazione parte sempre dall'inizio del buffer e si ferma da sola alla durata massima.
- Canali: stereo se IN R è collegato all'avvio, altrimenti mono.
- A fine registrazione: buffer marcato **unsaved**, analisi automatica.
- Menu `Normalize`: **Off** (default) / **On**: picco a ±5 V dopo registrazione o caricamento.

## 12. File e persistenza

### 12.1 Regola

L'audio non viene mai salvato con la patch. La patch conserva solo il percorso del file associato al buffer.

- Buffer da file: percorso salvato, ricaricato all'apertura della patch.
- Registrazione non salvata: persa alla chiusura; il display mostra **UNSAVED**.
- `Save buffer as...`: il file salvato diventa il percorso associato.

### 12.2 Caricamento

- Drag&drop sul modulo e menu `Load audio...`. Formati: WAV, FLAC, MP3 (dr_wav, dr_flac, dr_mp3 in `src/medulla/dr/`).
- File più lungo della durata massima: troncato, display **TRUNCATED** per qualche secondo.
- File mancante all'apertura della patch: EMPTY, **FILE MISSING** e il nome; il percorso resta fino a CLEAR o a un nuovo caricamento.

### 12.3 Salvataggio ed export

- `Save buffer as...`: originale, WAV 32 bit float.
- `Export stems...`: H e P non allungati, `<nome>_H.wav` e `<nome>_P.wav`.
- `Export stretched render...`: render offline di un giro del loop ai valori delle manopole (senza CV, senza freeze, nella modalità corrente), `<nome>_render.wav`, più gli stem allungati con `Include stretched stems`. Con CLOCK collegato usa lo stretch che il clock dava al momento della richiesta.

### 12.4 JSON della patch

```json
{
  "filePath": "/percorso/file.wav",
  "maxLength": 60,
  "recInputMode": "gate",
  "normalize": false,
  "fftSizeAnalysis": 4096,
  "stereoMask": "linked",
  "pvSize": 4096,
  "pvPhase": "locked",
  "stereoPhase": "linked",
  "olaSize": 512,
  "olaJitter": "low",
  "olaReverseGrains": true,
  "pitchQuantize": false,
  "loopMode": "independent",
  "oneShotEnd": "silence",
  "clockPpqn": 1,
  "loopBeats": 0,
  "freezeLatch": false,
  "reverseLatch": false,
  "renderStems": false
}
```

`loopBeats` 0 = Auto. MODE e CODE sono parametri a pannello, salvati da Rack.

## 13. Memoria e limiti

- Menu `Max length`: 15, 30, 45, 60 s (default 60), per la prossima registrazione o caricamento.
- A 60 s, stereo, 48 kHz: circa 23 MB per buffer; originale + H + P ≈ 69 MB, più un buffer di registrazione e, durante una nuova analisi, una seconda `Analysis`. La lista dei colpi è trascurabile (un minuto a 16 colpi al secondo: meno di mille).
- Cambio di frequenza del motore: RESAMPLE dell'originale, poi nuova analisi.

## 14. Pannello

30HP, griglia a 11 colonne con passo 13.5 mm.

| Riga | Contenuto |
|---|---|
| display | forma d'onda, H e P sovrapposti, marker dei colpi, loop, testine; in BEAT la mappa sorgente → uscita come linee; stato, bpm sorgente e battute, nome del file |
| 1 | IN L, IN R, REC (pulsante) e REC (jack), CLEAR · MODE (free / beat) · H LEN, P LEN, BIAS · SENS, HIT |
| 2 | STRETCH, START, END, FREEZE, REV, PITCH · CODE (h / h+p / p) · CLOCK · LEVEL H, LEVEL P |
| 3 | i CV sotto le manopole, i gate sotto FREEZE e REV, RESET e POS sotto CODE |
| uscite | H L/R · P L/R · MIX L/R · POS, EOC, HIT |

| Controllo | Tipo | Range | Default | CV |
|---|---|---|---|---|
| REC | pulsante con LED | | | REC |
| CLEAR | pulsante | | | no |
| MODE | interruttore 2 posizioni | Free / Beat | Free | no |
| H LEN | manopola | 50..1000 ms | 200 ms | no |
| P LEN | manopola | 100..4000 Hz | 500 Hz | no |
| BIAS | manopola | −1..+1 | 0 | no |
| SENS | manopola | 0..1 | 0.5 | no |
| HIT | manopola | 10..200 ms | 60 ms | no |
| STRETCH | manopola, log | 1/8x..32x | 1x | sì, 1 V/oct |
| LOOP START | manopola | 0..1 | 0 | sì |
| LOOP END | manopola | 0..1 | 1 | sì |
| FREEZE | pulsante latch con LED | | off | FREEZE (poly) |
| REVERSE | pulsante latch con LED | | off | REVERSE (poly) |
| PITCH | manopola | −24..+24 st | 0 | sì, 1 V/oct (poly) |
| CODE | interruttore 3 posizioni | H / H+P / P | H+P | no |
| LEVEL H, LEVEL P | manopola | 0..2 | 1 | sì |

Ingressi: IN L, IN R, REC, RESET, FREEZE, REVERSE, PITCH, POS, STRETCH, LOOP START, LOOP END, CLOCK, LEVEL H, LEVEL P. Uscite: H L/R, P L/R, MIX L/R, POS (2 canali), EOC (2 canali), HIT.

## 15. Menu contestuale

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
Clock
  Pulses per beat     1 / 2 / 4 / 24
  Loop beats          Auto / 1 / 2 / 4 / 8 / 16 / 32
```

## 16. Casi limite

- REC con buffer READY: la riproduzione continua sul buffer precedente fino alla fine della nuova analisi.
- REC durante LOADING o ANALYZING: l'analisi viene annullata, parte la registrazione.
- LOAD durante RECORDING: ignorato.
- Buffer più corto di 8192 campioni: rifiutato, **TOO SHORT**.
- BEAT su un buffer senza attacchi (un drone): un solo segmento tutto coda, cioè FREE.
- BEAT con il loop che taglia un colpo a metà: il primo segmento è tutto coda; il colpo tagliato si sente come coda allungata.
- Modulo rimosso durante un job: il distruttore imposta la cancellazione e fa join del worker.

## 17. Criteri di accettazione

1. FREE, S = 1x, pitch 0: MIX − originale ritardato < −30 dB (misurato −64..−72 dB).
2. H + P = originale (< −80 dB).
3. Nessuna allocazione e nessun lock bloccante in `process()`.
4. Analisi di 60 s stereo a 48 kHz in < 5 s.
5. Freeze su H senza click periodici.
6. REVERSE a 1x con `OLA reverse grains` On: inviluppo dell'originale rovesciato.
7. Inversione di direzione senza click.
8. PITCH +12 su un sinusoide a 440 Hz: H a 880 Hz (±1 Hz), durata invariata; su P il baricentro spettrale di un rumore risonante moltiplicato per ρ (±5%).
9. Salvataggio e riapertura: READY con gli stessi parametri; registrazione non salvata: EMPTY; file mancante: EMPTY con FILE MISSING.
10. Cambio di sample rate durante la riproduzione: nuova analisi, nessun crash.
11. **Attacchi**: su un loop sintetico di colpi noti (con code tonali e rumorose), ogni attacco trovato entro 2 ms da quello vero, nessun falso positivo a SENS default; bpm sorgente entro l'1%.
12. **BEAT, griglia**: a α = 0.75, 1.5 e 2, ogni colpo in uscita cade entro 1 campione da `s + (o_i − s)·α`.
13. **BEAT, colpi intatti**: dentro ogni colpo l'uscita coincide con l'originale ritardato a zero (errore < −60 dB sul tratto del colpo, escluse le dissolvenze).
14. **BEAT, a 1x**: MIX coincide con l'originale (< −40 dB), senza latenza.
15. **BEAT, Natural**: con CODE su H e α = 2, P dopo la sua coda naturale è silenzio fino al colpo successivo.
16. **BEAT, cuciture**: nessun click alle giunzioni colpo/coda su un loop di prova (salto della derivata seconda entro 2x quello del materiale).
17. **CLOCK**: con un clock a 120 bpm e un loop di 4 battute a 100 bpm, il loop dura 2.000 s (±1 ms) e si riaggancia a ogni giro.

## 18. Questioni aperte

- Conservazione delle formanti nel pitch shift di H.
- In BEAT, pitch anche sui colpi (ricampionandoli), come opzione.
