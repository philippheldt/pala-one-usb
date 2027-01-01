# Pala Sync (Mac-App)

Kleine Mac-App, die einen Ordner (z. B. in pCloud Drive) mit dem Pala One synchronisiert. Unter der Haube läuft dasselbe Python-Skript wie bisher (`tools/sync_books.py`). Es ist in die App eingebaut, du musst also kein Python installieren.

## Installation
1. Bei GitHub unter **Actions → Mac App** den neuesten erfolgreichen Lauf öffnen und unten das Artefakt **Pala-Sync** laden. Das Artefakt ist eine ZIP-Datei, in der eine zweite ZIP liegt. Beide entpacken.
2. `Pala Sync.app` nach **Programme** ziehen. Von dort funktioniert auch „Beim Anmelden starten“ zuverlässig.
3. Erster Start: Die App ist nicht von Apple notariell beglaubigt. Doppelklick → macOS blockiert. Dann **Systemeinstellungen → Datenschutz & Sicherheit → „Trotzdem öffnen“**. Das ist nur einmal pro Mac nötig.
   Alternativ im Terminal: `xattr -dr com.apple.quarantine "/Applications/Pala Sync.app"`

## Bedienung
- **Das Fenster** zeigt alles auf einen Blick: oben Status und **Synchronisieren**, darunter die Bücher auf dem Pala mit Lesefortschritt, dann deine Zitate und ganz unten die Einstellungen. Ein Klick auf das Planeten-Symbol im Dock öffnet es. Ohne Pala siehst du den zuletzt abgeholten Stand.
- **Regal**: Bücher stehen als Einbände da, Artikel (Texte unter 60 KB, rund 10.000 Wörter) rechts daneben als Papierblätter. Artikel bekommen kein Haus auf dem Leseplaneten. Auf dem Pala haben sie in der Bücherliste ebenfalls ein Blatt statt eines Buchs. Die Zahl auf einem Buch sind seine Zitate, ein Klick zeigt sie. Den Fortschritt aller Bücher kennt erst die aktuelle Pala-Firmware, vorher nur den der Bücher auf dem Leseplaneten.
- **Gelesen**: Links stehen unter dem Regal auch alle fertig gelesenen Bücher, nach Jahren. Ein Klick auf das Jahr zeigt die Statistik, ein Klick auf ein Buch seine Zitate. Das Lesedatum ist der Tag, an dem der Sync das Buch als fertig erkannt hat; ein Klick darauf ändert es. Was schon vor dieser Funktion gelesen war, steht unter „Ohne Lesedatum“. Die Liste liegt als `.pala_history.json` im Sync-Ordner.
- **Titelbilder**: Aus EPUBs nimmt der Sync das enthaltene Bild. Für andere Bücher sucht die App bei Apple Books und Open Library nach genau diesem Titel und sendet dabei nur den Titel. **Titelbilder suchen** schaltet das aus. Rechtsklick auf ein Buch: eigenes Bild wählen oder entfernen. Die Bilder liegen in `.pala_covers` im Sync-Ordner.
- **Aussehen**: Farben und Schrift (Poppins; Lizenz in `mac/fonts`) stammen aus feedbackplanet. Ein Stern unter einem Buch heißt: fertig gelesen.
- **Zitate**: suchen, kopieren, mit Notizen versehen, bearbeiten (Doppelklick) und löschen. Sie liegen als Markdown im Ordner `Notes`. Der Sync hängt neue Zitate an und lässt deine Änderungen stehen.
- Das Buch-Symbol in der Menüleiste zeigt den Status und dasselbe Menü. Bei voller Menüleiste kann es hinter der Notch verschwinden. Ein gefülltes Buch heißt: Pala ist verbunden.
- **Automatisch beim Anstecken**: Sobald der Pala per USB erkannt wird, startet der Sync.
- **Fenster beim Anstecken öffnen**: holt das Fenster nach vorn, sobald der Pala angesteckt wird. Die App, in der du gerade schreibst, behält die Tastatur.
- **Synchronisieren** startet den Sync von Hand.
- **Ordner** (unten rechts): Ist `~/pCloud Drive/books-articles` vorhanden, wird dieser Ordner automatisch genommen.
- **Beschädigte Bücher**: Mit alter Firmware übertragene Bücher haben fehlende Leerzeichen („neueBotschaft“). Der Sync erkennt sie an der Länge und ersetzt den Text. Lesestand, Lesezeichen und Bauplatz bleiben. Dafür braucht der Pala die Firmware mit dem Befehl `PALA:REP`.
- **Tempo**: Mit aktueller Pala-Firmware laufen Buch-Uploads mit 460800 statt 115200 Baud (`PALA:BAUD`). Klappt das nicht, überträgt der Sync von selbst mit normalem Tempo.
- **Protokoll**: Fortschritt und vollständige Ausgabe. Das Protokoll liegt zusätzlich unter `~/Library/Logs/PalaSync.log`.

## Leseplanet
Er steht im Fenster rechts neben dem Regal, gezeichnet mit den farbigen Bildern von [feedbackplanet](https://github.com/philippheldt/feedbackplanet), und zeigt dieselben Gebäude, Pflanzen, Fundstücke und Schäden wie der Pala. Ohne Pala siehst du den zuletzt abgeholten Stand.
- Maus auf ein Gebäude: Buchtitel und Lesefortschritt
- Bei mehreren Welten blättern die Pfeile unten.

Der Sync-Status (`.pala_state.json`) liegt im Sync-Ordner. Dadurch sehen alle Macs denselben Stand. Den alten Status aus `tools/` übernimmt der Sync beim ersten Mal automatisch.

## Selbst bauen (optional)
```bash
git submodule update --init   # Bilder für den Leseplaneten
python3 -m pip install pyinstaller pyserial
./mac/build_app.sh        # -> mac/build/Pala-Sync.zip
```
