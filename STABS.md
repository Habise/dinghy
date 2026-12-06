# STABS: House-Chord-Stabs für den M-VAVE FM-1

Eine Firmware auf Basis von [Dinghy](https://github.com/zvenson/dinghy) (GPL-3.0, Credits siehe `LICENSING.md`).
Eine Taste = ein Akkord. 16 Sounds aus je drei Wavetable-Layern, Filter, Hüllkurve und leichter Variation pro Anschlag.
Alles ist eigener Code und eigene Presets; es steckt nichts aus anderen Synths darin.

## Bedienung (FM-1)

| Bedienelement | Funktion |
| --- | --- |
| Tasten | Akkord mit der Taste als Grundton (eine Oktave tiefer gespielt) |
| PRESETS | Sound 1..16 |
| ALGORITHM | Akkordtyp: MIN7, MIN9, MAJ7, DOM9, SUS4, MIN11, MIN, MAJ, POWER |
| SELECT | Umkehrung 0..3 |
| KNOB 1 | Cutoff |
| KNOB 2 | Filter-Hüllkurve (Tiefe) |
| KNOB 3 | Länge des Stabs (0 = halten, solange die Taste unten ist) |
| KNOB 4 | Variation (Detune, Filter und Umkehrung ändern sich leicht von Anschlag zu Anschlag) |
| OCT- / OCT+ | Oktave (-1 .. +2) |
| GLO | GLOBAL-Seite: MIDI-Kanal, Sync, Tempo, Klick |
| MIDI | Note = Akkord, Programmwechsel = Preset, CC 74 = Cutoff, CC 71 = Resonanz, Pitchbend, Sustain, CC 7 |

Was die Knöpfe ändern, bleibt am aktuellen Sound hängen und wird nach 2 s im Flash gespeichert. Ein anderer Preset
setzt den Sound auf seine Werkseinstellung zurück.

## Bauen und installieren

**Weg A: auf GitHub bauen (keine lokale Toolchain nötig)**

1. Dinghy auf GitHub forken (oder ein neues Repo mit dem Dinghy-Inhalt anlegen).
2. Die Dateien aus dem ZIP in den Fork kopieren (`firmware/`, `tools/`, `.github/`, `STABS.md`) und committen.
3. Im Fork auf *Actions* gehen (falls gefragt: Actions aktivieren), links "stabs" wählen, *Run workflow*.
4. Wenn der Lauf grün ist: unten bei *Artifacts* `stabs-fwsc` herunterladen. Darin liegt `stabs.fwsc`.

**Weg B: lokal (Linux x86-64, oder WSL / Docker)**

Toolchain und die drei SDK-Dateien wie in der Dinghy-README ("Set up once"), dann:

```sh
git clone https://github.com/zvenson/dinghy && cd dinghy
# die Dateien aus dem ZIP über den Klon kopieren
pip3 install Pillow
tools/get_toolchain.sh
git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK
./build.sh                                       # -> build/stabs.fwsc (bricht ab, wenn etwas den FM-1 brickt)
```

**Aufspielen**

```sh
python3 tools/fm1_install.py build/stabs.fwsc    # per USB; fragt vor dem Schreiben
```

Oder die `.fwsc` im Browser (Chrome / Edge) über den Installer vom FM-1 Firmware Hub.

Ohne FM-1 ausprobieren (Host-Modus, Ton als WAV, Bildschirm als Bild):

```sh
mkdir -p build/host
cc -O2 -Wall -Wno-unused-function -DDINGHY_HOST -DAPP_VER='"dev"' -Ifirmware/hal -Ifirmware/src -Ifirmware/gen \
   -o build/host/stabs firmware/src/stabs.c
build/host/stabs build/host/stabs [skript.txt]   # -> build/host/stabs.wav
```

Die Tabellen (`firmware/gen/stab_tables.h`) kommen aus `tools/gen_stab_tables.py`; sie liegen schon fertig bei.

## Zurück

- Mit **OCT-** beim Einschalten kommt das USB-Rescue (nur Updater). Von dort lässt sich jede Firmware installieren.
- Original-V15 oder jede andere Firmware: über den [FM-1 Firmware Hub](https://thefirmwarehub.com) (Chrome oder Edge).
- Mach vor dem ersten Flashen ein Backup des Flashs mit M-Flasher.

## Stand

Getestet nur im Host-Modus (alle 16 Sounds, maximale Resonanz, 25 Tasten gleichzeitig, MIDI, Speichern). **Noch nicht
mit dem echten Chip-Compiler gebaut und nicht auf einem FM-1 gelaufen.** Die Paket-Identität `FM-1_95N` ist nicht im
Hub geprüft; schau dort nach, ob sie frei ist. Wer die Firmware veröffentlicht, setzt `FM-1_9NN` nach Bedarf in
`tools/build.py` (`BOARD_PREFIX`).

Nur für den FM-1 gebaut (nicht für den SMK-37).
