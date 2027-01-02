# PALA One E-Reader — Custom Firmware (Heltec Wireless Paper V1.2)

Custom build of the PALA One E-Reader firmware for the **Heltec Wireless Paper (V1.2)** with a clean, solid **"PALA"** screensaver logo and several quality-of-life improvements over the stock firmware.

## What's inside

| File | Purpose |
|------|---------|
| `src/HeltecV1_2_Pala_One_2_0.ino` | Main firmware sketch |
| `boards/heltec_wireless_paper.json` | PlatformIO board definition |
| `lib/heltec-eink-modules/` | E-Ink display driver library (required) |
| `include/pala_one_sleep_black_icon_v4.h` | Optional embedded sleep-screen bitmap (not used by default) |
| `platformio.ini` | PlatformIO project configuration |
| `partitions.csv` | Partition table (SPIFFS/LittleFS aware) |

## Screensaver

The default sleep screen shows the **"PALA" wordmark in large, clean letters** (logisoso 58, centered), with the battery level drawn below it.

You can also upload your **own full-screen image** (`/sleep.bin`, 250×122, XBM layout, 3904 bytes, black = stored as `0`, background white):

- If `/sleep.bin` exists (≥ 3904 bytes) it is shown instead of the wordmark.
- Otherwise the built-in "PALA" wordmark is drawn.

The helper upload tool shows a "Sleep" target for this purpose (see `tools/` in the original firmware package).

## Changes vs. stock firmware

- **Battery percentage in the status bar** (6x10 font) next to the battery icon.
- **Screensaver battery indicator**: battery outline with percentage, plus a warning triangle and "Please charge!" when below 10%.
- **Custom screensaver image support** via `/sleep.bin` upload (was fixed default logo only).
- **Automatic chapter detection & navigation** (see below).
- **Library improvements**:
  - 12×12 book icon shown for book entries.
  - Virtual **"Books" folder** that aggregates all `.epub`/`.txt`/`.bin` books on the device into a single menu entry.
  - Long titles **scroll (marquee)** so the full name is readable.
- **Upload over USB (serial)**: books are pushed straight over the USB/serial connection; the device does **not** wait for a button press. Errors while uploading are reported only on the PC terminal.
- **Upload also over WiFi (web app)**: the reader serves a web page on its AP where you can drag & drop a book (or a sleep image, see `Upload → Sleep image` in the device menu).
- **English device messages** (UI consistent with the reviewer's language).
- **Faster boot**: CPU boosted to 240 MHz at start, throttled down dynamically when idle.
- **Serial at 115200** (matches the upload tool).
- Light-sleep idle throttling removed; device deep-sleeps properly (deep sleep still enabled).

## Uploading books (USB / serial)

The PC tool `pala_upload.py` (from `tools/` in the original firmware package) talks to the reader over the USB serial connection. It auto-detects the port and wakes the reader if it is in deep sleep.

```bash
# Upload a book. EPUB files are converted to text automatically.
python pala_upload.py book.epub
python pala_upload.py book.txt

# List all books on the reader (numbered)
python pala_upload.py list

# Delete a book by number (from "list") or by name / partial name
python pala_upload.py del 3
python pala_upload.py del "mybook.txt"

# Show firmware version, battery level, sleep timeout and book count
python pala_upload.py info
```

There is no confirmation dialog on the reader during uploads; the progress is shown by the CLI tool. Use Python 3. On some systems you may need to run it with the PlatformIO python:

```bash
~/path/to/platformio/penv/bin/python pala_upload.py list
```

> If `pala` (or `pala_upload.py`) is on your PATH you can also call it as `pala list`, `pala del 2`, `pala info`, etc.

## Automatic chapters

The reader scans every book for chapter-like headings while it is opened, and caches the result so navigation is instant on later openings.

### How chapters are detected

A line is treated as a chapter heading when it is short (≤ 60 characters) and matches any of:

- a pure **number** line, e.g. `12` or `12:` (_shown as "Kapitel 12"_)
- a **Roman numeral**, e.g. `III` or `IV.`
- an explicit prefix: `Kapitel`, `Chapter`, `Teil`, `Part`, `Abschnitt`, `Akt`, `Stück`, `Prolog`, `Epilog`, `Einleitung`, `Vorspiel`/`Proem`
- a **separator** line of `***`, `---`, `===`, `___` or `~~~` (≥ 3 characters)
- a short **ALL-CAPS** line (e.g. `THE HUNT BEGINS`)

The first line of the file (usually the book title/author) is never treated as a chapter.

If a book has no detected headings, the Chapters screen simply says "No chapters".

### Using chapters

> Note: the chapter list is currently **not reachable** from the reader (triple-click now opens the Books list, see *Controls* below). Detection and caching still run.

The Chapters list (when opened) works like this:

- **short click** – next chapter
- **double click** – previous chapter
- **long click** – jump to the selected chapter

The selected entry scrolls to stay centered; up to six entries are visible at once.

## Controls

On the screen, dots stand for clicks and a bar for holding: ● = 1x, ●● = 2x, ●●● = 3x, ▬ = long click.

| Where | Short click | Double click | Long click | Triple click |
|---|---|---|---|---|
| Reader | next page | previous page | save page as quote | → Books list (current book selected) |
| Reader, 4 clicks | look at the reading planet (see below) | | | |
| Books list | next entry | open book | delete book (asks first) | → Home |
| Home | next entry | open entry | – | – |
| Apps | next entry | open app | – | → Home |
| Bible reading plan | next entry | read the day | in a month: skip a week | back |
| Reading planet | next page / turn | look closer / back | lock screen: planet/standard | → Apps |
| Pig: playing | roll | bank the pot | new game (asks first) | keep the game → Apps |
| Confirm dialog | switch option | choose selected option | cancel | cancel |

Paging past the last page of a book asks whether the finished book should be deleted ("Behalten" is preselected). The confirm dialog cancels itself after 30 s without input. Deletes requested by the PC tool (`pala_upload.py del`, sync) run immediately without a dialog.

### Bible reading plan

A text file called `Bibelleseplan <year>.txt`, such as `Bibelleseplan 2027.txt`, is always at the top of the Books list and has its own icon. Every day starts with its date in German on a line of its own ("Donnerstag, 14. Januar"), followed by the passage and its text.

- **Opening it** shows today and the missed days of the last week. "Alle Tage" leads to every other day, month by month; holding skips a week there.
- **Ticking off:** after the last page of a day comes a box, one click ticks the day off.
- **Building site:** the plan has its own one, which grows with the ticks. Every seventh tick brings a find. After 1, 3 and 7 missed days the building gets more dilapidated; each tick repairs one missed day, and 7 are always enough.
- **Date:** comes from the computer with every sync (`PALA:DATE`). If it isn't known (empty battery), the plan goes on after the last tick and nothing decays.

### Reading planet

Home → **Apps** → **Leseplanet**. Artwork and idea come from [feedbackplanet](https://github.com/philippheldt/feedbackplanet). **Every book is a building site** on your planet, and six books fill a world.

- **New book:** after about five pages the Pala offers three of 60 buildings and landmarks to choose from. Buildings you don't have yet come first.
- **Growing:** the site grows with the progress in the book, in nine steps: five building stages, three trees and a bush. When a plant is due, you can pick it from three proposals.
- **Reading is never interrupted:** news only shows up as a short line in place of the progress bar, for one page. After that a tiny house next to the bar reminds you. **Four quick clicks** show everything new, whenever you like; without news they show the building site. If you never look, the planet grows anyway: what is still open at the next step gets the first proposal. Only the last page of a book shows the planet by itself.
- **New worlds:** with the seventh book the next world opens, and you choose what it is: green, winter, desert, sea, moon or night. After finishing a book the whole planet is shown.
- **Finds:** every 80 to 120 pages a surprise turns up, from a cat to a stork. There are 24 (12 common, 8 rare, 4 very rare), collected in an album; up to three stay on the site of the book.
- **Daily goal:** the first 10 pages of the day extend the series of days. Every seventh day in a row brings an extra find, at least a rare one. The Pala has no calendar: a new day starts 18 hours after the first reading of the last one, and after 48 hours the series starts again.
- **Buttons while choosing:** short click = next, double click = take it, triple click = later (in the app, until the next step). **Long click** on a building site while reading excludes the text for good, e.g. a reading plan (deleting and uploading it again resets this).
- **Decay:** if you don't read anything for 3, 6 or 10 days, unfinished buildings fall into disrepair step by step. Reading 8 pages in any book renovates all buildings by one step; until a building is repaired it doesn't grow. Reading several books in parallel is fine: as long as you read any of them, none decays. Finished buildings never decay. The lock screen wakes up briefly to show each new step. After an empty battery the days are counted from zero.
- **Articles don't count:** texts below 60,000 characters get no building site and are not counted as finished books (`PLANET_MIN_BOOK_BYTES`).
- **In the app:** short click leads through your worlds, the album and the statistics (progress, reading time, estimated time left, totals). Double click on a world shows its building sites up close (short click turns, double click goes back), long click switches between the planet and the standard lock screen.
- **Lock screen:** the planet is the lock screen from the start. If you don't want that, long click in the app brings back the standard one (your own `/sleep.bin` or the logo). It shows the site of the last read book, its title and a fine progress bar (plus a note when the battery is below 10 %). Your own sleep image is only shown when the planet is switched off.
- The sky fills up with everything you build, one star per finished book of that world. Finished buildings stay when their book is deleted; deleting an unfinished book also removes its building site and frees the place. There is room for 100 books; only a factory reset clears the planets.
- Reading time: a page counts when it is turned forward after at least 3 s; at most 5 min per page are counted. The time left is based on your own pace in that book and appears after 3 min of reading.
- The sprites in `include/pala_planet_assets.h` are generated by `tools/planet_assets.py` from the linked repository `tools/feedbackplanet` (`git submodule update --init` first). The 20 extra landmarks are drawn by `tools/planet_landmarks.py`, 20 more buildings and the finds by `tools/planet_fantasy.py` (run `planet_landmarks.py` for both). Saved planets refer to buildings and finds by position, so only append new ones; the pictures in `tools/planet_landmarks/` also fit into feedbackplanet itself.

### Pig

Home → **Apps** → **Pig**. Dice game for 2–4 players passing the device around, or one player against the Pala. Roll as often as you like and collect points in the pot, then bank them. A 1 empties the pot and ends the turn; first to 100 wins. The header always names the player whose turn it is, so just hand the device on. A running game survives both leaving the app and deep sleep.

## Prerequisites

- [PlatformIO Core](https://platformio.org/) (tested with the `espressif32` platform).
- Python 3 for PlatformIO.
- The original `pala_upload.py` tool from the firmware package (EPUB conversion + upload).

## Build & flash

```bash
cd "Heltec V1.2/HeltecV1_2_Pala_One_Screensaver_Solid"
pio run -t upload
```

Notes:

- The board definition is included locally (`boards/`), so no custom board install is needed.
- `upload_port` / `monitor_port` are preset to `/dev/ttyUSB0`; adjust in `platformio.ini` if your device is on another port.

## Regenerating the sleep-screen bitmap

If you want to embed a different built-in screensaver, replace the `drawXBitmap` fallback inside `drawSleepScreen()` with the content of `include/pala_one_sleep_black_icon_v4.h` (black = `1` bit convention; the canvas is cleared to white with `fillScreen(0)`).

Tip: preferred runtime logo rendering uses `u8g2_font_logisoso58_tf` (full Latin glyph range; `logisoso62/78/92` are numbers-only in this build).

## Uploading books

Use the PC tool from the original release (`tools/pala_upload.py`):

```bash
python pala_upload.py list          # list books on device
python pala_upload.py upload ebook.epub   # convert + upload
python pala_upload.py info          # show battery/sleep/books
```

Books are stored in LittleFS; the library menu refreshes on boot.

## Known limitations

- The `include/pala_one_sleep_black_icon_v4.h` is only a reference asset in this variant; it is **not** included by the source (the default is the text-based wordmark).
- Removing the `.pio` directory is safe (regenerated on first build).