# Guida di ScratchPod (Fosi DAP Neo)

Questa guida descrive ScratchPod 1.1 sul Fosi Audio DAP Neo: ogni tasto, menu
e funzione come funziona oggi. Installazione, aggiornamento e ritorno indietro
sono nel [README](../README.it.md#installazione). [English: user-guide.md](user-guide.md)

ScratchPod è un progetto amatoriale indipendente, non affiliato a Fosi Audio
né ad Apple. Lo usi a tuo rischio (vedi la sezione sulla sicurezza del README).

## I tasti

Il Neo ha una ghiera con il tasto OK al centro, VOL+ e VOL− sul lato e Power.
Non ci sono tasti Menu o Indietro: Indietro è un tocco su Power (o un doppio
OK veloce nella maggior parte delle schermate).

| Tasto | Cosa fa |
| :--- | :--- |
| Ghiera | Scorre. In riproduzione: sceglie un punto del brano (vedi sotto). |
| OK, tocco | Seleziona. In riproduzione: play/pausa e mostra la riga dei comandi. |
| OK, doppio tocco | Indietro. In riproduzione: mostra la riga dei comandi senza mettere in pausa. In Cerca, EQ personalizzato, Quiz musicale e Cronometro ogni tocco vale come tocco. |
| OK, tenuto 1 s | Play/pausa, da qualsiasi schermata. Su un brano in un elenco: Riproduci dopo / Aggiungi a Successivi. |
| Power, tocco | Indietro. Nel menu principale: spegne lo schermo (un tocco che arriva meno di 0,7 s dopo un Indietro viene ignorato, così non si va oltre). |
| Power, tenuto 1 s | Blocco: schermo spento subito, la musica continua. |
| Power, tenuto 3 s | Spegne. |
| VOL+ / VOL− | Volume, con la barra del volume. Finché la barra è visibile, la ghiera continua a cambiare il volume. Per le altre scelte vedi *Tasti*. |
| VOL+ e VOL− insieme | Apre lo Scratch da qualsiasi schermata. |

Un OK singolo aspetta 0,3 s per vedere se segue un secondo tocco: così
funziona il doppio tocco. Cerca, EQ personalizzato, Quiz musicale e
Cronometro invece agiscono subito a ogni tocco.

### Schermo spento e blocco

A schermo spento (dopo la retroilluminazione o Power tenuto 1 s):

- OK: play/pausa. Doppio OK: brano successivo.
- VOL+ / VOL−, tocco: volume. **Tenuto 1 s: brano successivo / precedente**
  (in audiolibri e podcast: 30 s avanti / 15 s indietro). Questo con *Tasti*
  su *Volume*, l'impostazione di partenza.
- Power: riaccende lo schermo. Con il *Blocco rotella* attivo (40 scatti di
  partenza) gira la ghiera di un giro intero per sbloccare; fino ad allora
  nient'altro funziona, così il lettore non si sveglia in tasca.

## Menu principale

In riproduzione (quando c'è un brano caricato), Musica, Audiolibri, Podcast,
Extra, Impostazioni, Scratch e Cuffie (solo con cuffie Bluetooth salvate e
senza cuffie a filo collegate; mostra lo stato delle cuffie e OK le apre).

## Musica

| Riga | |
| :--- | :--- |
| Cover Flow | Gli album come copertine; gira per sfogliare, OK apre l'album. |
| Artisti, Artisti album, Album, Generi | I soliti elenchi. Un elenco di brani suona dal brano che scegli. |
| Cartelle | Le cartelle della scheda. |
| Brani | Tutti i brani, per titolo. |
| Playlist | File `.m3u` / `.m3u8` ovunque sulla scheda (solo lettura). |
| Preferiti | I brani votati (sotto). |
| Cerca | Ruota di lettere (sotto). |
| Brani casuali | Suona tutta la libreria in ordine casuale e apre In riproduzione. |
| Successivi | I brani messi in coda. Compare solo quando c'è qualcosa in coda. |

**Brani casuali** porta Impostazioni › Riproduzione › Casuale su *Brani*,
come sull'iPod, e resta così anche dopo (rimettilo su No lì, o con il tasto
Casuale in In riproduzione). Se non si può suonare niente, l'impostazione
resta com'era.

### Riproduci dopo e Successivi

Tieni premuto OK per un secondo su un brano in qualsiasi elenco di brani (un
album, Brani, una playlist, un elenco di stelle…). Un menu offre **Riproduci
dopo** (il brano suona subito dopo quello attuale) e **Aggiungi a
Successivi** (va in fondo alla coda). Se non c'è ancora niente di caricato,
tenere premuto OK suona semplicemente l'elenco da quel brano. Fino a 100 brani; la coda resta anche
dopo lo spegnimento (`/.echo/upnext.bin`).

Musica › Successivi mostra il brano in riproduzione, quelli in coda e ciò che
segue nell'elenco attuale. OK su una riga ci salta. Sulle righe che non sono
brani, OK tenuto è play/pausa come ovunque.

### Preferiti e voti

Vota un brano in In riproduzione: OK per mostrare i comandi, gira fino alle
stelle, OK, gira per 0–5 stelle, OK per salvare. Musica › Preferiti mostra:

- **Casuale**: tutti i brani con almeno una stella, in ordine casuale, dritto
  a In riproduzione. Come Brani casuali, accende Casuale (Brani). Senza brani
  votati dice "Valuta i brani da In riproduzione".
- **★★★★★** … **★**: i brani con esattamente quel voto, ogni riga con il suo
  numero di brani. Un elenco è in ordine di libreria: per titolo dell'album,
  poi artista dell'album, poi disco e numero di traccia. OK suona l'elenco da
  quel brano.

I voti stanno in `/.echo/ratings.bin`, legati al percorso del file: se sposti
o rinomini un file perde le stelle. Si possono votare fino a 1.024 brani; poi
In riproduzione dice "Preferiti pieni (1024 brani)" e tiene le stelle di prima
(metti un brano a 0 stelle per liberare il suo posto).

### Cerca

Gira fino a una lettera e premi OK per aggiungerla; *Spazio*, *Cancella* e
*Fine* sono in fondo alla striscia. I tocchi veloci di OK scrivono ogni
lettera (non tornano indietro). *Fine* passa ai risultati (artisti, album,
brani); Power torna indietro.

## In riproduzione

- **Ghiera**: anteprima di un punto del brano (5 s per scatto; 15 s per scatto
  se giri veloce). OK ci salta; Power o 3 s senza toccare annullano.
- **OK, tocco**: play/pausa, e compare la riga dei comandi con ▶‖ scelto.
- **OK, doppio tocco**: compare la riga dei comandi e la musica continua (o
  resta in pausa). Con la riga, un'anteprima o un voto aperti, il doppio tocco
  li chiude.
- **Riga dei comandi** (gira per scegliere, OK per premere; sparisce dopo
  3 s): ◀◀ (precedente; dopo 3 s riparte dall'inizio), ▶‖, ▶▶,
  Casuale/Ripeti (a ogni pressione: No → Casuale → Ripeti tutti → Ripeti uno),
  Voto, Testo.
- **Testo**: il tag `LYRICS` dei FLAC; le righe con il tempo (LRC) seguono il
  brano. Gira per scorrere, OK o Power per tornare.
- **OK tenuto**: play/pausa. **Power**: torna ai menu.
- Mentre la musica suona, un menu lasciato fermo torna a In riproduzione dopo
  10 s (Impostazioni › Schermo e comandi › Ritorno automatico).

## Audiolibri e podcast

Metti i libri in `/Audiobooks/<libro>/` e i programmi in `/Podcasts/<programma>/`
nella radice della scheda (va bene anche un libro in un solo file). Le righe
del menu principale ci sono sempre; senza le cartelle dicono come aggiungerle.
Libri e puntate restano fuori da Musica.

- Audiolibri elenca i libri ("3 capitoli", "Capitolo 2 di 12", "Finito"); OK
  apre il libro con **Riprendi** in cima, poi i capitoli.
- Podcast elenca i programmi, poi le puntate ("23:10 rimanenti", "Ascoltato").
- Ogni libro e puntata ricorda il suo punto (`/.echo/bookmarks.bin`, i 127 più
  recenti), anche se in mezzo ascolti musica o spegni.
- In In riproduzione ◀◀ / ▶▶ saltano 15 s indietro / 30 s avanti (così anche
  i tasti laterali su *Brani*, e tenendoli premuti a schermo spento). I libri
  suonano sempre in ordine. La velocità non si può cambiare.

## Extra

- **Giochi**: undici giochi sulla scheda più il Quiz musicale (servono 5
  brani). Quiz Italia e Parole in Giro sono solo in italiano e compaiono solo
  con la lingua italiana. In un gioco Power mette in pausa, un secondo Power
  esce.
- **Timer di stop**: No, 15–120 min; alla fine il lettore si spegne.
- **Cronometro**: gira per scegliere un pulsante, OK lo preme subito. **Avvia
  / Pausa**; mentre corre, **Giro** mostra l'ultimo giro sotto il tempo; in
  pausa, **Azzera**. Il tempo è in decimi e continua a scorrere mentre usi le
  altre schermate (si perde allo spegnimento).

Non ci sono orologio né sveglia: il Neo non ha un orologio che resti dopo lo
spegnimento.

## Scratch

VOL+ e VOL− insieme (o Menu principale › Scratch). La ghiera è il disco:
scratchi un campione sopra la musica o da solo. OK = motore on/off, OK due
volte = campione successivo, OK tenuto + ghiera = volume dello Scratch, VOL+ =
cut (tenuto = muto), VOL− = cue (tenuto 1 s = esci), Power = esci. I campioni
sono i WAV in `/.echo/scratch/`; `/.echo/scratch.txt` regola la sensazione. Se
il modulo manca o è di un'altra versione, il lettore dice "Copia i file di
supporto Neo sulla scheda".

## Impostazioni

- **Info**: brani, artisti e album (gli stessi numeri degli elenchi di
  Musica), ore di musica, versione.
- **Riproduzione**: Casuale (No / Brani / Album), Ripeti (No / Uno / Tutti),
  Limite volume (gira fino al volume massimo che vuoi, OK), ReplayGain (No /
  Brano / Album, dai tag dei file).
- **Audio**: EQ (la classica lista di preset più una curva Personalizzata,
  con OK per passare da una banda all'altra), Guadagno (Basso / Alto),
  Bluetooth, Senza pause.
- **Schermo e comandi**: Luminosità, Retroilluminazione, Attenua prima,
  **Tasti**, Avvio, Blocco rotella (No / 20 / 40 scatti), Ritorno automatico
  (No / 5 / 10 / 30 s).
  - Tasti *Volume* (di partenza): volume; a schermo spento, tenuti =
    successivo/precedente.
  - *Brani*: brano successivo/precedente (negli audiolibri: salti di 30 s /
    15 s).
  - *Entrambi*: tocco = successivo/precedente, tenuti = volume.
- **Energia e stop**: Timer di stop, Spegnimento (quando è in pausa), Spegni
  Bluetooth (quando non è connesso).
- **Sistema**: Modalità USB (Disco / DAC), Aggiorna libreria (chiede prima:
  Annulla o Aggiorna libreria).
- **Language**: inglese o italiano (`/.echo/lingua-it.bin`). Il lettore lo
  chiede alla prima accensione. Si traducono solo le parole del lettore: i
  nomi di brani, album, artisti e generi restano come sono sulla scheda.

## La libreria

Il lettore crea la libreria da solo: alla prima accensione con una scheda, e
dopo una sessione USB Storage quando la musica è cambiata. Impostazioni ›
Sistema › Aggiorna libreria la ricrea (ferma la musica e su una scheda grande
ci mette un po'). Senza scheda, o con una scheda che il lettore non riesce a
leggere, Musica dice "Inserisci una scheda SD con musica". Non serve nessun
programma sul computer.

Formati: FLAC fino a 24 bit/192 kHz, MP3, AAC-LC (`.m4a`), Opus e WAV. Le
copertine vengono dall'immagine dentro i file o da un'immagine
`cover`/`folder` accanto.

## USB

- **Disco** (di partenza): sul computer compaiono la memoria interna e la
  scheda. Espelli entrambe prima di scollegare, altrimenti il lettore avvisa
  che le ultime modifiche potrebbero perdersi.
- **DAC**: Impostazioni › Sistema › Modalità USB › DAC, poi collega il cavo.
  Sul computer scegli **ScratchPod** come uscita audio (Windows può tenere un
  nome visto prima). Il lettore mostra il formato e il suo volume DAC (VOL+ /
  VOL−). Per tornare al lettore **tieni premuto Power o OK per un secondo e
  lascia**, oppure scollega. 44,1/48 kHz, 16/24 bit. La modalità DAC non è
  ancora confermata su un Neo; se non funziona rimetti la Modalità USB su
  Disco.

## Cuffie Bluetooth

Impostazioni › Audio › Bluetooth: accendi, *Nuovo dispositivo*, poi scegli le
cuffie; quelle salvate si ricollegano dall'elenco o da Menu principale ›
Cuffie. I tasti delle cuffie funzionano: play/pausa, avanti/indietro e volume
(3 passi per clic). Collegare cuffie a filo spegne il Bluetooth.

## Limiti noti

- Niente orologio né sveglia, niente velocità per gli audiolibri, testi solo
  dai tag dei FLAC.
- I voti seguono il percorso del file e arrivano al massimo a 1.024 brani.
- Info non mostra capacità e spazio libero della scheda.
- Il DAC USB non è ancora confermato su un Neo.
