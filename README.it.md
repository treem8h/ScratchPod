# ScratchPod

![ScratchPod: firmware personalizzato per il Fosi DAP Neo](docs/screenshots/hero.png)

**Firmware personalizzato per il Fosi Audio DAP Neo, con una modalità Scratch
da giradischi, un'interfaccia in stile lettore classico a ghiera cliccabile e
undici giochi originali, in italiano e in inglese.**

ScratchPod è basato su [NeoPod](https://github.com/danielNZ27/NeoPod-Fosi-DAP-Neo-Custom-Firmware)
di danielNZ27, a sua volta un port di [EchoPod](https://github.com/BasilSkyWalk/echopod)
di BasilSkyWalk. Software libero con licenza GNU GPL v3 o successiva.

[English: README.md](README.md)

> [!CAUTION]
> **Lo usi a tuo rischio.** Un firmware personalizzato può lasciare il lettore
> incapace di avviarsi finché non lo si recupera da un computer, e può far
> perdere i dati della scheda. Leggi [Sicurezza, recupero e ritorno
> indietro](#sicurezza-recupero-e-ritorno-indietro) prima di iniziare.
> ScratchPod è un progetto amatoriale indipendente, **non affiliato,
> approvato o supportato da Fosi Audio o Apple**.

| Lingua (prima accensione) | Menu principale | In riproduzione |
| :---: | :---: | :---: |
| ![Scelta della lingua](docs/screenshots/it/language.png) | ![Menu principale](docs/screenshots/it/home.png) | ![In riproduzione](docs/screenshots/it/now-playing.png) |

| Extra | Impostazioni | Scratch |
| :---: | :---: | :---: |
| ![Extra](docs/screenshots/it/extras.png) | ![Impostazioni](docs/screenshots/it/settings.png) | ![Modalità Scratch](docs/screenshots/scratch.gif) |

| Cover Flow | Groove Chain | Vinyl Dash |
| :---: | :---: | :---: |
| ![Cover Flow](docs/screenshots/cover-flow.gif) | ![Groove Chain](docs/screenshots/groove-chain.gif) | ![Vinyl Dash](docs/screenshots/vinyl-dash.gif) |

Altre schermate (in inglese) nel [README in inglese](README.md).

---

## In breve

- **Modalità Scratch.** La ghiera diventa un giradischi: scratchi un campione
  a mano, sopra la musica o da solo. VOL+ è il cut, VOL− il cue, OK accende e
  spegne il motore. Cinque campioni inclusi; puoi aggiungere i tuoi WAV in
  `/.echo/scratch/` e regolare la sensazione in `/.echo/scratch.txt`.
- **Stile lettore classico a ghiera.** Barra del titolo lucida, Now Playing
  con copertina inclinata e riflesso, barra del volume sui tasti del volume,
  avvisi al centro, schermate USB / USB DAC / ricarica, clic della ghiera
  facoltativo.
- **Cover Flow**, **testi** (tag `LYRICS` dei FLAC; le righe con il tempo
  seguono il brano), **voti** ai brani (0–5 stelle), **Music › Search** con
  una ruota di lettere, **Audiobooks** e **Podcasts** che ricordano il punto,
  la classica **lista di preset EQ**, **Volume Limit**, **Gapless** on/off e
  il **blocco della ghiera** perché non si svegli in tasca.
- **Italiano e inglese.** Si cambia quando vuoi in Impostazioni › Language;
  alla prima accensione il lettore lo chiede. Il testo italiano è
  `/.echo/lingua-it.bin` (senza, resta in inglese) e anche i giochi seguono
  la scelta.
- **Ritorno automatico:** mentre la musica suona, un menu lasciato fermo torna
  a In riproduzione dopo 10 s (Impostazioni › Schermo e comandi: No / 5 / 10 /
  30 s).
- **Tasto Power:** tocco = indietro (nel menu principale spegne lo schermo),
  tenuto 1 s = blocco immediato con la musica che continua, tenuto 3 s =
  spegnimento.
- **Impostazioni › Info:** brani, artisti, album, ore di musica e versione.
- **Extra:** sveglie, orologio, timer di stop, cronometro e giochi.
- **11 giochi originali** sulla scheda, più Music Quiz integrato.
- **Batteria:** i due core dormono tra un tick e l'altro, il pannello dorme a
  schermo spento e si aggiorna più lentamente quando è fermo, l'uscita audio
  si spegne dopo 15 s di pausa, lo schermo si attenua prima di spegnersi, e il
  Bluetooth si collega solo quando lo scegli e si spegne da solo se non serve.
- Tutto ciò che fa già NeoPod: FLAC fino a 24 bit/192 kHz, MP3, AAC-LC, Opus
  e WAV, gapless, ReplayGain, cuffie Bluetooth con dispositivi salvati,
  modalità USB Storage e USB DAC.

**Giochi:** Groove Chain (spara-catena con i vinili), Bass Defense, Cable
Snake, Crate Breaker (rompi-mattoni), Crate Drop (casse che cadono), Minigolf
DJ (nove buche), Note Runner (labirinto), Parole in Giro (gioco di parole),
Quiz Italia (600 domande), Solitario (Klondike) e Vinyl Dash (platform
veloce). Codice, livelli e grafica sono originali; la grafica è disegnata da
script in questo repository. I giochi stanno sulla scheda in `/.echo/games/`
e non toccano il firmware; per scriverne uno vedi
[docs/game-sdk.md](docs/game-sdk.md).

---

## Dispositivo supportato

**Solo il Fosi Audio DAP Neo** (USB `071b:3203`, disco interno "DAP Sys").
L'immagine è fatta per lo schermo, i tasti e l'audio del Neo e non va
installata su nessun altro lettore. Per FiiO Echo Mini / Snowsky usa EchoPod.

Serve una microSD (FAT32 o exFAT) per la musica e per la cartella `/.echo`,
che contiene i decoder, il modulo Scratch, i giochi e le impostazioni. **La
cartella `/.echo` deve stare sempre sulla scheda**: senza, il lettore non ha
i decoder.

## Cosa c'è nel pacchetto

```
ScratchPod-1.0/
  DP3_V200.IMG            il firmware
  SHA256SUMS.txt          impronte controllate dal flasher (immagine + file della scheda)
  SHA256SUMS-FULL.txt     impronte di tutti i file del pacchetto
  sd-card/.echo/          tutto ciò che va sulla microSD:
    neo_scan.bin, neo_flac.bin, neo_mp3.bin, neo_aac.bin, neo_opus.bin,
    boot.rgb565           (i sei file che il flasher copia da solo)
    neo_scratch.bin       il modulo Scratch
    lingua-it.bin         la lingua italiana
    scratch/              i cinque campioni
    scratch.txt           regolazioni dello Scratch (facoltativo)
    games/                undici giochi (<id>.bin) e le loro cartelle
  flash-neo.exe           flasher per Windows (grafico, senza Python)
  flash-neo.py            flasher a riga di comando (Windows e macOS)
  flash_neo_gui.py        il sorgente del flasher grafico
  FLASHER-SHA256SUMS.txt
  flasher-exe-source/     i sorgenti esatti da cui è stato compilato flash-neo.exe
  README.md, README.it.md, INSTALL.txt, INSTALL.it.txt, CHANGELOG.md
  LICENSE, NOTICE, THIRD-PARTY-NOTICES.md, CREDITS.md, licenses/
```

`neo_scratch.bin` e i giochi sono legati alla build del firmware: copiali
sempre dallo stesso pacchetto dell'immagine, altrimenti lo Scratch dice
"other build" e i giochi "Game is from another build".

---

## Installazione

Carica prima il lettore, usa un cavo collegato direttamente al computer
(niente hub) e **fai una copia della cartella `/.echo` della scheda**.

Controlla il download (macOS/Linux: `shasum -a 256 -c SHA256SUMS-FULL.txt`;
Windows PowerShell: `Get-FileHash DP3_V200.IMG` e confronta).

### A. Prima installazione, dal firmware originale Fosi

1. Collega il lettore acceso. Copia **tutta** la cartella `sd-card/.echo`
   nella radice della microSD (risulta `<scheda>/.echo/neo_scan.bin`,
   `<scheda>/.echo/games/…` e così via). Sul Mac, poi, `dot_clean -m` sulla
   cartella `.echo` della scheda.
2. Copia `DP3_V200.IMG` nella radice del disco interno del lettore ("DAP Sys").
3. Espelli i due dischi. Il bootloader originale trova l'immagine e la
   installa. Se non succede niente, riavvia il lettore lasciandolo acceso o
   avvia l'aggiornamento di sistema del firmware originale. Se dopo
   l'aggiornamento non si riavvia da solo, premi una volta il forellino di
   reset accanto alla porta USB-C.
4. Nel menu principale ora c'è **Scratch**, ed Extras › Games elenca gli
   undici giochi.

### B. Aggiornamento da NeoPod o da uno ScratchPod precedente (modalità recovery)

**1. Prepara la scheda** (lettore acceso, collegato in USB Storage):

- Copia `sd-card/.echo/neo_scratch.bin`, `sd-card/.echo/lingua-it.bin` e
  tutta la cartella `sd-card/.echo/games` dentro `/.echo/` della scheda (i salvataggi dei
  giochi restano). Copia anche `scratch/` e `scratch.txt` se sulla scheda non
  ci sono ancora.
- Sposta il vecchio `/.echo/neo_scan.bin` fuori dalla scheda (nella copia di
  sicurezza). Al primo avvio il nuovo firmware può rileggere la libreria
  prima che il flasher abbia copiato lo scanner giusto; senza il vecchio file
  aspetta e basta ("Copy Neo support files to the SD card").
- Mac: `dot_clean -m "/Volumes/<SCHEDA>/.echo"`. Espelli i due dischi.

**2. Entra in recovery.** Scollega il cavo e spegni il lettore (tieni premuto
Power). Tieni premuti insieme **VOL+, VOL− e OK** (non Power) e, sempre
tenendoli, collega il cavo. Lasciali dopo 3–5 secondi. Lo schermo resta nero:
è giusto.

**3. Flash.**

- **Windows:** apri `flash-neo.exe`, scegli `DP3_V200.IMG` e segui le tre
  pagine. Controlla il pacchetto, scrive i due slot del firmware, riavvia il
  lettore e copia sulla scheda i sei file di accompagnamento.
- **macOS** (o Windows con Python 3): installa libusb una volta
  (`brew install libusb`), poi dalla cartella del pacchetto:

  ```
  python3 flash-neo.py "$PWD/DP3_V200.IMG" --sd-drive "/Volumes/<SCHEDA>"
  ```

  Non scollegare mai durante "Writing". Deve comparire: `Validated firmware
  and 6 matching SD companion files`, due righe `Writing … 100%`,
  `Verified Slot 1`, `Trying normal reset`.

**4. Se dopo il reset lo schermo resta nero**, il firmware è già scritto:
scollega, premi una volta il forellino di reset, aspetta qualche secondo e
premi Power. Poi ricollega in USB Storage e completa i file della scheda:

```
python3 flash-neo.py "$PWD/DP3_V200.IMG" --sync-only --sd-drive "/Volumes/<SCHEDA>"
```

(oppure **Finish SD companions only** nell'app Windows). Infine confronta
`/.echo/neo_scratch.bin` e `/.echo/games` della scheda con il pacchetto ed
espelli.

Impostazioni, libreria, voti e cuffie Bluetooth salvate restano. Altre
opzioni del flasher: [docs/flash-neopod.md](docs/flash-neopod.md).

### La cartella `/.echo` sulla scheda

```
/.echo/
  neo_scan.bin  neo_flac.bin  neo_mp3.bin  neo_aac.bin  neo_opus.bin
  boot.rgb565          immagine di avvio (tutta nera: niente logo, niente scritte)
  neo_scratch.bin      modulo Scratch
  lingua-it.bin        lingua italiana (facoltativa: senza, solo inglese)
  scratch.txt          regolazioni dello Scratch (facoltativo)
  scratch/*.wav        campioni dello Scratch, in ordine di nome
  games/<id>.bin       un file per gioco
  games/<id>/          dati e salvataggi del gioco
  impostazioni, libreria, copertine, voti, segnalibri…   scritti dal lettore
```

La musica va dove vuoi sulla scheda; gli audiolibri in
`/Audiobooks/<libro>/` e i podcast in `/Podcasts/<programma>/`.

---

## Comandi

| Comando | Nei menu | In Now Playing |
| :--- | :--- | :--- |
| Ghiera | scorre | sceglie un punto del brano (OK ci salta) |
| OK | seleziona; doppio = indietro | tocco = riga dei comandi (voto, testo, …) |
| OK tenuto 1 s | play / pausa | play / pausa |
| VOL+ / VOL− | volume (configurabile) | volume |
| VOL+ e VOL− insieme | apre lo Scratch | apre lo Scratch |
| Power | indietro; nel menu principale spegne lo schermo; tenuto 1 s = blocca; tenuto 3 s = spegne | uguale |

A schermo spento: OK mette in pausa/riprende, doppio OK salta il brano; il
blocco della ghiera (Impostazioni, 40 scatti di default) evita i risvegli in
tasca.

**Scratch:** ghiera = scratch, OK = motore on/off, OK due volte = campione
successivo, OK tenuto + ghiera = volume dello Scratch, VOL+ = cut (tenuto =
muto), VOL− = cue, Power = esci.

La guida completa (in inglese, ereditata da EchoPod) è in
[docs/user-guide.md](docs/user-guide.md) ("Neo extras").

---

## Sicurezza, recupero e ritorno indietro

- **La modalità recovery non si può cancellare.** VOL+ + VOL− + OK mentre
  colleghi il cavo avvia il caricatore USB del chip (maskrom/Rockusb), che sta
  nella ROM. Se il lettore è bloccato: scollega, premi il forellino di reset
  (non Power), poi entra in recovery collegandolo direttamente al computer e
  rifai il flash.
- **Schermo nero dopo il flash:** scollega, reset, aspetta, Power (punto 4).
  Non rifare il flash.
- **Tornare a NeoPod:** scarica il pacchetto NeoPod v1.8.2 dal
  [repository NeoPod](https://github.com/danielNZ27/NeoPod-Fosi-DAP-Neo-Custom-Firmware)
  e flasha il suo `DP3_V182.IMG` allo stesso modo, con il suo
  `sd-card/.echo`. NeoPod ignora i file in più di ScratchPod; potrebbe non
  riconoscere le impostazioni salvate da ScratchPod (tieni la copia di
  `/.echo`).
- **Tornare al firmware originale Fosi:** usa il
  [firmware restore tool](https://github.com/danielNZ27/Fosi-Dap-Neo-firmware-restore-tool)
  di danielNZ27 (Windows), oppure la modalità **Firmware only** del flasher con
  l'immagine originale.
- **Problemi con la scheda:** si può sempre leggere con un lettore di schede;
  i file di `/.echo` si possono copiare a mano. Conserva la copia di `/.echo`.
- Registri per segnalare problemi: il lettore tiene una piccola traccia
  Bluetooth in `/.echo/neo-bt.txt` e scrive una riga in `/.echo/neo-audio.txt`
  quando esci dallo Scratch. Il registro della batteria è spento finché non
  crei un file vuoto `/.echo/battery-log.on`.

Nessuna garanzia: vedi le sezioni 15–16 della [licenza](LICENSE).

---

## Compilare dai sorgenti

Vedi la sezione "Building from source" del [README in inglese](README.md):
macOS, CMake ≥ 3.25, Ninja, Python 3 con Pillow e Arm GNU Toolchain
15.2.Rel1, poi `tools/build-neopod-macos.sh 200`.

---

## Riconoscimenti e licenza

ScratchPod è basato su **NeoPod** di danielNZ27, a sua volta un port di
**EchoPod** di BasilSkyWalk; EchoPod si appoggia alle ricerche hardware di
ReChord e a EchoPod Enhanced di qurolates. Modificato da treem8h, 2026. Codice
e dati di terzi: libmad, libopus, il decoder AAC Helix, il font Inter e
l'elenco di parole paroleitaliane. Elenco completo: [CREDITS.md](CREDITS.md) e
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

Parti del progetto sono state scritte con l'aiuto di strumenti di IA.

Licenza GNU GPL v3.0 o successiva ([LICENSE](LICENSE), [NOTICE](NOTICE)); i
componenti di terzi mantengono le proprie licenze.

Fosi Audio e DAP Neo sono marchi di Fosi Audio. Apple e iPod sono marchi di
Apple Inc. FiiO e Snowsky sono marchi dei rispettivi proprietari. ScratchPod
non è affiliato, approvato o sponsorizzato da nessuno di loro; "stile lettore
classico a ghiera cliccabile" descrive solo l'aspetto.
