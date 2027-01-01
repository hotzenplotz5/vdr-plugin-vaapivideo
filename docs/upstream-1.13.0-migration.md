# Migration des Forks auf vaapivideo 1.13.0

Basis: v1.13.0 (61cdbec). Verglichen: work/mediaplayer-service (ef967c2), enthält main.
Gemeinsamer Stand mit Upstream: v1.12.0. "Upstream" heißt: kein eigenes Code-Delta
mehr gegenüber v1.12.0; das Verhalten wurde nicht Zeile für Zeile neu bewertet.

| Commit | Funktion | Klassifikation | Entscheidung |
|---|---|---|---|
| 7aa4c5e, 86efce5, 01e7e16 | ZapCache-Splicing, nur Primärausgabe | upstream enthalten; Abnahme | nicht portiert |
| d260851, 79e24f5 | Frame-Generation für Live-Vorschau | upstream als VaapiVideo-FirstPicture-v1.0 (gleiches Format) | Alias FrameState nicht portiert; SuiteOSD angepasst |
| c1e5217, 229aa84, c4f96b7, 253f464, 046fce1 | HDR-Still-Service VaapiVideo-Still-v1.0 | weiterhin erforderlich (vdr-plugin-image-nex); Abnahme | portiert |
| fb73f86, a35d35a, 88f954e, 09dd017, 2f8c24c, 081d801 | breite PCM-Aushandlung, HDMI-Tiefen, CI/Test | upstream bzw. ersetzt; Abnahme | nicht portiert |
| 1cc95a8 | DVD-LPCM 24 Bit gemischt, VDR-Lpcm24-v1.0 | weiterhin erforderlich (vdr-plugin-mp3); Abnahme | portiert |
| edc85c2 | Neuaushandlung bei spätem HDMI-ELD | upstream bzw. ersetzt; Abnahme | nicht portiert |
| ad3d9d6 | DRM-Modus nach Konsolenübernahme | durch Upstream-Architektur ersetzt; Abnahme | nicht portiert |
| 7a296a3 | CI Playback-Quality | nicht erforderlich | nicht portiert |
| b9d491c, cbcfad3, d0cd805, 9eec948, ff129aa, 2328814, b5b202a, e954900 | MP.0 Messskripte/Vorschlag | nicht erforderlich | nicht portiert |
| b6e1c38, 371fdfe, 3d99ecf, f88a60d, 1da5878, 2d52d56, 104af30, 9b39a42, e0b63a2, 435a6e2, 5d642ea | MP.1/MP.2 eigene Start/Status-API | durch Mediaplayer-Control/Event ersetzt | nicht portiert |
| 1fd7353, c755dd2, 4261701 | Umstieg auf MediaPlayer-API 1.12, CI | durch 1.13.0 ersetzt | nicht portiert |
| 7388721 | Titelübergabe | upstream (Feld label) | nicht portiert |
| ef967c2 | Bookmark-Service | upstream (endReason, endPositionMs, session) | nicht portiert |
| 85f6377 | AGENTS.md | weiterhin erforderlich | übernommen |

FLAC läuft über den Upstream-Mediaplayer, kein eigenes Delta; praktische Abnahme offen.

## Offene Abnahme auf yaVDR (VDR 2.8.4)

Build dieses Branches; HDR-Foto (image-nex); 24-Bit-Ausgabe (mp3); FLAC; Zapping-Vorschau;
Fortsetzen/Stop/Ende mit SuiteOSD MP.7f; DRM nach Konsolenwechsel.

## Upstream-Angebote

Kandidaten: DVD-LPCM24 mit VDR-Lpcm24-v1.0 und der HDR-Still-Service. Beide sind
playerneutral. Nach bestandener Abnahme anbieten; danach kann der Fork entfallen.


## Testintegration

- `make check-migration`: PCM, Still-Lease und isolierter Device-Contract; Debian-Pakettest.
- `make check-still-master`: tatsächliche RGB48/HDR-Konvertierung mit FFmpeg/zscale,
  VDR-Headern und Upstream-Buildabhängigkeiten. Kein realer Displaynachweis.
- Die Migrationsroadmap bleibt bei `make clean` erhalten.
- SuiteOSD bevorzugt FirstPicture und fällt nur bei nicht erkanntem Service auf
  FrameState zurück. Upstream 61cdbec und Fork ef967c2 haben das gleiche Format.
- Kein Main-Merge; alte Entwicklungsbranches bleiben unverändert.

Lokaler Vertragsnachweis (26.12.2026): PCM_SAMPLE_WIDTH_VOLUME_GEOMETRY=PASS,
VAAPIVIDEO_STILL_LEASE=PASS, VAAPIVIDEO_EXTERNAL_STILL_DEVICE_CONTRACT=PASS.
Vollbuild, still-master (fehlende lokale FFmpeg/VDR-Entwicklungsbibliotheken),
Paket und reale Hardware bleiben NOT_VERIFIED.

## QA-Review (26.12.2026, Stand 6271a59)

Claude-Review (geliefert): Sperrreihenfolge Control vor stillMutex, Lease-Widerruf bei PlayMode/Primary/Detach,
Puffergrenzen des RGB48-Pfads, PCM-Promotion, ABI von VaapiVideo-Still-v1.0 und
VDR-Lpcm24-v1.0 gegen image-nex und mp3 (deckungsgleich). Kein nachgewiesener Fehler,
daher keine Codeänderung. `make check-migration` bestanden.
Integrationsabnahme: tools/yavdr-qa.sh im SuiteOSD-Repository.
Unabhaengig erneut ausgefuehrt: drei Vertrags-/Unit-Tests via make check-migration PASS.
Der Claude-Review ist kein unabhaengiger ABI- oder echter Hardware-Nachweis.
SuiteOSD-QA prueft jetzt Sitzungsquelle, Endgrund und Entry-Fehler ueber MPSTATUS.
Vollbuild, Still-Master und reale Abnahme bleiben NOT_VERIFIED.

## MP7-QA-Folgekorrektur (26.12.2026)

yaVDR: Paketbau und Installation von 837084b30b22 erfolgreich, STAT Ready,
SuiteOSD-Status/Event und Wiedergabestart bestätigt. Nach globalem HITK Pause
trat eine Sofortaufnahme auf; MediaPlayer endete mit Interrupted (4).
VDR 2.8.4 vdr.c kann kPause/kPlayPause ohne Control an PauseLiveVideo geben;
cVaapiControl::ProcessKey selbst verarbeitet kPause/kDown als Player-Pause.
Der genaue Control-/Menüzustand im Journal ist nicht nachweisbar.

MCTL <session> <pause|resume|seek|stop> [ms] stellt für Automatisierung eine
sessiongebundene, begrenzte Warteschlange bereit. Ausführung im MainThreadHook
über die vorhandene Service-Implementierung mit onlySession; bei zwischenzeitlich
ersetzter Session keine Bedienung. 900 bestätigt nur Annahme der Anfrage,
nicht Ausführung. Keine Änderung der Service-ABI oder globalen Tastenzuordnung.
Stop über die API liefert Command (3), Interrupted bleibt unverändert (4).

Beim Wechsel vom yaVDR-Paket entfernte dessen altes Maintainerskript vdr aus
audio/render. Neuer postinst stellt fehlende Mitgliedschaften in existierenden
Gerätegruppen bei configure wieder her (idempotent, adduser-Abhängigkeit);
keine Entfernung von Mitgliedschaften, kein eigener Dienstneustart. Wirksam
für neu gestarteten VDR-Prozess. Gezielte Parser-/Paketgruppen-Regressionen in
check-migration zusätzlich zu bisherigen PCM-/Still-Tests lokal PASS. Vollbuild
und echte Wiederholung der QA (inklusive Prozessgruppen) auf yaVDR offen.

## MP7-QA – reale yaVDR-Abnahme (26.12.2026)

INSTALLATION=PASS, QA_EXIT=0, PASS=33 FAIL=0 SKIP=3 MANUAL_REQUIRED=9.
Ubuntu 26.04.1, VDR 2.8.4 / ABI 14, installiert:
VAAPI 1.13.0+qa.3df5235f8712 (3df5235f8712), SuiteOSD
0.9.70~dev+qa.072fff5cc055 (072fff5cc055), QA 303c1dbf8a34.
VAAPI-Paketbibliothek vor/nach VDR-Start bytegleich mit installierter Datei
(SHA256 33ef86c179cf811ddf6ea6998ff47f966c8564a572c04d8fbf880240a6fba480),
Prozessmapping bestätigt, Decoder Ready 1920x1080/50 Hz.
audio/render-Mitgliedschaften dauerhaft und im laufenden VDR (29/991)
bestätigt. Zapping, Video, MCTL Pause/Stillstand der Position, Resume,
Seek +10s, Finished=1, Command=3, Bild, FLAC24, PCM24 sowie HDR10-/HLG-
Dekodierung PASS, keine neue Timeshift-Sofortaufnahme im QA-Test, keine
Journal-Fehlerzeilen und kein VDR-Neustart während des Tests.

SKIP: Bookmark-Test (nicht freigegeben), Ressourcen (FD-Zugriff verweigert),
FirstPicture-Legacy live nicht schaltbar. Neun manuelle TV-/Ton-/OSD-Tests
bleiben offen; insbesondere physische HDR-/SDR-Ausgabe, hörbare 24-Bit-
Wiedergabe, image-nex, mp3-DVD-LPCM24 und Fernbedienung. Kein Rückschluss
aus erfolgreicher Dekodierung auf die tatsächliche HDMI-Ausgabe.

SuiteOSD-QA-Nacharbeit: explizite Paketidentität, zeitlich geordnete
QA-Versionen und optionale nichtinteraktive FD-Zählung ohne Root-QA.
Kein VAAPI-Produktcode geändert; getestetes Paket bleibt verwendbar.
Upstream-Angebot und Main-Merge bleiben getrennte Entscheidungen.

### MP7 – lesender nativer Bookmark-Snapshot

`Mediaplayer-Bookmarks-v1.0` ist eine optionale, native und rein lesende
Ergänzung (keine Änderung an Control/Event 1.13.0): größenvalidierter
Fixed-Layout-Puffer mit maximal fünf lokalen URI-/Positions-/Dauer-Einträgen,
aus dem bereits gesperrt kopierten `ReadBookmarks()`. Keine neue Datei,
kein Löschen, kein Setup.Save durch den Dienst; alte Bookmark1..5-Werte
bleiben unverändert. Bekannte Dauer wird nur im Speicher gehalten, alte
Werte ohne Dauer werden mit 0 (unbekannt) gemeldet. Der terminale Event
folgt dem nativen PersistBookmark, sodass der Client danach readback
statt aus dem Endgrund zu raten verwenden kann.
Unit-Vertrag: vorhandene URI und Position, unbekannte Dauer, ungültige
Puffer, nichtlokale/ungültige Einträge, kein Schreibzugriff.
Reale TV-Abnahme gemeinsam mit SuiteOSD bleibt offen.

### MP7 – Dauer alter nativer Bookmarks ohne Wiedergabestart

TV zeigt nach Installation c728821 die alten Positionen, jedoch ohne
Balken: das bestehende Setup-Format enthält keine Dauer. Optionaler
worker-only Service Mediaplayer-BookmarkDurations-v1.0 verwendet
denselben Snapshot-Puffer und ergänzt fehlende Dauer nur aus dem
lokalen Container (höchstens fünf vorhandene Bookmarks). Custom AVIO
liest reguläre lokale Dateien ohne Symlink-Endkomponente, mit 8-MiB-
Lesebudget, kooperativem 2-s-FFmpeg-Abbruch und deaktiviertem nested
I/O; keine Netzwerk- oder Playlist-Aufrufe, kein Wiedergabestart.
Bitrate-Schätzwerte werden nicht als Dauer übernommen. Nur bei
identischer nativer URI/Position wird die Laufzeit im Speicher ergänzt;
keine Änderung am Setup-Format, kein SetupStore/Save durch den Service.
check-bookmark-duration erzeugt eine kurze lokale MKV-Fixture und prüft
Dauer, Nicht-Medium, FIFO und URL. Ausführung auf yaVDR offen
(FFmpeg-Entwicklungsbibliotheken hier nicht vorhanden).


## Folge-Migration auf Upstream 1.14.0 (31.12.2026)

- Basis: offizieller Tag v1.14.0 (`9dac0cdda8a132a84988c7c2f07cb34c3185365b`),
  bisheriger Fork-Head `82ae01c8e4f7e0f17243211f79950e8509e0b6e9`.
- Bestehender Migrationsbranch bleibt erhalten; kein Main-Merge. Konflikte in
  device.cpp (attachState plus Still-Lease-Widerruf) und mediaplayer.cpp
  (PollMediaplayer plus MCTL, URL-Ausgabe) aufgelöst. Die Service-ABI von
  Mediaplayer-Control/Event bleibt strukturell identisch (9388 Bytes).
- Eigene HDR-Still-, DVD-LPCM24-, MCTL-, Bookmark-/Dauer-, Paketgruppen- und
  HTTP-Playlist-Redirect-Erweiterungen bleiben erhalten. Upstream-RedactUri
  verwendet den bestehenden strengeren Suite-URL-Label-Helper; auch PLAY-
  Antworten geben keine rohe URL aus. FFmpeg-/VDR-eigene Logs sind davon unberührt.
- Native PiP-Funktion und SVDRP PIP kommen aus Upstream; noch keine neue
  SuiteOSD-/Web-PiP-Bedienung. FFmpeg 7.1+ ist jetzt Mindestanforderung.
- Lokaler check-migration: PCM, Still-Lease, Still-Device, Playlist-URL,
  Bookmark-Snapshot, MCTL und Paketgruppen PASS. Vollbuild, Bookmark-Dauer-
  Probe, Still-Master, Paketinstallation und echte TV-Abnahme NOT_VERIFIED
  (VDR-/FFmpeg-/VAAPI-Entwicklungsbibliotheken lokal nicht vorhanden).
- Nächste yaVDR-Abnahme: MP7 mit 1.14.0 wiederholen, exakte Resume-/TS-Seeks,
  HTTP-Pause und Wiederanlauf, PiP über Live/Replay/Mediaplayer und
  Tuner-/Aufnahmekonflikte sowie HDR/HLG und Transparenz prüfen. Bestehende
  manuelle Prüfungen bleiben offen; kein Rückschluss von Unit-Tests auf TV.


### 1.14.0 – Build-Folgekorrektur

Auf yaVDR (VDR 2.8.4, libavcodec 62.11.100, libva 1.23.0) bestanden alle
sieben `check-migration`-Prüfungen für `1636123`; der Vollbuild brach jedoch
wegen der Upstream-Umbenennungen `decoder` → `codecCtx` (Audio) und
`vaapiDevice` → `device` (Plugin-Service) ab. Die beiden Integrationsstellen
sind dem tatsächlichen 1.14.0-Owner angepasst, ohne die Service-ABI zu ändern.
`tests/migration-bindings.py` kompiliert und prüft die tatsächlichen
betroffenen Quellcodeabschnitte mit isolierten Owner-Stubs; kein Vollbuild-
oder Hardware-Nachweis. Vollbuild und FFmpeg-/HDR-Tests auf yaVDR erneut offen.


### 1.14.0 – yaVDR-Vollbuild und Offline-Abnahme

Maintainer-Log für Produktcode `191a03eb3b1e493bd0837a9e1d78fb55b9c747db`:
VDR 2.8.4 / libavcodec 62.11.100 / libva 1.23.0. Der inkrementelle
`make -j2` kompiliert alle verbleibenden Übersetzungseinheiten und linkt
`libvdr-vaapivideo.so` erfolgreich. Der Testblock erreicht nach allen
vorangestellten Prüfungen `VAAPIVIDEO_1_14_0_BUILD_AND_TEST=PASS`.
`BOOKMARK_CONTAINER_DURATION=PASS` (FFmpeg-Warnungen beim absichtlich
ungültigen Container) und `VAAPIVIDEO_EXTERNAL_RGB48_HDR_MASTER=PASS`.
Die vollständige Plugin-Kompilierung, die Container-Dauerprobe und die
HDR-Master-Konvertierung sind damit PASS auf yaVDR; keine Installation,
kein VDR-Neustart. Debian-Paketbau, installierte Bibliotheksidentität,
Live-/Replay-/PiP-Integration und physische HDMI-/TV-Abnahme bleiben offen.
Vorhandener Build: `/tmp/tmp.t4ihg0YkEM/vaapivideo` (wiederverwenden, solange vorhanden).


### 1.14.0 – yaVDR Debian-Paketbau

Maintainer-Log: `dpkg-buildpackage -b -us -uc -nc -j2` PASS, einschließlich
`check-migration` und vaapivideo-probe. Produktcode `191a03eb3b1e493bd0837a9e1d78fb55b9c747db`.
Paket `vdr-plugin-vaapivideo_1.14.0+qa.v1798754581919510605.191a03eb3b1e_amd64.deb`,
603414 Bytes, SHA256 `0e1619a5caf304e546e543650e2257d99805a98e43c89e9c8e3c00fbfeb80e56`.
Paketpfad auf yaVDR: `/tmp/tmp.t4ihg0YkEM/`.
Paket enthält `usr/lib/vdr/plugins/libvdr-vaapivideo.so.14`, `vaapivideo-probe`
und Übersetzungen; Abhängigkeit `vdr-abi-2.8.4-0yavdr` und FFmpeg 8
(libavcodec62/libavformat62) ausgewiesen. Paketbau PASS; libc6-Diversions-
und QA-Maildomain-Warnungen waren nicht fatal. Noch nicht installiert,
kein Neustart; reale VDR-/SuiteOSD-/PiP-Abnahme offen. Vorhandenes Paket
wiederverwenden, kein erneuter VAAPI- oder SuiteOSD-Build erforderlich.


### 1.14.0 – Installation auf produktivem yaVDR (31.12.2026)

Maintainer-Log 23:06:15 CET: Paket-Hash OK, Rollback-Paket mit alter
Bibliothek byteverglichen und `AUFNAHMESCHUTZ=PASS`, `INSTALLATION=PASS`.
Upgrade von `1.13.0+qa.v1798634808306807882.23e7699c8204` auf
`1.14.0+qa.v1798754581919510605.191a03eb3b1e` (Produktcode 191a03e).
SuiteOSD unverändert `0.9.70~dev+qa.v1798634988062545360.e8bbe7994999`.
VDR active, SVDRP STAT: Decoder Ready, 1920x1080/50 Hz; PIP-Status off
mit 900 bestätigt. SuiteOSD MPSTATUS antwortet 250, RESULT=0, UPSTREAM=1,
STATE=0 (Idle), ENTRY_ERROR=0. Kontogruppen audio/video/render vorhanden;
Prozessmapping `/usr/lib/vdr/plugins/libvdr-vaapivideo.so.14` ohne deleted.
Installation/Library-Readback und native Service-Erkennung PASS.
Noch kein PiP-Bild, keine aktive Medienwiedergabe, keine physische TV-Abnahme
und keine Prüfung der Gruppen des laufenden Prozesses in diesem Log.
Rollback-Paket gesichert; dpkg-repack meldete lediglich obsolete conffile.
Nächster Test: natives SVDRP PIP up, Bild-Readback (video != none yet),
corner, off; Hauptkanal unverändert. Kein SuiteOSD-Neubau für diesen Test.


### 1.14.0 – native PiP-Fernabnahme (01.01.2027)

Produktiv installiert: Produktcode 191a03e. SVDRP `PIP up` öffnet
Kanal 4 NDR FS HH HD auf dem zweiten Gerät (device=2). Journal:
`first picture after 490ms -- video='h264 1280x720 hardware' window=480x270`.
Readback nach 5 und 20 Sekunden identisch: on, top right,
H.264 1280x720 hardware. `PIP off` meldet off; PiP-Thread beendet sich
ordnungsgemäß. Start, hardwarebeschleunigte Dekodierung, stabiler Status
für 20 s und Stop PASS. Kein Nachweis der physischen Darstellung (Maintainer
nicht vor Ort), des Hauptkanal-Readbacks, corner/swap, HDR/HLG-Overlays,
Replay, längerem Dauerbetrieb oder tatsächlicher Tuner-Konfliktauflösung.
Keine neue Produktcode-Sequenz für diesen Nachweis erforderlich.
