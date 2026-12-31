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
- **Aussehen**: Farben, Schriften (Poppins, Luckiest Guy; Lizenzen in `mac/fonts`) und Bäume stammen aus feedbackplanet. Ein Stern unter einem Buch heißt: fertig gelesen.
- **Zitate**: suchen, kopieren, mit Notizen versehen, bearbeiten (Doppelklick) und löschen. Sie liegen als Markdown im Ordner `Notes`. Der Sync hängt neue Zitate an und lässt deine Änderungen stehen.
- Das Buch-Symbol in der Menüleiste zeigt den Status und dasselbe Menü. Bei voller Menüleiste kann es hinter der Notch verschwinden. Ein gefülltes Buch heißt: Pala ist verbunden.
- **Automatisch beim Anstecken**: Sobald der Pala per USB erkannt wird, startet der Sync.
- **Synchronisieren** startet den Sync von Hand.
- **Ordner** (unten rechts): Ist `~/pCloud Drive/books-articles` vorhanden, wird dieser Ordner automatisch genommen.
- **Beschädigte Bücher**: Mit alter Firmware übertragene Bücher haben fehlende Leerzeichen („neueBotschaft“). Der Sync erkennt sie an der Länge und ersetzt den Text. Lesestand, Lesezeichen und Bauplatz bleiben. Dafür braucht der Pala die Firmware mit dem Befehl `PALA:REP`.
- **Protokoll**: Fortschritt und vollständige Ausgabe. Das Protokoll liegt zusätzlich unter `~/Library/Logs/PalaSync.log`.

## Leseplanet
Beim Öffnen der App und solange der Pala angesteckt ist, schwebt dein Leseplanet klein oben rechts auf dem Schreibtisch, gezeichnet mit den farbigen Bildern von [feedbackplanet](https://github.com/philippheldt/feedbackplanet). Er zeigt dieselben Gebäude, Pflanzen, Fundstücke und Schäden wie der Pala. Was hinter ihm liegt, ist weichgezeichnet, damit er sich abhebt. Ohne Pala siehst du den zuletzt abgeholten Stand.
- Maus auf ein Gebäude: Buchtitel und Lesefortschritt
- Ziehen verschiebt den Planeten, × oder Esc schließt ihn. Bei mehreren Welten blättern die Pfeile unten.
- **Leseplanet** öffnet ihn wieder, **Planet beim Anstecken** schaltet das automatische Öffnen aus. Startet die App beim Anmelden, bleibt er zu.

Der Sync-Status (`.pala_state.json`) liegt im Sync-Ordner. Dadurch sehen alle Macs denselben Stand. Den alten Status aus `tools/` übernimmt der Sync beim ersten Mal automatisch.

## Selbst bauen (optional)
```bash
git submodule update --init   # Bilder für den Leseplaneten
python3 -m pip install pyinstaller pyserial
./mac/build_app.sh        # -> mac/build/Pala-Sync.zip
```
