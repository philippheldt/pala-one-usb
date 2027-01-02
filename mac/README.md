# Pala Sync (Mac-App)

Kleine Mac-App, die einen Ordner (z. B. in pCloud Drive) mit dem Pala One synchronisiert. Unter der Haube läuft dasselbe Python-Skript wie bisher (`tools/sync_books.py`). Es ist in die App eingebaut, du musst also kein Python installieren.

## Installation
1. Bei GitHub unter **Actions → Mac App** den neuesten erfolgreichen Lauf öffnen und unten das Artefakt **Pala-Sync** laden. Das Artefakt ist eine ZIP-Datei, in der eine zweite ZIP liegt. Beide entpacken.
2. `Pala Sync.app` nach **Programme** ziehen. Von dort funktioniert auch „Beim Anmelden starten“ zuverlässig.
3. Erster Start: Die App ist nicht von Apple notariell beglaubigt. Doppelklick → macOS blockiert. Dann **Systemeinstellungen → Datenschutz & Sicherheit → „Trotzdem öffnen“**. Das ist nur einmal pro Mac nötig.
   Alternativ im Terminal: `xattr -dr com.apple.quarantine "/Applications/Pala Sync.app"`

## Bedienung
- **Das Fenster** hat drei Bereiche, umschaltbar oben in der Mitte: **Auf dem Pala**, **Gelesen** und **Zitate**. Status, **Synchronisieren** und die Einstellungen sind immer zu sehen. Ein Klick auf das Planeten-Symbol im Dock öffnet es. Ohne Pala siehst du den zuletzt abgeholten Stand.
- **Auf dem Pala**: Bücher und Artikel (Texte unter 60 KB, rund 10.000 Wörter) mit Lesefortschritt, daneben der Leseplanet. Artikel bekommen dort kein Haus. Die Zahl auf einem Buch sind seine Zitate, ein Klick zeigt sie. Den Fortschritt aller Bücher kennt erst die aktuelle Pala-Firmware, vorher nur den der Bücher auf dem Leseplaneten.
- **Gelesen**: alle gelesenen Bücher mit Statistik, nach Jahr oder nach Autor. Das Lesedatum ist der erste Sync, bei dem ein Buch auf 100 % steht oder nicht mehr auf dem Pala ist. Was beim allerersten Sync schon fertig war, steht unter „Ohne Datum“. **Buch hinzufügen** ist für Bücher, die nie auf dem Pala waren.
- **Liste importieren**: liest die Datei, die Goodreads unter *My Books → Import and export* erstellt, oder die einer App mit demselben Format. Übernommen werden nur gelesene Bücher. Vorhandene werden ergänzt, nichts wird überschrieben.
- **Bearbeiten**: Titel, Autor, Seiten, Buch oder Artikel, Lesedatum und Titelbild jedes Buchs. Deine Werte überschreibt kein Sync. Ohne das Häkchen bei „Gelesen“ zählt ein Buch nicht mehr, zum Beispiel wenn du es abgebrochen hast.
- **Zusammenführen**: macht aus zwei Exemplaren eines Buchs eines, mit allen Zitaten. Die Dateien in `Notes` bleiben dabei unverändert, **Wieder trennen** macht es rückgängig.
- **Titelbilder und Autoren**: Aus EPUBs nimmt der Sync das enthaltene Bild und den Autor. Für andere Bücher sucht die App bei Apple Books und Open Library nach genau diesem Titel und sendet dabei nur Titel, Autor und ISBN. **Titelbilder suchen** schaltet das aus. Bei „Titelbild ändern“ wählst du eine andere Ausgabe oder ein eigenes Bild.
- **Dateien im Sync-Ordner**: Löschst du ein Buch am Pala, kommt seine Datei in den Ordner `Gelesen`. Was darin liegt, geht nicht auf den Pala; zum erneuten Lesen zurück in den Sync-Ordner legen. Die Leseliste ist `.pala_history.json`, die Bilder liegen in `.pala_covers`.
- **Aussehen**: Farben und Schrift (Poppins; Lizenz in `mac/fonts`) stammen aus feedbackplanet. Ein Stern unter einem Buch heißt: fertig gelesen.
- **Zitate**: suchen, kopieren, mit Notizen versehen, bearbeiten (Doppelklick) und löschen. Sie liegen als Markdown im Ordner `Notes`. Der Sync hängt neue Zitate an und lässt deine Änderungen stehen.
- **Artikel holen**: ein eingebauter Browser. Melde dich einmal bei deinen Seiten an, öffne einen Artikel und klicke auf **Artikel übernehmen**. Sein Text kommt ohne Menüs und Werbung als TXT in den Sync-Ordner. Ist nur der Anfang lesbar, sagt die App das und legt nichts ab. Die Anmeldungen bleiben auf dem Mac. Den Text findet [Readability](https://github.com/mozilla/readability) von Mozilla (Apache-Lizenz 2.0).
- **Artikel aus Instapaper**: Unter **Artikel holen** den privaten RSS-Link deiner Liste einfügen. Dann holt jeder Sync zuerst die neuen, nicht archivierten Artikel, höchstens 15 auf einmal und nur, solange weniger als 70 Texte im Sync-Ordner liegen (der Pala zeigt höchstens 80). Jeder Artikel kommt nur einmal, auch wenn du ihn später löschst. Was sich nicht von selbst holen lässt, steht in der Liste. Der Stand liegt in `.pala_articles.json` im Sync-Ordner, der Link nur auf dem Mac.
- Das Buch-Symbol in der Menüleiste zeigt den Status und dasselbe Menü. Bei voller Menüleiste kann es hinter der Notch verschwinden. Ein gefülltes Buch heißt: Pala ist verbunden.
- **Automatisch beim Anstecken**: Sobald der Pala per USB erkannt wird, startet der Sync.
- **Fenster beim Anstecken öffnen**: holt das Fenster nach vorn, sobald der Pala angesteckt wird. Die App, in der du gerade schreibst, behält die Tastatur.
- **Synchronisieren** startet den Sync von Hand.
- **Ordner** (unten rechts): Ist `~/pCloud Drive/books-articles` vorhanden, wird dieser Ordner automatisch genommen.
- **Beschädigte Bücher**: Mit alter Firmware übertragene Bücher haben fehlende Leerzeichen („neueBotschaft“). Der Sync erkennt sie an der Länge und ersetzt den Text. Lesestand, Lesezeichen und Bauplatz bleiben. Dafür braucht der Pala die Firmware mit dem Befehl `PALA:REP`.
- **Bibelleseplan**: Eine Datei `Bibelleseplan 2027.txt` im Sync-Ordner kommt als Ganzes auf den Pala und bleibt dort; ändert sie sich, wird nur der Text ersetzt, die Häkchen bleiben. Jeder Sync überträgt auch das Datum. Aufbau der Datei: siehe Anleitung der Firmware.
- **Tempo**: Mit aktueller Pala-Firmware laufen Buch-Uploads mit 460800 statt 115200 Baud (`PALA:BAUD`). Klappt das nicht, überträgt der Sync von selbst mit normalem Tempo.
- **Protokoll**: Fortschritt und vollständige Ausgabe. Das Protokoll liegt zusätzlich unter `~/Library/Logs/PalaSync.log`.

## Leseplanet
Er steht unter „Auf dem Pala“ rechts neben den Büchern, gezeichnet mit den farbigen Bildern von [feedbackplanet](https://github.com/philippheldt/feedbackplanet), und zeigt dieselben Gebäude, Pflanzen, Fundstücke und Schäden wie der Pala. Ohne Pala siehst du den zuletzt abgeholten Stand.
- Maus auf ein Gebäude: Buchtitel und Lesefortschritt
- Bei mehreren Welten blättern die Pfeile unten.

### Als Widget auf dem iPhone
**Aufs iPhone** unter dem Planeten führt durch die Einrichtung. Du brauchst den Public Folder von pCloud und die kostenlose App [Scriptable](https://scriptable.app).
1. Den Public Folder wählen. Die App legt dort `leseplanet.json` ab, mit dem Bild des Planeten und den Titeln der Bücher, die du gerade liest.
2. Den direkten Link dieser Datei oder ihres Ordners aus pCloud einfügen und prüfen lassen.
3. Das Skript kopieren, in Scriptable als neues Skript einfügen und im Widget auswählen.

Nach jedem Sync schreibt die App die Datei neu, wenn sich etwas geändert hat. Wann das iPhone sie holt, entscheidet iOS, meist innerhalb einer Stunde. Wer den Link kennt, kann Planet und Titel sehen.

Der Sync-Status (`.pala_state.json`) liegt im Sync-Ordner. Dadurch sehen alle Macs denselben Stand. Den alten Status aus `tools/` übernimmt der Sync beim ersten Mal automatisch.

## Selbst bauen (optional)
```bash
git submodule update --init   # Bilder für den Leseplaneten
python3 -m pip install pyinstaller pyserial
./mac/build_app.sh        # -> mac/build/Pala-Sync.zip
```
