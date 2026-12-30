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
  con copertina inclinata e riflesso, barra del volume sui tasti del volume
  (finché è visibile, la ghiera continua a regolarlo), avvisi al centro,
  schermate USB / USB DAC / ricarica.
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
- **Extra:** giochi, timer di stop e cronometro.
- **11 giochi originali** sulla scheda, più Music Quiz integrato.
- **Batteria:** i due core dormono tra un tick e l'altro, il pannello dorme a
  schermo spento e si aggiorna più lentamente quando è fermo, l'uscita audio
  si spegne dopo 15 s di pausa, lo schermo si attenua prima di spegnersi, e il
  Bluetooth si collega solo quando lo scegli e si spegne da solo se non serve.
- Tutto ciò che fa già NeoPod: FLAC fino a 24 bit/192 kHz, MP3, AAC-LC, Opus
  e WAV, gapless, ReplayGain, cuffie Bluetooth con dispositivi salvati,
  modalità USB Storage e USB DAC.

**Novità della 1.1**

- **I Preferiti sono i brani votati:** Musica › Preferiti mostra **Casuale**
  (tutti i brani con almeno una stella, in ordine casuale, dritto a In
  riproduzione; porta Impostazioni › Riproduzione › Casuale su Brani, che
  resta acceso) e una riga per voto da ★★★★★ a ★, ognuna con il numero di
  brani. Una riga di stelle apre i brani con esattamente quel voto, in
  ordine di libreria (titolo dell'album, artista dell'album, poi disco e
  traccia); OK suona l'elenco da quel brano, con Casuale e Ripeti come
  impostati. Vota un brano in In riproduzione (OK, gira fino alle stelle, OK)
  ed è subito nell'elenco; fino a 1.024 brani votati (poi "Preferiti
  pieni"). I vecchi album preferiti (che sul Neo non si potevano aggiungere)
  non ci sono più; un `favorites.bin` già presente resta sulla scheda, e le
  schede nuove non lo ricevono più.
- **Riproduci dopo e Successivi:** tieni premuto OK su un brano in un
  elenco per **Riproduci dopo** / **Aggiungi a Successivi**; Musica ›
  **Successivi** (compare quando c'è qualcosa in coda) mostra la coda, che
  resta anche dopo lo spegnimento.
- **Brani casuali** in fondo a Musica suona tutta la libreria in ordine
  casuale (accende Casuale, come sull'iPod).
- **In riproduzione:** un **doppio OK** veloce mostra la riga dei comandi
  (voto, testo, casuale…) senza mettere in pausa; il tocco singolo continua
  a fare play/pausa e a mostrarli. Girando veloce la ghiera la ricerca fa
  passi di 15 s invece di 5 s.
- **Cronometro:** pulsanti Avvia/Pausa e Giro/Azzera, decimi di secondo, e
  continua a correre mentre usi le altre schermate.
- **Schermo spento:** con Tasti su Volume, tenere premuto VOL+ / VOL− per un
  secondo passa al brano successivo / precedente; il tocco cambia ancora il
  volume.
- **DAC USB:** tieni premuto Power o OK per un secondo per uscire dalla
  modalità DAC (prima si usciva solo scollegando); il computer vede il
  lettore come **ScratchPod**.
- **Piccole cose:** Cerca, EQ personalizzato, Quiz musicale e Cronometro
  contano i tocchi veloci di OK come tocchi (niente più Indietro per
  sbaglio); un tocco di Power subito dopo essere tornati al menu principale
  non spegne più lo schermo; Aggiorna libreria chiede prima; Info conta ciò
  che mostrano gli elenchi di Musica; Impostazioni › Audio › Uscita (sul Neo
  non faceva niente) non c'è più e Tasti dice Volume / Brani / Entrambi; Quiz
  Italia e Parole in Giro compaiono solo con il menu in italiano; senza
  scheda il messaggio dice di inserirne una.
- **Tolti: sveglia e orologio.** Il Neo non ha un orologio che resti dopo lo
  spegnimento, quindi una sveglia impostata poteva non suonare mai. Le
  impostazioni della sveglia salvate restano nel file e vengono ignorate.
- **Tasti delle cuffie Bluetooth:** play/pausa sulle cuffie alterna sempre
  il lettore (un tocco avvia o mette in pausa), avanti/indietro funzionano
  come i tasti del lettore (tranne in Music Quiz, dove sono ignorati) e ogni
  clic del volume sposta 3 dei 50 passi mostrando la barra del volume. Una
  pausa dalle cuffie ferma subito lo stream Bluetooth.
- **Volume con la ghiera:** finché la barra del volume è visibile, la ghiera
  cambia il volume di un passo alla volta.
- **Testi:** Indietro dalla pagina dei testi non blocca più il lettore, e il
  testo salta a ogni nuova riga invece di scorrere.
- **Sessioni lunghe:** le sessioni USB Storage, le nuove scansioni e i
  controlli della musica non consumano più gli otto file aperti che il
  lettore può tenere (dopo qualche sessione i brani potevano non aprirsi).
  Il controllo della musica dopo USB Storage guarda fino a 15 livelli di
  cartelle; la musica aggiunta più in profondità compare dopo
  Impostazioni > Aggiorna libreria.
- A schermo spento Scratch e i giochi non prendono più i tasti; la domanda
  sulla lingua alla prima accensione resta finché non scegli una lingua; il
  clic della ghiera è stato tolto. Registro Bluetooth facoltativo per
  segnalare problemi (vedi Sicurezza). Elenco completo:
  [CHANGELOG.md](CHANGELOG.md).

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
ScratchPod-1.1/
  DP3_V210.IMG            il firmware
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
"Copia i file di supporto Neo sulla scheda" e i giochi "Gioco di un'altra
versione".

---

## Installazione

Carica prima il lettore, usa un cavo collegato direttamente al computer
(niente hub) e **fai una copia della cartella `/.echo` della scheda**.

Controlla il download (macOS/Linux: `shasum -a 256 -c SHA256SUMS-FULL.txt`;
Windows: `certutil -hashfile DP3_V210.IMG SHA256`, oppure `Get-FileHash
DP3_V210.IMG` in PowerShell, e confronta con `SHA256SUMS.txt`).

### A. Prima installazione, dal firmware originale Fosi

1. Collega il lettore acceso. Copia **tutta** la cartella `sd-card/.echo`
   nella radice della microSD (risulta `<scheda>/.echo/neo_scan.bin`,
   `<scheda>/.echo/games/…` e così via). Sul Mac, poi, `dot_clean -m` sulla
   cartella `.echo` della scheda.
2. Copia `DP3_V210.IMG` nella radice del disco interno del lettore ("DAP Sys").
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
  tutta la cartella `sd-card/.echo/games` dentro `/.echo/` della scheda. Copia
  anche `scratch/` e `scratch.txt` se sulla scheda non ci sono ancora.
- **La cartella `games` va unita, mai sostituita:** Sostituisci cancella i
  salvataggi dei giochi (`games/<id>/save.bin`). Esplora file di Windows
  unisce da solo. Sul Mac, nel Terminale dalla cartella del pacchetto,
  `ditto sd-card/.echo/games "/Volumes/<SCHEDA>/.echo/games"`, oppure
  trascina nel Finder tenendo premuto Opzione e scegli **Unisci** (se il
  Finder offre solo Sostituisci, premi Interrompi e usa `ditto`).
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

- **Windows:** apri `flash-neo.exe`, scegli `DP3_V210.IMG` e segui le tre
  pagine. Controlla il pacchetto, scrive i due slot del firmware, riavvia il
  lettore e copia sulla scheda i sei file di accompagnamento.
- **macOS:** installa libusb una volta (`brew install libusb`), poi dalla
  cartella del pacchetto:

  ```
  python3 flash-neo.py "$PWD/DP3_V210.IMG" --sd-drive "/Volumes/<SCHEDA>"
  ```

  Su Windows con Python 3 al posto dell'app (libusb non serve), dalla
  cartella del pacchetto, con la lettera della tua scheda:
  `python flash-neo.py DP3_V210.IMG --sd-drive F:\`

  Non scollegare mai durante "Writing". Deve comparire: `Validated firmware
  and 6 matching SD companion files`, due righe `Writing … 100%`,
  `Verified Slot 1`, `Trying normal reset`.

**4. Se dopo il reset lo schermo resta nero**, il firmware è già scritto:
scollega, premi una volta il forellino di reset, aspetta qualche secondo e
premi Power. Poi ricollega in USB Storage e completa i file della scheda:

```
python3 flash-neo.py "$PWD/DP3_V210.IMG" --sync-only --sd-drive "/Volumes/<SCHEDA>"
```

(Windows: **Finish SD companions only** nell'app, oppure
`python flash-neo.py DP3_V210.IMG --sync-only --sd-drive F:\`). Infine confronta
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
| Ghiera | scorre | sceglie un punto del brano (OK ci salta; girando veloce, passi di 15 s) |
| OK | seleziona; doppio = indietro (in Cerca, EQ personalizzato, Quiz musicale e Cronometro conta ogni tocco) | tocco = play / pausa e mostra la riga dei comandi (voto, testo, …); doppio = mostra i comandi senza pausa |
| OK tenuto 1 s | play / pausa; su un brano in un elenco: Riproduci dopo / Aggiungi a Successivi | play / pausa |
| VOL+ / VOL− | volume (Impostazioni › Schermo e comandi › Tasti) | volume |
| VOL+ e VOL− insieme | apre lo Scratch | apre lo Scratch |
| Power | indietro; nel menu principale spegne lo schermo; tenuto 1 s = blocca; tenuto 3 s = spegne | uguale |

A schermo spento: OK mette in pausa/riprende, doppio OK salta il brano,
VOL+ / VOL− tenuti 1 s passano al brano successivo / precedente (il tocco
cambia il volume); il blocco della ghiera (Impostazioni, 40 scatti di
default) evita i risvegli in tasca.

**Scratch:** ghiera = scratch, OK = motore on/off, OK due volte = campione
successivo, OK tenuto + ghiera = volume dello Scratch, VOL+ = cut (tenuto =
muto), VOL− = cue (tenuto 1 s = esci), Power = esci.

Ogni tasto, menu e impostazione è spiegato nella guida:
[docs/user-guide.it.md](docs/user-guide.it.md) (in inglese:
[docs/user-guide.md](docs/user-guide.md)).

---

## Sicurezza, recupero e ritorno indietro

- **La modalità recovery non si può cancellare.** VOL+ + VOL− + OK mentre
  colleghi il cavo avvia il caricatore USB del chip (maskrom/Rockusb), che sta
  nella ROM. Se il lettore è bloccato: scollega, premi il forellino di reset
  (non Power), poi entra in recovery collegandolo direttamente al computer e
  rifai il flash.
- **Schermo nero dopo il flash:** scollega, reset, aspetta, Power (punto 4).
  Non rifare il flash.
- **Tornare a ScratchPod 1.0:** prima sposta `/.echo/neo_scan.bin` fuori
  dalla scheda. La 1.0 non controlla da quale build viene un `neo_scan.bin`,
  e quello della 1.1 può bloccare una scansione della libreria con la 1.0
  (vale anche se un flash della 1.1 non è riuscito dopo aver copiato i file
  della 1.1). Flasha il `DP3_V200.IMG` della 1.0 con il flasher del
  pacchetto 1.0 come nell'installazione B; copia il `neo_scan.bin` della 1.0
  e gli altri file di accompagnamento (`--sync-only` dopo uno schermo nero).
  Poi copia il `neo_scratch.bin` della 1.0 e unisci la sua cartella `games`,
  così immagine, `neo_scan.bin`, `neo_scratch.bin` e giochi vengono tutti
  dalla 1.0. Impostazioni, libreria, voti e salvataggi dei giochi restano (se
  la 1.1 stava suonando un elenco di stelle, la 1.0 riparte senza
  riprenderlo).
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
- Registri per segnalare problemi: crea un file vuoto `/.echo/bt-log.on` e il
  lettore registra ciò che dice il modulo Bluetooth in `/.echo/bt-log2.txt`
  (16 KB, ricominciato a ogni accensione). Il registro della batteria è spento
  finché non crei un file vuoto `/.echo/battery-log.on`. Senza questi file non
  viene registrato niente.

Nessuna garanzia: vedi le sezioni 15–16 della [licenza](LICENSE).

---

## Compilare dai sorgenti

Vedi la sezione "Building from source" del [README in inglese](README.md):
macOS, CMake ≥ 3.25, Ninja, Python 3 con Pillow e Arm GNU Toolchain
15.2.Rel1, poi `tools/build-neopod-macos.sh 210`.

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
