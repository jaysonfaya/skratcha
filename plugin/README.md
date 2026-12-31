# SKRATCHA 3.3.0 – zwei Scratch-Plattenspieler für die MPC

Von **JJ DA PLUG**. Instrument-Plugin für die MPC Live III / XL (arm64) und die MPC Live / Live II / One (arm32), gebaut mit dem offiziellen MPC Plugin SDK.

SKRATCHA hat zwei Decks mit je acht Sample-Slots und einen Battle-Crossfader. Gescratcht wird mit dem Touch Strip. Dazu gibt es drei Plattenspieler-Stile und einen Scratch-Lehrer.

## Installation
1. Die Ordner `JJ DA PLUG - VST - SKRATCHA` und `JJ DA PLUG - VST - SKRATCHA FEED` in den Ordner `VST2 Plugins` auf einem Laufwerk kopieren (USB, SD oder SSD). FEED brauchst du nur für LIVE / REC.
2. Voraussetzungen an der MPC:
   - MPC OS 3.10.1 oder neuer.
   - Preferences → Enhancements (Beta) → **Enable Enhancements** und **External Plugin Support** einschalten.
3. Einen Plugin-Track anlegen und SKRATCHA (JJ DA PLUG) wählen.
4. Entweder mit dem Finger direkt auf der **Platte am Bildschirm** scratchen, oder die Taste **TOUCH STRIP** halten und **PITCH BEND** antippen.

**Zurück:** Die Ordner wieder löschen. Am System wird nichts verändert.

## Bedienung
### Die Pads = der Bildschirm (4 × 4)
| | Spalte 1 | Spalte 2 | Spalte 3 | Spalte 4 |
|---|---|---|---|---|
| **oben (13–16)** | DECK A | DECK B | REVERSE | SLIP |
| **(9–12)** | CUT | HOLD | CUE | START / STOP |
| **(5–8)** | Sample 5 | Sample 6 | Sample 7 | Sample 8 |
| **unten (1–4)** | Sample 1 | Sample 2 | Sample 3 | Sample 4 |

- Alles geht auch per Touch: Tippen auf dem Bildschirm macht dasselbe wie das Pad.
  - CUT und HOLD rasten per Touch ein: einmal tippen ist an, nochmal tippen ist aus.
  - Auf der Hardware wirken CUT und HOLD, solange du das Pad hältst.
- **HOLD + CUE** setzt den Cue-Punkt.
- **BATTLE-Ansicht:** Die Pads sind geteilt und gespiegelt. Links liegt Deck A, rechts Deck B.

  | | A außen | A innen | B innen | B außen |
  |---|---|---|---|---|
  | **oben** | START A | DECK A | DECK B | START B |
  | | CUT A | CUE A | CUE B | CUT B |
  | | Sample 3 | Sample 4 | Sample 4 | Sample 3 |
  | **unten** | Sample 1 | Sample 2 | Sample 2 | Sample 1 |

### Platte
- **Das Sample läuft immer im Loop** (wie eine Endlosrille). Es ist also immer Ton da.
- Berührst du den Strip, liegt deine Hand auf der Platte; Bewegen scratcht.
- Beim Loslassen läuft der Teller weiter (WEITERLAUF).
- **SLIP** (Pad 16): Während du scratchst, läuft die Platte im Hintergrund weiter.

### Zwei Tasten für Look und Ansicht
- **Die runde Leuchte oben links** (versteckte Taste): Jeder Tipp macht aus dem aktiven Deck den nächsten der 10 Plattenspieler. Aussehen, Platte, Label, Klang und Spielgefühl ändern sich mit. Im LCD steht, welcher es ist.
- **ANSICHT WECHSELN** (sichtbare Taste): In der Taste steht, was du jetzt hast und was ein Tipp bringt. Zum Beispiel „JETZT STUDIO > BATTLE“.
  - STUDIO: ein großer Plattenspieler.
  - BATTLE: zwei Decks nebeneinander.
  - PADS: große Pads.

### Crossfader, CUT, ADVANCED
- **Crossfader:** Q-Link 1. Die CURVE reicht von SMOOTH bis RAZOR, das Kurvenbild zeigt sie. Dazu kommen CUT LAG und HAMSTER.
- **CUT ZU / CUT AUF:**
  - CUT ZU: Pad 9 macht das Deck stumm.
  - CUT AUF: Das Deck klingt nur, solange Pad 9 gehalten wird.
- **ADVANCED:** Ein oranger Rahmen um die Profi-Knöpfe (SMOOTH, CATCH, CUT LAG, CRACKLE) zeigt, dass es an ist. Dazu kommt ein Feld neben der ANSICHT-Taste mit HAMSTER, WEITERLAUF, CUE SETZEN, FIRE=PLAY, DECK ON und SLIP.

## Die 10 Plattenspieler
- **Gleich laut:** Seit 2.4 misst SKRATCHA laufend, wie laut deine Platte ohne Färbung wäre, und bringt jeden Plattenspieler genau auf diese Lautheit. Der Charakter bleibt, nur der Pegel springt beim Wechsel nicht mehr. Ein Schutz verhindert, dass der Ausgang über 0 dBFS geht.
- **Weicher Wechsel:** Beim Wechsel wird das Bild kurz abgedunkelt (etwa 30 ms), Plattenspieler und Label wechseln im dunkelsten Moment, dann hellt es wieder auf (etwa 100 ms). Es blitzt kein anderes Design mehr durch.

Jeder Plattenspieler hat eine eigene Platte und ein eigenes Label, immer mit dem JF-Logo in passender Farbe. Dazu einen eigenen Klang und ein eigenes Gefühl.

| Plattenspieler | Look / Platte | Klang | Gefühl |
|---|---|---|---|
| 1912 GRAMMOPHON | Eiche, Messing, Schellack, cremefarbenes Label | 78 rpm, Trichter-Mitten (Bandpass mit Resonanz), mono, Rauschen, viel Staub | Federwerk: träge, starkes Leiern |
| 1935 SCHELLACK | Bakelit, blaues Label, silbernes Logo | 78 rpm, mono, schmal, Rauschen | schwer, langsam |
| 1955 RÖHRENTRUHE | Mahagoni, rotes Label | Röhren-Sättigung, warm, mono, Rumpeln | schwer, langsam |
| 1965 KOFFER | Türkis-Leder, rote Vinylplatte | kleiner Lautsprecher (Mitten-Box), mono | leichter Teller, schwacher Motor, Leiern |
| 1974 RIEMEN | Walnuss, oranges Label | warm, Rumpeln, etwas Staub | Riemen rutscht, fängt spät |
| 1978 DIRECT DRIVE | Silber, rotes Label mit Gold | sauber, voll | normal, stabil |
| 1986 BATTLE | Schwarz, Splatter-Vinyl, White Label | sauber, druckvoll | sehr starkes Drehmoment |
| 1996 SCRATCH PRO | Gunmetal mit Gold, lila Marmor-Vinyl | Scratch-Tonabnehmer (Präsenz) | noch schneller, leicht |
| 2006 DVS TIMECODE | Weiß, blaue Timecode-Platte | absolut sauber | sofort, ohne Leiern |
| 2026 NEON FUTURE | Schwarzglas, Neon-Ring, Verlaufslabel | Bass-Punch, clean | blitzschnell |

## SETUP = die 16 Q-Links
Die vier Reihen auf dem Bildschirm sind genau die Q-Links: oben 13–16, unten 1–4.

| Reihe | Q-Links | Regler |
|---|---|---|
| 1 | 13–16 | Plattenspieler, Fire, Weiterlauf, Ansicht |
| 2 | 9–12 | Strip Range, Smooth, Catch, Loslassen |
| 3 | 5–8 | Fader Curve, Cut Lag, Cut Speed, Cut Mode |
| 4 | 1–4 | Start, Bremse, Pitch Range, Crackle |

Rechts liegen die Schalter per Touch: Slip, Hamster, Strip Invert, Pad 1 = C#1, Deck On, Reverse, Lehrer-Klick, Pad = Play, MPC Start/Stop, Track Mute.

## BROWSER (neu in 3.2)
Links eine Liste, rechts die 8 Pads. Mehr gibt es nicht zu lernen als: **antippen = hören, auf ein Pad ziehen = laden.**
- **Ordner:** antippen öffnet ihn. ZURÜCK geht eine Ebene hoch, LAUFWERKE zeigt alle Laufwerke, VOCALS sammelt die Vocals aller Laufwerke.
- **Songs:** Liegen von einem Song viele Schnipsel im Ordner (`Song Chop 1`, `Song Chop 2` …), steht der Song **einmal** da. Der Pfeil rechts in der Zeile klappt die Schnipsel darunter auf. Der Song selbst lädt den **ganzen Song**; gibt es nur Schnipsel, werden sie der Reihe nach zusammengesetzt.
- **Laden:** Zeile seitlich auf ein Pad ziehen und loslassen. Oder doppelt tippen: Das lädt in das gewählte Pad (orange).
- **Pads:** antippen wählt und spielt vor (wenn die Platte steht). Pad auf Pad ziehen tauscht die beiden. LEEREN macht das gewählte Pad leer.
- **Blättern:** hoch und runter wischen oder den orangen Schieber nehmen. Die Liste merkt sich, wo du warst.
- **UNTERORDNER** (Standard aus): zeigt auch alles aus den Ordnern darunter.
- WAV, AIFF, MP3 und FLAC. Ganze Songs bis 15 Minuten. Reicht der Speicher nicht, wird das Ende gekürzt und im Editor „(GEKUERZT)“ angezeigt.

### PAD BEARBEITEN
- Der ganze Song als Wellenform. **START und ENDE mit dem Finger schieben.** Mit EINRASTEN springt die Marke auf den nächsten Anschlag.
- Auf die Wellenform tippen = ab dort hören. Daneben ziehen = verschieben, mit − / + zoomen, mit ◀ ▶ fein stellen.
- GANZER SONG setzt alles zurück. Die Datei auf dem Laufwerk wird nie verändert. Start und Ende speichert das Projekt.

## Mit dem HANDY scratchen (neu in 3.3)
1. MPC und Handy ins selbe WLAN.
2. HILFE → HANDY. Den QR-Code mit der Handy-Kamera scannen. Es ist von Anfang an eingeschaltet.
3. Das Handy zeigt denselben Bildschirm wie die MPC, mit allen Ansichten und Looks. Platte, CUT und Crossfader gehen gleichzeitig.
- Es ist dieselbe Web-App wie am PC (SKRATCHA Desktop ab 1.7). Unten rechts in der App schaltest du zwischen PC und MPC um. Beim ersten Mal fragt sie nach dem Code des anderen Geräts.
- Als App: im Browser auf Teilen, dann „Zum Home-Bildschirm". Das Gerät, von dem du die Seite geladen hast, muss zum Öffnen an sein.
- Nur Geräte im Heimnetz mit dem 6-stelligen Code kommen durch. Ausschalten: Taste HANDY auf derselben Seite.

## START / STOP und TRACK MUTE (neu in 3.2)
- **Ein Sample-Pad startet die Platte nicht mehr.** Wer das alte Verhalten will: SETUP → PAD = PLAY.
- **MPC START/STOP** (SETUP, Standard an): START der MPC startet das aktive Deck, STOP hält beide Decks und das Vorhören an.
- **TRACK MUTE** (SETUP, Standard an): Die MPC sagt keinem Plugin, dass seine Spur stumm ist. Sie schickt dann nur keine Noten mehr. Darum schreibt SKRATCHA beim Aufnehmen unhörbare Merknoten (Note 115) in die Spur. Bleiben sie aus, wird SKRATCHA stumm. Das geht also nur auf Spuren, die mit SKRATCHA aufgenommen und danach einmal abgespielt wurden.

## LIVE – aufnehmen und live scratchen (neu in 2.4)
Dafür gibt es das zweite Plugin **SKRATCHA FEED**. Es kommt als Insert auf die Spur, die du scratchen willst: einen Drum-Track, einen Sample-Track, den Master oder eine Audio-Spur mit dem Eingang.

**Einrichten (einmal):**
1. Auf der Spur, die du scratchen willst: Insert-FX-Slot → **SKRATCHA FEED** (JJ DA PLUG).
2. Im FEED **Channel = FEED 1** lassen. Hast du mehrere Quellen, nimm FEED 2–4.
3. In SKRATCHA → Reiter **LIVE** → **QUELLE = FEED 1**. Oben steht dann „FEED 1: OK“.

**Aufnehmen (Resample):**
- **REC** tippen: Die Aufnahme startet. Nochmal **REC**: Sie stoppt (höchstens 15 s). Der rote Ring leuchtet, solange aufgenommen wird.
- **LETZTE 2 S / 4 S / 8 S:** Holt sofort die letzten Sekunden. Der FEED merkt sich immer die letzten etwa 11 s.
- Die Aufnahme landet im **aktuellen Slot des aktiven Decks** und liegt sofort auf dem Teller.
- Gespeichert wird sie als WAV in `My Samples/SKRATCHA REC` im Plugin-Ordner. So kennt das Projekt sie auch nach dem Neuladen. Ist das Laufwerk schreibgeschützt, bleibt sie nur im Speicher.

**Live scratchen:**
- **LIVE SCRATCH** tippen: Das aktive Deck spielt jetzt die Spur selbst, wie eine Platte. Der Touch Strip scratcht sie.
- Mit **Live Mode = REPLACE** im FEED (Standard) spielt die Spur während LIVE die gescratchte Version. Das passt zu einem DJ mit Platte. Der Crossfader und CUT gelten auch für die Spur.
- **NACH DEM LOSLASSEN:**
  - **SOFORT ZURÜCK** (Standard): Die Spur ist sofort wieder genau im Beat.
  - **BLEIBT HINTEN:** Die Platte läuft dort weiter, wo du sie losgelassen hast, wie bei einem echten Plattenspieler.
- LIVE nochmal tippen: Das Deck spielt wieder seinen Slot, die Spur läuft normal.
- **Latenz:** Während LIVE kommt die Spur etwa 14 ms später, bei 128er-Audioblöcken. Bei größeren Blöcken der MPC ist es entsprechend mehr.
- **Master:** FEED geht auch auf den Master. SKRATCHA schickt das live gescratchte Deck dann nur über den FEED zurück, nicht zusätzlich über die eigene Spur. So entsteht keine Rückkopplung.

## Ohne Controller scratchen (neu in 3.0)
- **Touchscreen:** Finger auf die Platte = sie steht, solange du hältst. Bewegen = scratchen. Loslassen = sie läuft weiter (Setup: After Scratch). SKRATCHA liest dafür nur mit, ob noch ein Finger auf dem Bildschirm liegt. Kann es das nicht lesen, lässt es nach 0,45 s ohne Bewegung los.
- **Touch Strip** (Taste TOUCH STRIP halten, Modus antippen):
  - **PITCH BEND** (am besten): hält, bis der Strip in die Mitte zurückspringt. Fehlt die Mitte dreimal, lässt SKRATCHA von selbst nach 0,12 s los.
  - **NOTES:** Root Note 12 (C-1), 12 Noten. Noten unter 36 gelten als Strip (vorher lösten sie Pads aus). Hält, solange die Note liegt.
  - **NOTE STRUM:** Pad 1-8 halten und über den Strip streichen. Die MPC sendet in diesem Modus nur, solange Pads gehalten werden. Die Platte bewegt sich pro Note einen Schritt. Am saubersten mit HILFE > Strip Input = NOTE STRUM; dann wählen Pad 1-8 keine Samples mehr, Pad 9-16 bleiben.
  - **MOD WHEEL / Q-LINK:** geht, kann aber nicht festhalten (die MPC meldet kein Loslassen).
- **SC6000M-Regeln gelten nur, wenn wirklich einer da ist.** Vorher blockierte ein Projekt, das mit Controller = SC6000M oder laufendem Test gespeichert war, ohne das Gerät Pads, Strip und Platte. Tests und Suchen gehen beim Laden immer aus.
- **Reiter HILFE** (statt Reiter SC6000M): SCRATCHEN (Anleitung, Anzeige was ankommt, Touch-Richtung, Strip-Eingang), SC6000M (Verbindung, Motor/Hand, TEMPO MESSEN, STRICH = OBEN, MOTOR SUCHEN, BEFEHLE SUCHEN), MIDI-HELFER (Test-Assistent, Monitor, andere Controller lernen).
- **Status-Datei** für die Fehlersuche: `SKRATCHA MIDI LOG/STATUS.txt` im Plugin-Ordner.

## SC6000M / MIDI-Controller (neu in 2.5)
- **HILFE > SC6000M:** Test-Assistent mit 12 Schritten und ein MIDI-Monitor, der zeigt, was gerade ankommt. Alles wird in einem Protokoll gespeichert: `SKRATCHA MIDI LOG/MIDI <Datum>.txt` im Plugin-Ordner.
- **Teller erkennen:** Bei Schritt 2 (Motor läuft 10 s auf 33 U/min) findet SKRATCHA die Teller-Meldung selbst. Erkannt werden relative CCs (64 ± oder Zweierkomplement), absolute 7- und 14-Bit-CCs und Pitch Bend. SKRATCHA misst auch, wie viele Schritte eine Umdrehung hat. Ohne Motor geht es über Schritt 7 (genau 1 Umdrehung von Hand).
- **TELLER FOLGT:** Das aktive Deck folgt dem echten Teller. 1 Umdrehung bei 33 1/3 (oder 45) entspricht der normalen Geschwindigkeit, egal welcher Plattenspieler im Plugin gewählt ist. Steht der Teller still, steht die Platte. Der zweite Layer (nächster MIDI-Kanal) schaltet auf Deck B.
- Solange der Test läuft, steuern MIDI-Daten nichts in SKRATCHA. Bei TELLER FOLGT lösen alle Meldungen, die der Controller beim Test geschickt hat, keine Pads aus.
- **Neu in 2.6: Controller = SC6000M** (unten links im HILFE > SC6000M). Das feste Profil stammt aus deinem Protokoll vom 18.11.:
  - **Teller:** Bewegung über CC55/CC54 (14 Bit mit Vorzeichen, etwa 1000 Meldungen pro Sekunde). 3600 Schritte pro Umdrehung laut Denon. Beim Motorlauf vorwärts zählt der Teller rückwärts. Das ist eingerechnet, mit TELLER-RICHTUNG lässt es sich umdrehen. Mit diesem Profil folgt das Deck dem Teller immer.
  - **Pitch-Fader:** CC8/CC40 → Pitch des Decks (oben = minus, wie bei Denon). Er wirkt auch auf den mitlaufenden Teller.
  - **Tasten:** PLAY (Note 1) = Start/Stop, CUE (Note 2) = zurück an den Anfang der Platte, Pads 1–8 (Noten 32–39) = die 8 Platten des Decks.
  - **Layer:** Layer A = Kanal 1 = Deck A, Layer B = Kanal 2 = Deck B.
  - Den Pitch-Bend-Strom des SC6000M schluckt SKRATCHA nur, solange der Teller läuft. Der Touch Strip der MPC funktioniert also weiter.
  - Alle anderen SC6000M-Tasten tun noch nichts.
- **Neu in 2.7: Platter Mode HAND / MOTOR** (HILFE > SC6000M, neben TELLER FOLGT). Im Computer-Modus dreht der Motor des SC6000M nicht – der Teller ist dann wie ein grosses Jogwheel.
  - **HAND (Standard):** Der SKRATCHA-Motor spielt die Platte. PLAY am SC6000M startet und stoppt. Sobald du den Teller drehst, ist das deine Hand auf der Platte (Scratch, Backspin, Abbremsen). Lässt du los, läuft die Platte mit dem Plugin-Motor weiter (wie „After Scratch = RUN ON“). Der Pitch-Fader des SC6000M stellt das Pitch des Decks.
  - **MOTOR:** Nur wenn der Teller wirklich vom Motor gedreht wird. Dann ist der Teller die Platte selbst; steht er, steht die Platte.
- **Neu in 2.7.1: MOTOR SUCHEN** (HILFE > SC6000M, links unten). Sucht automatisch den Befehl, mit dem der SC6000M-Motor im Computer-Modus anläuft: SKRATCHA schickt nacheinander alle Noten und CCs über die MIDI-Verbindung der MPC an den SC6000M und misst, ob der Teller danach dreht. Dauer ca. 9 Minuten, Fortschritt in der gelben Teller-Zeile. Protokoll: `/tmp/sc-motor.log` und `SKRATCHA MIDI LOG/MOTOR-SUCHE.txt`. Abbrechen: Schalter wieder aus.
- **Neu in 2.8: Echter SC6000M-Motor.** Controller = SC6000M und Platter Mode = MOTOR: PLAY am SC6000M (oder PLAY im Plugin) startet den echten Teller-Motor, nochmal PLAY hält ihn an. Der drehende Teller ist die Platte – anfassen, bremsen, scratchen wie auf einem Plattenspieler. Gefunden mit MOTOR SUCHEN / STOP SUCHEN: Start = CC 65 (127), Stop = CC 66 (127, dann 0). SKRATCHA sendet über einen eigenen ALSA-Sequencer-Anschluss direkt an den SC6000M; beim Schliessen des Plugins wird der Motor gestoppt. Layer B = MIDI-Kanal 2 (noch ungetestet).
- **Neu in 2.9: Einstecken und loslegen.**
  - **AUTO** (HILFE > SC6000M, Standard an): Sobald ein SC6000M per USB an der MPC hängt, nimmt SKRATCHA ihn sofort: Profil SC6000M, Teller folgt, Platter Mode MOTOR, Richtung NORMAL. Ohne Controller läuft alles wie immer über Touch Strip und Pads. SKRATCHA liest den SC6000M über einen eigenen Sequencer-Anschluss - die MIDI-Eingangs-Einstellung der Spur ist dafür egal.
  - **Richtung und Tempo:** Vorwärts am Teller = Platte spielt vorwärts (2.8 lief rückwärts). Beim Motorstart misst SKRATCHA die echte Tellergeschwindigkeit: frei laufender Teller = Sample in exakt seinem Originaltempo. Gelbe Zeile: `MOTOR GEMESSEN: 33.3 U/MIN = ORIGINALTEMPO`.
  - **Tasten (Denon-PRIME-Belegung):** PLAY (SHIFT+PLAY = sofort stopp) · CUE (SHIFT+CUE = Cue setzen) · BEAT JUMP ±1 s · TRACK SKIP = Platte 1-8 zurück/vor (SHIFT = Turntable-Ära) · CENSOR = Rückwärts an/aus · LOOP IN/OUT/Knopf = Loop · Loop-Knopf drehen = Deck-Lautstärke · Select drehen = Ära, drücken = Layout · VINYL/MOTOR = HAND/MOTOR · SYNC = CUT (halten) · MASTER = HOLD · KEY LOCK = Pitch-Bereich 8/16/50 % · SLIP · PITCH BEND -/+ (halten) · SHIFT.
  - **Pad-Modi:** HOT CUE = die 8 Platten · SLICER = springt auf 1/8 der Platte · ROLL = springt, beim Loslassen zurück, wo die Platte wäre · LOOP = 8 Merkpunkte (leeres Pad speichert, volles springt, SHIFT+Pad löscht) · SHIFT+Pad 1-8 = Ära.
  - **LEDs:** PLAY, Censor, Loop, Slip, Sync/CUT, Master/HOLD, Key Lock, Motor, Shift, Pad-Modus, Pitch-Pfeile, Pads in Farbe (Deck A orange, B blau) und der Ring um den Teller (rot bei Rückwärts).
  - **Rückwärts im Modus MOTOR:** Der Teller dreht weiter vorwärts, die Platte läuft rückwärts (wie bei Serato). Ob der Motor selbst rückwärts kann, sucht **BEFEHLE SUCHEN** (Protokoll `/tmp/sc-motor-befehle.log`).
  - **LERNEN:** unten links **EINGABE** AUTO / STRIP / SC6000M. Mit dem SC6000M zählt der frei laufende Motor-Teller nicht als Hand - nur was du mit der Hand machst.
  - **Sprache:** Reiter SETUP, rechts unten **DEUTSCH / ENGLISH** - alle Beschriftungen und Texte.
  - **Neue Platten-Optik:** Rillen mit Musik-Struktur, Lichtkreuz, edles Label mit Prägung und Goldfolie (JF-Logo ohne Schriftzug), neue INFO-Platte.
- **Neu in 2.9.1:**
  - **Sauberer Klang im Modus MOTOR:** Läuft der Teller frei (niemand fasst ihn an), spielt SKRATCHAs eigener Motor die Platte - exakt im Originaltempo, ohne Artefakte. Sobald die Hand den Teller bremst, schiebt oder scratcht, übernimmt der Teller. Die Teller-Daten bekommen ihre echten Zeitstempel und werden gleichmässig über jeden Audio-Block verteilt (vorher kamen sie gebündelt -> ruckelig).
  - **Bild = Teller:** Die Platte im Bild folgt direkt dem Zählwerk des SC6000M-Tellers. **STRICH = OBEN** (HILFE > SC6000M rechts unten): Strich am Teller nach oben drehen, tippen - ab dann steht das Label genau dann aufrecht, wenn der Strich oben ist (wird im Projekt gespeichert).
- **Neu in 2.9.2:**
  - **Schneller und direkter:** Die Hand am SC6000M-Teller wird nach wenigen Millisekunden erkannt (geglättete Tellergeschwindigkeit pro Frame statt 25-ms-Fenster; rückwärts = sofort). Die Platte folgt dem Teller ohne Federverzögerung (1,2 ms statt der Touch-Strip-Glättung).
  - **Label feiner:** 96 Positionen pro Umdrehung (vorher 48), ohne leeres Bild beim Wechsel.
- **Grenzen:** Display des SC6000M steuert SKRATCHA nicht. Layer B (Kanal 2) und die Pad-Farben sind am Gerät noch ungetestet. Motor, Lichter und Display des SC6000M lassen sich deshalb nicht vom Plugin steuern. Ob die MPC den SC6000M als MIDI-Gerät annimmt, zeigt erst der Test.

## LERNEN
- **0 GRUNDLAGEN:** Tippe ÜBEN. In 10 Schritten lernst du START, STOP, Sample wählen, Strip berühren, scratchen, loslassen, CUT, Crossfader, Deck B und zurück zu Deck A.
  - Jeder Schritt geht erst weiter, wenn du ihn wirklich gemacht hast.
  - Rechts zeigt ein **MPC-Bild**, welches Pad, welcher Strip oder welcher Q-Link gerade dran ist.
- **1–6 Scratch-Lektionen:** wie in 2.1, mit genauerer Auswertung.
  - Die Richtung deiner Hand wird über den ganzen Schritt geprüft, nicht nur am Anfang und am Ende.
  - Die **SYNC-Anzeige** (10 LEDs) zeigt live, wie gut du der grünen Linie folgst.
  - Auch hier zeigt das MPC-Bild, was du benutzen sollst, zum Beispiel Strip und Pad 9 für Forward und Chirp.

## Mitgelieferte Samples
- **Deck A – alte Radioreden (gemeinfrei):**
  - 01–06 **FDR 1941:** Franklin D. Roosevelts Rede vor dem Kongress am 8. Dezember 1941.
  - 07–08 **ARMSTRONG 1969:** Neil Armstrong bei der Mondlandung.
  - Die Reden sind in kurze Phrasen geschnitten, gefiltert und normalisiert. Quellen und Lizenzen stehen in `Content/CREDITS.txt`.
- **Deck B – eigene Sounds (21–34):** AHH, FRESH, YEAH, HEY, UH, GO, COME ON, CHECK IT, BREAK 92, STAB, HORN, BASS DROP, OOH WAH, TONE 1K. Alle sind selbst synthetisiert.
- **Echte Acapellas** sind nicht dabei. Bei den freien Packs darf man die Dateien meistens nicht in einem Plugin weitergeben. Lade sie selbst herunter und finde sie dann über den BROWSER auf deinem Laufwerk. Quellen:
  - freesound.org: Filter „Creative Commons 0“, Suche „acapella“ oder „rap vocal“.
  - samplefocus.com: Einträge „Public Domain“.
  - Looperman-Acapellas: Die Lizenz der jeweiligen Uploader beachten.

## Bild im MPC-Browser
Im Plugin-Ordner unter `Plugin Skins/browser_images/` liegen zwei Bilder, nach Akais Muster für die eigenen Plugins:
- `trackedit.png`: das runde Bild, 64 px, die LP mit JF-Label.
- `soundsmode.png`: die Kachel im Sounds-Reiter, 270 × 110.

Ob die MPC diese Bilder auch bei externen VST-Plugins anzeigt, ist noch nicht bestätigt.

## Technik (ehrlich)
- **Neu in 2.5:** DC-Blocker (3 Hz) am Ausgang. Eine still gehaltene Platte hinterlässt so keinen Gleichspannungs-Versatz mehr.
- **Neu in 2.4:**
  - Lautheit pro Deck: gewichtete Leistung vor und nach der Era-Färbung (250 ms). Daraus wird eine Ausgleichs-Verstärkung (0,3–2,8×, 40 ms Gleiten), danach ein Sicherheits-Begrenzer ab −1 dBFS. Am PC gemessen liegen die 10 Plattenspieler mit Sprache innerhalb 0,5 dB, mit Break und Vocal innerhalb etwa 1,4 dB.
  - Designwechsel: alle Decks in einem Filmstreifen, die Labels sind immer da (Bild 0 leer). Nichts wird mehr ein- oder ausgeblendet.
  - Browser: Die Zeilen sind gleich gebaut wie der Schieber, der auf der MPC funktioniert. Wischen schiebt die Liste; Doppeltipp und der Zeilen-Pfeil öffnen bzw. laden.
  - LIVE: Ein Ring im geteilten Speicher, aus dem SKRATCHA laufend die Mip-Stufen baut. Am PC mit beiden Plugins getestet: Pegel gleich, keine Knackser, Scratch und Zurückspringen funktionieren, die Latenz liegt bei 13,9 ms, REC und GRAB liefern WAVs der richtigen Länge.
- **Neu in 2.3 – Timing:**
  - **Loslassen = AUTO** (neuer Standard). Die Platte läuft weiter, sobald der Strip in die Mitte springt (bis 2.9.2 auch nach 55 ms ohne Bewegung). Vorher wartete das Plugin bis zu 1 s, weil der MPC-Strip beim Loslassen nicht immer die Mitte sendet.
  - Am PC gemessen: Vom Loslassen bis zum vollen Tempo dauert es jetzt etwa 55 ms, ohne Mitte-Signal etwa 100 ms. In 2.2 war es bis zu 1 s.
  - **Start 300 ms, Bremse 400 ms** (vorher 700 / 900). Das entspricht einem schnellen Battle-Plattenspieler. In SETUP lässt sich beides wie bisher ändern.
  - **Catch 15 ms, Smooth 1,6 ms, Gleiten höchstens 6 ms.** Die Platte hängt damit enger an deiner Hand. Die Tonhöhe folgt weiterhin auf wenige Cent genau.
  - Seit 3.0 hält ein still liegender Finger die Platte fest, auf dem Bildschirm und auf dem Strip (PITCH BEND, NOTES).
  - Wer das alte Verhalten will, stellt in SETUP **Loslassen** auf CENTER oder TIMEOUT.
- **Hand:**
  - Eingaben kommen über Pitch Bend (14 Bit, sample-genau), Mod Wheel, Q-Link (SCRATCH), die Platte auf dem Bildschirm oder Pad HOLD.
  - Das Ziel gleitet über den gemessenen Meldeabstand. Danach glättet eine kritisch gedämpfte Feder die Bewegung, damit kein Zippern entsteht.
  - Am PC getestet: Die Tonhöhe folgt auf ±2 Cent. Aliasing bei 30-facher Geschwindigkeit liegt 30 dB unter dem Ton (6 Mipmap-Stufen).
- **Speicher:** kurze Samples brauchen wenige MB. Ein ganzer Song (3 Minuten, stereo) braucht etwa 65 MB.
- **Threads:** Es gibt drei getrennte Hintergrund-Threads.
  - Der **Melder** (alle 15 ms) gibt Tastendrücke, Texte und Live-Werte an die MPC weiter.
  - Der **Lader** lädt Samples und das Vorhören.
  - Der **Sucher** durchsucht die Laufwerke.
  - Lader und Sucher laufen mit niedriger Priorität. So bremst eine Laufwerkssuche weder Tasten noch Ton.
- **Eine Bediengruppe für das aktive Deck:** Die Regler auf dem Bildschirm schreiben in Stellvertreter-Parameter. Das Plugin spiegelt sie zu Deck A oder B, deshalb gibt es keine doppelten, übereinanderliegenden Regler.
- **Texte:** Die MPC zeigt höchstens 31 Zeichen pro Wert, deshalb sind die Tipps kurz.
- **Noch nicht auf der MPC getestet:** CPU-Last mit zwei Decks und Lehrer, flüssige Anzeige beim Deckwechsel, Laufwerkspfade der MPC für den Browser.

## Lizenzen
- Code: MIT.
- Decoder: dr_wav, dr_mp3, dr_flac von David Reid (`src/third_party/`, Public Domain / MIT No Attribution).
- Samples: Reden FDR 1941 (Public Domain Mark 1.0) und Armstrong 1969 (NASA, gemeinfrei), von Wikimedia Commons. Die übrigen Sounds sind selbst synthetisiert.
- Grafiken: eigene Renderings mit dem JF-Logo des Erstellers.
- Schriften in den Bildern: Rajdhani und Titillium Web (SIL OFL).
