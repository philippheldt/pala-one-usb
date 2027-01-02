#!/usr/bin/env python3
import os
import sys
import glob
import re
import json
import tempfile
import argparse
import posixpath
import urllib.parse
import xml.etree.ElementTree as ET
import zipfile
from datetime import datetime
import pala_planet
import pala_upload

DEFAULT_SOURCE_DIR = os.path.expanduser("~/pCloud Drive/books-articles")
SOURCE_DIR = DEFAULT_SOURCE_DIR
NOTES_DIR = os.path.join(SOURCE_DIR, "Notes")
# The sync state lives in the sync folder itself, so every Mac (and the
# Mac app as well as this script) sees the same state via pCloud.
STATE_FILE = os.path.join(SOURCE_DIR, ".pala_state.json")
# Books read to the end and covers for the Mac app, in the sync folder as well
HISTORY_FILE = ".pala_history.json"
COVER_DIR = ".pala_covers"
# Books deleted on the Pala are moved here. What is in it doesn't go onto the Pala.
READ_DIR = "Gelesen"
# Older versions kept the state next to this script.
LEGACY_STATE_FILES = [
    os.path.join(os.path.dirname(os.path.abspath(__file__)), ".pala_state.json"),
    os.path.expanduser("~/pCloud Drive/pala-usb-tool/tools/.pala_state.json"),
]

# Machine-readable progress for the Mac app (enabled with --events).
EVENTS = False
STATS = {"uploaded": 0, "upload_failed": 0, "deleted_local": 0, "deleted_pala": 0, "quotes": 0, "repaired": 0}


def emit(event, **data):
    if EVENTS:
        print("@@PALA " + json.dumps(dict(event=event, **data), ensure_ascii=True), flush=True)


def configure(source_dir):
    global SOURCE_DIR, NOTES_DIR, STATE_FILE
    SOURCE_DIR = os.path.abspath(os.path.expanduser(source_dir))
    NOTES_DIR = os.path.join(SOURCE_DIR, "Notes")
    STATE_FILE = os.path.join(SOURCE_DIR, ".pala_state.json")

def simplify_name(name):
    return re.sub(r'[^a-zA-Z0-9]', '', name).lower()

def clean_and_merge_quotes(page_quotes):
    """
    Sortiert Zitate nach Seitenzahlen, fügt aufeinanderfolgende Seiten zusammen,
    bereinigt Zeilenumbrüche und schneidet unvollständige Rand-Sätze strikt ab.
    """
    if not page_quotes:
        return []

    # 1. Nach Seitenzahl sortieren
    sorted_quotes = sorted(page_quotes, key=lambda x: int(x[0]))

    merged_groups = []
    current_group = []

    # 2. Zusammenhängende Seiten gruppieren (z. B. Seite 3 und 4)
    for page_num_str, text in sorted_quotes:
        p_num = int(page_num_str)
        if not current_group:
            current_group.append((p_num, text))
        else:
            last_p = current_group[-1][0]
            if p_num == last_p + 1:
                current_group.append((p_num, text))
            elif p_num == last_p:
                pass
            else:
                merged_groups.append(current_group)
                current_group = [(p_num, text)]
    if current_group:
        merged_groups.append(current_group)

    final_quotes = []

    # 3. Gruppen verarbeiten
    for group in merged_groups:
        start_page = group[0][0]
        end_page = group[-1][0]

        page_label = f"Seite {start_page}" if start_page == end_page else f"Seiten {start_page}–{end_page}"

        # 3a. Umbrüche innerhalb von Sätzen säubern
        raw_combined = " ".join([t.strip() for _, t in group])
        combined_text = re.sub(r'\s+', ' ', raw_combined).strip()

        # 3b. Bei Einzelseiten (oder isolierten Blöcken) Randsätze strikt abschneiden:
        if len(group) == 1 and combined_text:
            # ERSTEN UNVOLLSTÄNDIGEN SATZ ABSCHNEIDEN:
            if not combined_text[0].isupper():
                first_punc = re.search(r'[\.\!\?]', combined_text)
                if first_punc:
                    combined_text = combined_text[first_punc.end():].strip()

            # LETZTEN UNVOLLSTÄNDIGEN SATZ ABSCHNEIDEN:
            last_punc = max(
                combined_text.rfind('.'),
                combined_text.rfind('!'),
                combined_text.rfind('?')
            )
            if last_punc != -1:
                combined_text = combined_text[:last_punc + 1].strip()

        clean_text = combined_text.strip()
        if clean_text:
            final_quotes.append((page_label, clean_text))

    return final_quotes

def generate_markdown_note(book_name, processed_quotes):
    """Generiert ein sauber strukturiertes Markdown-Dokument."""
    base_name = os.path.splitext(book_name)[0]
    display_title = base_name.replace('_', ' ').strip().title()
    sync_date = datetime.now().strftime("%d.%m.%Y um %H:%M Uhr")

    lines = [
        f"# 📝 Zitate: {display_title}",
        f"**Quelle:** `{book_name}`  ",
        f"**Zuletzt aktualisiert:** {sync_date}  ",
        f"**Anzahl Zitate:** {len(processed_quotes)}",
        "\n---",
        "\n## 📌 Wichtige Zitate\n"
    ]

    for page_label, quote_text in processed_quotes:
        lines.append(f"> \"{quote_text}\"")
        lines.append(f"*({page_label})*\n")

    return "\n".join(lines)

PAGE_LINE_RE = re.compile(r'^\*\((?:Seiten|Seite)\s*([0-9]+)', re.M)
COUNT_LINE_RE = re.compile(r'^\*\*Anzahl Zitate:\*\*.*$', re.M)
DATE_LINE_RE = re.compile(r'^\*\*Zuletzt aktualisiert:\*\*.*$', re.M)


def render_quote_block(page_label, quote_text):
    return f'> "{quote_text}"\n*({page_label})*\n'


def append_quotes_to_note(md_path, book_name, raw_new_quotes):
    """Hängt neue Zitate an die Notiz an, ohne Bestehendes zu verändern.
    Nur die Kopfzeilen "Zuletzt aktualisiert" und "Anzahl Zitate" werden
    aktualisiert. Gibt die Zahl der angehängten Zitate zurück."""
    processed = clean_and_merge_quotes(raw_new_quotes)

    if os.path.exists(md_path):
        with open(md_path, "r", encoding="utf-8") as f:
            content = f.read()
    else:
        content = generate_markdown_note(book_name, []).rstrip("\n") + "\n"

    existing_pages = {int(p) for p in PAGE_LINE_RE.findall(content)}
    new_blocks = []
    for page_label, quote_text in processed:
        first = re.search(r"[0-9]+", page_label)
        # Die Seitenzahl allein reicht nicht: Mit anderer Schriftgröße steht dort anderer Text
        if first and int(first.group(0)) in existing_pages and quote_text in content:
            continue  # schon als Zitat vorhanden
        new_blocks.append(render_quote_block(page_label, quote_text))

    if not new_blocks:
        return 0

    content = content.rstrip("\n") + "\n\n" + "\n".join(new_blocks)

    total = len(PAGE_LINE_RE.findall(content))
    sync_date = datetime.now().strftime("%d.%m.%Y um %H:%M Uhr")
    content = COUNT_LINE_RE.sub(lambda m: f"**Anzahl Zitate:** {total}", content, count=1)
    content = DATE_LINE_RE.sub(lambda m: f"**Zuletzt aktualisiert:** {sync_date}  ", content, count=1)

    tmp_path = md_path + ".tmp"
    with open(tmp_path, "w", encoding="utf-8") as f:
        f.write(content)
    os.replace(tmp_path, md_path)
    return len(new_blocks)


def clear_pala_log(port):
    """Befiehlt dem Pala über USB, die /.zitate_log.txt auf 0 Bytes zu leeren."""
    def attempt(ser, fast):
        ser.write(b"PALA:CLEAR_QUOTES\n")
        ser.flush()
        line = pala_upload.read_until(ser, ("PALA:OKCLEAR", "PALA:ERR:"), deadline=(5 if fast else 10))
        return True if line and "PALA:OKCLEAR" in line else False
    return pala_upload.run_with_wake(port, attempt)

def sync_quotes_log(port):
    """Liest Zitate aus, verknüpft sie mit bestehenden MD-Dateien und leert das Log auf dem Pala."""
    os.makedirs(NOTES_DIR, exist_ok=True)

    remote_log_path = "/.zitate_log.txt"
    temp_dir = tempfile.gettempdir()
    temp_log = os.path.join(temp_dir, "pala_zitate_temp.txt")

    if hasattr(pala_upload, 'download_book') and pala_upload.download_book(port, remote_log_path, temp_log):
        if os.path.exists(temp_log) and os.path.getsize(temp_log) > 0:
            print("\n--- ZITATE VERARBEITEN & MARKDOWN ERSTELLEN/ANHÄNGEN ---")

            with open(temp_log, "r", encoding="utf-8", errors="ignore") as tf:
                content = tf.read()

            raw_blocks = content.split("---BOOK_START---")
            new_quotes_by_book = {}

            for block in raw_blocks:
                if "---BOOK_END---" not in block:
                    continue

                book_match = re.search(r"BOOK:(.+)", block)
                page_match = re.search(r"PAGE:(.+)", block)
                content_match = re.search(r"CONTENT:\n([\s\S]+?)\n---BOOK_END---", block)

                if book_match and page_match and content_match:
                    book_name = book_match.group(1).strip()
                    page_num = page_match.group(1).strip()
                    quote_text = content_match.group(1).strip()

                    if book_name not in new_quotes_by_book:
                        new_quotes_by_book[book_name] = []

                    new_quotes_by_book[book_name].append((page_num, quote_text))

            # Für jedes Buch: neue Zitate an die bestehende Notiz ANHÄNGEN.
            # Die Datei wird nicht neu geschrieben, damit Notizen und
            # Bearbeitungen (Mac-App, Obsidian, ...) erhalten bleiben.
            for book_name, raw_new_quotes in new_quotes_by_book.items():
                base_name = os.path.splitext(book_name)[0]
                md_filename = f"Note_{base_name}.md"
                md_path = os.path.join(NOTES_DIR, md_filename)

                added = append_quotes_to_note(md_path, book_name, raw_new_quotes)
                if added:
                    print(f"✅ {added} Zitat(e) angehängt: Notes/{md_filename}")
                    STATS["quotes"] += added
                    emit("quotes", book=book_name, count=added, file=md_filename)
                else:
                    print(f"    Keine neuen Zitate für {book_name} (bereits vorhanden)")

            os.remove(temp_log)

            # 5. Datei auf dem Pala leeren (auf 0 Bytes zurücksetzen)
            print("🧹 Leere Zitate-Log auf dem Pala...")
            clear_pala_log(port)
        else:
            print("\n    (Keine neuen Zitate auf dem Pala vorhanden)")

def load_state():
    for path in [STATE_FILE] + LEGACY_STATE_FILES:
        if os.path.exists(path):
            try:
                with open(path, "r") as f:
                    state = set(json.load(f))
                if path != STATE_FILE:
                    print(f"   Übernehme bisherigen Sync-Status aus {path}")
                return state
            except Exception:
                pass
    return set()

def save_state(state_set):
    try:
        with open(STATE_FILE, "w") as f:
            json.dump(list(state_set), f)
    except Exception as e:
        print(f"Warnung: Status konnte nicht gespeichert werden: {e}")

import locale
import re
import os
import tempfile
from datetime import datetime

def truncate_txt_to_today(txt_path):
    """
    Sucht in einer existierenden .txt-Datei nach dem heutigen Datum
    (z.B. 'Donnerstag, 29. Oktober') und gibt den Pfad zu einer temporären
    Datei zurück, die nur den Text ab heute enthält.
    """
    try:
        for loc in ["de_DE.UTF-8", "de_DE", "deu_deu", ""]:
            try:
                locale.setlocale(locale.LC_TIME, loc)
                break
            except Exception:
                pass

        now = datetime.now()
        wochentag = now.strftime("%A")  # z. B. Donnerstag
        tag = str(now.day)              # z. B. 29
        monat = now.strftime("%B")      # z. B. Oktober

        pattern = re.compile(rf"{wochentag},\s+{tag}\.\s+{monat}", re.IGNORECASE)

        with open(txt_path, "r", encoding="utf-8", errors="ignore") as f:
            content = f.read()

        match = pattern.search(content)
        if match:
            print(f"   📅 Datum '{wochentag}, {tag}. {monat}' in .txt gefunden! Schneide alten Text ab...")
            truncated_content = content[match.start():].strip()

            # Temporäre Datei im Temp-Ordner anlegen
            temp_dir = tempfile.gettempdir()
            prep_path = os.path.join(temp_dir, "Bibel-fuer-heute.txt")

            with open(prep_path, "w", encoding="utf-8") as tf:
                tf.write(truncated_content)

            # Absoluten Pfad zurückgeben
            return os.path.abspath(prep_path)
        else:
            print(f"   ⚠️ Datum '{wochentag}, {tag}. {monat}' nicht in der .txt gefunden.")

    except Exception as e:
        print(f"   Fehler beim Kürzen der .txt-Datei: {e}")

    return os.path.abspath(txt_path)

def repair_books(port, local_files):
    """Replaces books whose text on the Pala isn't what it should be.

    Firmware before November 2026 lost the space at the end of some USB packets
    ("neueBotschaft"). Such books are a little shorter than the original. Reading
    position, bookmarks and building site stay.
    """
    sizes = pala_upload.fetch_sizes(port)
    if sizes is None:
        print("\n    (Beschädigte Bücher lassen sich erst mit der neuen Pala-Firmware reparieren)")
        return
    # What was repaired before isn't tried again and again
    done_file = os.path.join(SOURCE_DIR, ".pala_repaired.json")
    try:
        with open(done_file, "r") as f:
            done = dict(json.load(f))
    except Exception:
        done = {}

    print("\n--- PRÜFE BÜCHER AUF FEHLENDE LEERZEICHEN ---")
    intact = 0
    for name, size in sizes.items():
        key = simplify_name(name)
        if key not in local_files or "bibelfuerheute" in key or "bibelheute" in key:
            continue
        path = local_files[key][0]
        try:
            wanted = len(pala_upload.stored_text(pala_upload.book_bytes(path)))
        except Exception as e:
            print(f"    {os.path.basename(path)} nicht lesbar: {e}")
            continue
        # A very different size is another book or edition, not damage. A reading plan
        # may be corrected or completed during the year, its ticks stay.
        if size == wanted or done.get(key) == wanted:
            intact += 1
            continue
        if abs(size - wanted) > 64 + wanted // 50 and not is_plan(name):
            print(f"    Andere Fassung auf dem Pala, bleibt so: {name} ({size} statt {wanted} Bytes)")
            continue
        print(f"--> Repariere: {name} ({size} statt {wanted} Bytes)")
        emit("uploading", name=name)
        if pala_upload.upload_book(port, path, replace=name) != 0:
            print("    Reparatur nicht möglich, das alte Exemplar bleibt.")
            continue
        STATS["repaired"] += 1
        emit("repaired", name=name)
        done[key] = wanted
        try:
            with open(done_file, "w") as f:
                json.dump(done, f)
        except OSError as e:
            print(f"Warnung: {e}")
    print(f"    {intact} Bücher stimmen mit dem Original überein")


# Shorter texts are articles, as on the Pala (PLANET_MIN_BOOK_BYTES in the firmware)
ARTICLE_BYTES = 60000


def shelf(port, planet, names=None):
    """The books and articles on the Pala with their reading progress (None = unknown)."""
    found = pala_upload.fetch_shelf(port)
    if found is None:
        # Older firmware: only what the reading planet knows
        if names is None:
            names = pala_upload.fetch_books(port)
        found = [(n, None, None) for n in names] if isinstance(names, list) else []
    sites = [(simplify_name(s["title"]), s["permille"]) for s in planet["sites"]] if planet else []
    books = []
    for name, size, permille in found:
        key = simplify_name(os.path.splitext(name)[0])
        # Titles on the planet are cut off after 39 bytes
        site = max((p for t, p in sites if t and (t == key or (len(t) > 24 and key.startswith(t)))), default=None)
        if permille is None or site == 1000:
            permille = site
        books.append({"name": name, "permille": permille, "article": size is not None and size < ARTICLE_BYTES, "bytes": size})
    return books


def send_to_app(port, names=None):
    """Reading planet and shelf for the Mac app, also as the result. The sync never
    fails because of it."""
    if not EVENTS:
        return None, []
    planet = pala_planet.read_planet(port)
    if planet:
        emit("planet", planet=planet)
    books = []
    try:
        books = shelf(port, planet, names)
        emit("books", books=books)
    except Exception as e:
        print(f"Bücherregal konnte nicht gelesen werden: {e}")
    return planet, books


def is_plan(name):
    """A reading plan with all days of its year, "Bibelleseplan 2027.txt": the Pala opens
    the right day and ticks it off (planYear in the firmware)."""
    return re.search(r"bibelleseplan20\d\d", simplify_name(name)) is not None


def is_daily_bible(name):
    key = simplify_name(name)
    return "bibelfuerheute" in key or "bibelheute" in key


def book_key(name):
    """The same for a book as .epub, .txt and as the title of a note (bookKey in the Mac app)."""
    return simplify_name(re.sub(r"\.(txt|epub|md)$", "", os.path.basename(name), flags=re.I))


def load_history():
    """{"synced": True, "books": [{name, finished, article, bytes, hidden}],
    "info": {key: {title, author, pages, article, isbn, into}}}. The Mac app edits it as
    well: "info" has what the user changed and wins over everything automatic.
    None if the file can't be read: then it must not be overwritten."""
    path = os.path.join(SOURCE_DIR, HISTORY_FILE)
    if not os.path.exists(path):
        return {}
    try:
        with open(path, "r", encoding="utf-8") as f:
            history = json.load(f)
        ok = isinstance(history, dict) and isinstance(history.get("books", []), list) \
            and isinstance(history.get("info", {}), dict)
        return history if ok else None
    except Exception:
        return None


def update_history(planet, books, removed=()):
    """Keeps the books that were read to the end, with the day of the sync that
    saw them at 100 % or gone from the Pala for the first time.

    books: the shelf; removed: [(file name, bytes)] of books deleted on the Pala.
    What was finished before there was a history has no date (None): it isn't known.
    """
    history = load_history()
    if history is None:
        print("Warnung: Leseliste ist nicht lesbar und bleibt unverändert")
        return
    first = not history.get("synced")
    entries = history.get("books", [])
    before = len(entries)
    today = datetime.now().strftime("%Y-%m-%d")
    known = {book_key(e["name"]) for e in entries if isinstance(e, dict) and e.get("name")}

    def add(name, size, article, date):
        key = book_key(name)
        if not key or key in known or is_daily_bible(name) or is_plan(name):
            return
        known.add(key)
        entries.append({"name": name, "finished": date, "article": bool(article), "bytes": size})
        if date:
            print(f"    In die Leseliste eingetragen: {name}")

    finished_sites = [s["title"] for s in planet["sites"] if s["permille"] >= 1000] if planet else []

    for book in books:
        if (book["permille"] or 0) >= 1000:
            add(book["name"], book.get("bytes"), book["article"], None if first else today)
    for name, size in removed:
        add(name, size, size is not None and size < ARTICLE_BYTES, today)
    # Finished books of the reading planet that are no longer on the Pala
    names = [b["name"] for b in books] + [e["name"] for e in entries if isinstance(e, dict) and e.get("name")]
    for title in finished_sites:
        key = simplify_name(title)
        if key and not any(k == key or (len(key) > 24 and k.startswith(key)) for k in map(book_key, names)):
            add(title, None, False, None if first else today)

    if first or before != len(entries):
        save_history(dict(history, synced=True, books=entries))


def save_history(history):
    path = os.path.join(SOURCE_DIR, HISTORY_FILE)
    try:
        with open(path + ".tmp", "w", encoding="utf-8") as f:
            json.dump(history, f, ensure_ascii=False, indent=1)
        os.replace(path + ".tmp", path)
    except OSError as e:
        print(f"Warnung: Leseliste konnte nicht gespeichert werden: {e}")


def epub_details(path):
    """(author or None, (bytes, extension) of the cover or None) from an EPUB."""
    with zipfile.ZipFile(path) as z:
        container = ET.fromstring(z.read("META-INF/container.xml"))
        opf_path = next(e.get("full-path") for e in container.iter() if e.tag.endswith("}rootfile"))
        opf = ET.fromstring(z.read(opf_path))
        authors = [" ".join((e.text or "").split()) for e in opf.iter() if e.tag.endswith("}creator")]
        author = next((a for a in authors if a), None)
        if author and author.count(",") == 1:   # "Hesse, Hermann"
            author = " ".join(part.strip() for part in reversed(author.split(",")))
        items = [e for e in opf.iter() if e.tag.endswith("}item")]
        meta = {e.get("content") for e in opf.iter() if e.tag.endswith("}meta") and e.get("name") == "cover"}
        for item in sorted(items, key=lambda e: "cover-image" not in (e.get("properties") or "").split()):
            kind = {"image/jpeg": "jpg", "image/png": "png"}.get(item.get("media-type"))
            if kind and ("cover-image" in (item.get("properties") or "").split() or item.get("id") in meta):
                href = posixpath.join(posixpath.dirname(opf_path), urllib.parse.unquote(item.get("href")))
                try:
                    return author, (z.read(posixpath.normpath(href)), kind)
                except KeyError:
                    pass
    return author, None


def keep_epub_details():
    """Covers and authors from the EPUBs in the sync folder, as long as these are there."""
    folder = os.path.join(SOURCE_DIR, COVER_DIR)
    history = load_history()
    info = (history or {}).get("info", {})
    authors = {}
    for path in glob.glob(os.path.join(SOURCE_DIR, "**", "*.epub"), recursive=True):
        key = book_key(path)
        has_cover = bool(glob.glob(glob.escape(os.path.join(folder, key)) + ".*"))
        if has_cover and "author" in info.get(key, {}):
            continue
        try:
            author, cover = epub_details(path)
            if author and "author" not in info.get(key, {}):
                authors[key] = author
            if cover and not has_cover:
                os.makedirs(folder, exist_ok=True)
                with open(os.path.join(folder, f"{key}.{cover[1]}"), "wb") as f:
                    f.write(cover[0])
        except Exception as e:
            print(f"    Kein Titelbild aus {os.path.basename(path)}: {e}")
    history = load_history()   # the Mac app may have changed it in the meantime
    if authors and history is not None:
        for key, author in authors.items():
            history.setdefault("info", {}).setdefault(key, {}).setdefault("author", author)
        save_history(history)


def move_to_read(path):
    """Out of the sync folder's books, but not gone."""
    folder = os.path.join(SOURCE_DIR, READ_DIR)
    os.makedirs(folder, exist_ok=True)
    base, ext = os.path.splitext(os.path.basename(path))
    target, n = os.path.join(folder, base + ext), 2
    while os.path.exists(target):
        target, n = os.path.join(folder, f"{base} {n}{ext}"), n + 1
    os.rename(path, target)


def send_date(port):
    """The Pala has no calendar: its reading plan needs the date. Never raises."""
    try:
        if pala_upload.set_date(port):
            print("    Datum an den Pala übertragen")
    except Exception as e:
        print(f"    Datum nicht übertragen: {e}")


def run_planet(port=None):
    port = port or pala_upload.find_port()
    if not port:
        emit("error", message="Kein Pala über USB gefunden.")
        return 1
    send_date(port)   # before the planet is read, so that it is up to date
    emit("step", name="Bücher und Leseplanet abholen")
    planet, books = send_to_app(port)
    if os.path.isdir(SOURCE_DIR):
        keep_epub_details()
        update_history(planet, books)
    emit("done", **STATS)
    return 0


def run_sync(port=None):
    if not os.path.isdir(SOURCE_DIR):
        print(f"Sync-Ordner nicht gefunden: {SOURCE_DIR}")
        emit("error", message=f"Sync-Ordner nicht gefunden: {SOURCE_DIR}")
        return 1

    port = port or pala_upload.find_port()
    if not port:
        print("Kein Pala über USB gefunden. Bitte anschließen!")
        emit("error", message="Kein Pala über USB gefunden.")
        return 1

    send_date(port)

    # 1. Zitate verarbeiten & Pala Log leeren
    emit("step", name="Zitate abholen")
    sync_quotes_log(port)

    print("\n--> Lese aktuelle Dateien vom Pala...")
    emit("step", name="Bücherliste lesen")
    pala_books = pala_upload.fetch_books(port)
    if not isinstance(pala_books, list):
        # Never continue without a valid list: an empty list would make every
        # book look "read" and delete it from pCloud.
        print("Konnte die Bücherliste nicht vom Pala lesen. Abbruch.")
        emit("error", message="Konnte die Bücherliste nicht vom Pala lesen.")
        return 1

    pala_simple_set = set()
    for b in pala_books:
        pala_simple_set.add(simplify_name(b))
        pala_simple_set.add(simplify_name(os.path.basename(b)))

    emit("step", name="Bücher und Leseplanet abholen")
    planet, books = send_to_app(port, pala_books)
    keep_epub_details()

    # Older firmware cuts off long names. Such a book is still on the Pala: without
    # this it would look "read" and its original would be deleted from pCloud.
    cut_names = [simplify_name(b) for b in pala_books if not b.lower().endswith(".txt")]

    def on_pala(simple_name):
        return simple_name in pala_simple_set or any(c and simple_name.startswith(c) for c in cut_names)

    previous_pala_state = load_state()

    # 2. Lokale pCloud-Dateien scannen
    local_files = {}

    for filepath in glob.glob(os.path.join(SOURCE_DIR, "**", "*"), recursive=True):
        if not os.path.isfile(filepath):
            continue

        if "Notes" in filepath.split(os.sep):
            continue
        if os.path.relpath(filepath, SOURCE_DIR).split(os.sep)[0] == READ_DIR:
            continue

        ext = os.path.splitext(filepath)[1].lower()
        if ext not in ('.epub', '.txt', '.md'):
            continue

        rel_path = os.path.relpath(filepath, SOURCE_DIR)
        expected_name = rel_path[:-5] + ".txt" if rel_path.lower().endswith(".epub") else rel_path

        simple_full = simplify_name(expected_name)
        simple_base = simplify_name(os.path.basename(expected_name))

        local_files[simple_full] = (filepath, expected_name)
        local_files[simple_base] = (filepath, expected_name)

    # 3. AUTOMATISCHES LÖSCHEN IN PCLOUD (wenn auf Pala fertig gelesen/gelöscht):
    print("\n--- PRÜFE AUF AUF DEM PALA GELESENE / GELÖSCHTE BÜCHER ---")
    processed_removals = set()
    removed = []
    for simple_name in list(local_files.keys()):
        filepath, expected_name = local_files[simple_name]

        if filepath in processed_removals:
            continue

        # Bibel NIEMALS automatisch aus der pCloud löschen!
        if "bibelfuerheute" in simple_name or "bibelheute" in simple_name:
            continue

        if simple_name in previous_pala_state and not on_pala(simple_name):
            print(f"--> Fertig gelesen! Lege ab im Ordner „{READ_DIR}“: {os.path.basename(filepath)}")
            try:
                try:
                    size = len(pala_upload.stored_text(pala_upload.book_bytes(filepath)))
                except Exception:
                    size = None
                if os.path.exists(filepath):
                    move_to_read(filepath)
                removed.append((os.path.basename(filepath), size))
                processed_removals.add(filepath)
                STATS["deleted_local"] += 1
                emit("deleted_local", name=os.path.basename(filepath))
            except Exception as e:
                print(f"    Fehler beim Ablegen der pCloud-Datei: {e}")

    if EVENTS:
        update_history(planet, books, removed)

    # 4. LÖSCHEN AUF DEM PALA (wenn manuell aus pCloud gelöscht):
    print("\n--- PRÜFE AUF VOM MAC GELÖSCHTE BÜCHER ---")
    for remote_file in pala_books:
        if remote_file.endswith("zitate_log.txt") or remote_file.endswith(".zitate_log.txt"):
            continue

        if not remote_file.lower().endswith(".txt"):
            print(f"    Name zu lang für die Firmware auf dem Pala, bleibt unverändert: {remote_file}")
            continue

        simple_remote = simplify_name(remote_file)
        simple_remote_base = simplify_name(os.path.basename(remote_file))

        if simple_remote not in local_files and simple_remote_base not in local_files:
            print(f"--> Lösche vom Pala (in pCloud entfernt): {remote_file}")
            if pala_upload.delete_book(port, remote_file) == 0:
                STATS["deleted_pala"] += 1
                emit("deleted_pala", name=remote_file)

    # 5. HOCHLADEN NEUER BÜCHER & TÄGLICHES BIBEL-UPDATE:
    print("\n--- PRÜFE AUF NEUE BÜCHER & BIBEL-UPDATES ---")
    current_pala_state = set()
    uploaded_paths = set()

    for simple_key, (local_path, expected_name) in local_files.items():
        if local_path in uploaded_paths or local_path in processed_removals:
            # just deleted from pCloud because it was read on the Pala
            continue
        uploaded_paths.add(local_path)

        simple_full = simplify_name(expected_name)
        simple_base = simplify_name(os.path.basename(expected_name))

        is_daily_bible = "bibelfuerheute" in simple_base or "bibelheute" in simple_base

        if is_daily_bible:
            print(f"📖 Verarbeite Tages-Bibel aus pCloud: {os.path.basename(local_path)}")

            # 1. Text ab dem heutigen Datum kürzen
            upload_src = truncate_txt_to_today(local_path)

            # 2. Alte Bibel auf dem Pala löschen (resettet den Lesestand auf Seite 1)
            pala_upload.delete_book(port, expected_name)

            # 3. Gekürzten Text neu hochladen
            print(f"--> Übertrage tagesaktuelle Bibel auf Pala: {os.path.basename(upload_src)}")
            emit("uploading", name=os.path.basename(expected_name))
            pala_upload.upload_book(port, upload_src)

        else:
            if not on_pala(simple_full) and not on_pala(simple_base):
                print(f"--> Übertrage neu auf Pala: {os.path.basename(local_path)}")
                emit("uploading", name=os.path.basename(local_path))
                if pala_upload.upload_book(port, local_path) == 0:
                    STATS["uploaded"] += 1
                    emit("uploaded", name=os.path.basename(local_path))
                else:
                    STATS["upload_failed"] += 1
                    emit("upload_failed", name=os.path.basename(local_path))
            else:
                print(f"    Bereits auf Pala: {os.path.basename(local_path)}")

        current_pala_state.add(simple_full)
        current_pala_state.add(simple_base)

    save_state(current_pala_state)
    repair_books(port, {k: v for k, v in local_files.items() if v[0] not in processed_removals})

    if STATS["deleted_pala"] + STATS["uploaded"] + STATS["repaired"] > 0:
        send_to_app(port)
    send_date(port)   # once more: a restart of the Pala during the sync would have lost it

    print("\nSpiegelung erfolgreich beendet!")
    emit("done", **STATS)
    return 0


def main():
    global EVENTS
    parser = argparse.ArgumentParser(description="Pala One: pCloud-Ordner mit dem Pala synchronisieren")
    parser.add_argument("--source", default=DEFAULT_SOURCE_DIR, help="Sync-Ordner (Standard: ~/pCloud Drive/books-articles)")
    parser.add_argument("--port", help="Serieller Port (Standard: automatisch)")
    parser.add_argument("--events", action="store_true", help="Maschinenlesbare Fortschrittszeilen ausgeben (für die Mac-App)")
    parser.add_argument("--planet", action="store_true", help="Nur Bücherliste und Leseplanet abholen, nichts synchronisieren (für die Mac-App)")
    args = parser.parse_args()

    try:
        sys.stdout.reconfigure(line_buffering=True)
    except Exception:
        pass

    EVENTS = args.events
    configure(args.source)
    try:
        return run_planet(args.port) if args.planet else run_sync(args.port)
    except Exception as e:
        print(f"Fehler: {e}")
        emit("error", message=str(e))
        return 1


if __name__ == "__main__":
    sys.exit(main())