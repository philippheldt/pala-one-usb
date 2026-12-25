#!/usr/bin/env python3
"""Buch auf dem Pala per USB ersetzen und Lesestand + Lesezeichen behalten.

    python pala_replace.py <neue-datei.txt|.epub>            Buch ersetzen
    python pala_replace.py <neue-datei.txt|.epub> --show     nur Lesestand anzeigen
    python pala_replace.py --restore <sicherung.bin>         Sicherung zurückspielen

Der Lesestand liegt im NVS-Speicher des ESP32 (nicht im Dateisystem), und
PALA:DEL löscht ihn. Deshalb: NVS per esptool sichern, Buch löschen, neue
Version hochladen, NVS zurückschreiben. Eine neue Firmware ist nicht nötig.
"""
import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time

import pala_upload

# Must match HeltecV1_2_Pala_One_Screensaver_Solid/partitions.csv
NVS_OFFSET = 0x9000
NVS_SIZE = 0x5000
NVS_NAMESPACE = "ereader"
BACKUP_DIR = os.path.expanduser("~/.pala_backups")

_PAGE = 4096
_PAGE_STATES = (0xFFFFFFFE, 0xFFFFFFFC, 0xFFFFFFF8)  # active, full, freeing
_TYPE_U8, _TYPE_I32 = 0x01, 0x14


class ReplaceError(Exception):
    pass


def simplify(name):
    return re.sub(r"[\W_]", "", name).lower()


def book_key(path):
    """Same as prefKeyForBook() in the firmware (FNV-1a)."""
    h = 2166136261
    for b in path.encode("utf-8"):
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return f"b_{h:08x}"


def parse_nvs(image):
    """Return (namespace found, {key: int32}) for the reader's namespace."""
    entries = []
    for base in range(0, len(image) - _PAGE + 1, _PAGE):
        page = image[base:base + _PAGE]
        if struct.unpack_from("<I", page)[0] not in _PAGE_STATES:
            continue
        i = 0
        while i < 126:
            if (page[32 + i // 4] >> (2 * (i % 4))) & 3 != 2:  # not "written"
                i += 1
                continue
            e = page[64 + 32 * i:96 + 32 * i]
            key = e[8:24].split(b"\0")[0].decode("ascii", "replace")
            entries.append((e[0], e[1], key, e[24:32]))
            i += max(1, e[2])

    ns = next((d[0] for n, t, k, d in entries
               if n == 0 and t == _TYPE_U8 and k == NVS_NAMESPACE), None)
    if ns is None:
        return False, {}
    return True, {k: struct.unpack_from("<i", d)[0]
                  for n, t, k, d in entries if n == ns and t == _TYPE_I32}


def esptool_cmd():
    try:
        import esptool  # noqa: F401
        return [sys.executable, "-m", "esptool"]
    except ImportError:
        pass
    script = os.path.expanduser("~/.platformio/packages/tool-esptoolpy/esptool.py")
    if os.path.isfile(script):
        return [sys.executable, script]
    raise ReplaceError(f'esptool fehlt. Installieren mit:\n  "{sys.executable}" -m pip install esptool')


def run_esptool(port, *args):
    cmd = esptool_cmd() + ["--chip", "esp32s3", "--port", port, "--baud", "460800", *args]
    res = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if res.returncode != 0:
        raise ReplaceError("esptool ist fehlgeschlagen:\n" + res.stdout[-1500:])


def backup_nvs(port):
    os.makedirs(BACKUP_DIR, exist_ok=True)
    path = os.path.join(BACKUP_DIR, time.strftime("nvs_%Y%m%d_%H%M%S.bin"))
    run_esptool(port, "read_flash", hex(NVS_OFFSET), hex(NVS_SIZE), path)
    time.sleep(4)  # reader reboots
    return path


def read_backup(path):
    with open(path, "rb") as f:
        image = f.read()
    found, values = parse_nvs(image)
    if len(image) != NVS_SIZE or not found:
        raise ReplaceError("Der gelesene Speicher enthält keine Pala-Einstellungen. Abbruch.")
    return values


def restore_nvs(port, path):
    read_backup(path)  # never write anything that is not a valid image
    run_esptool(port, "write_flash", hex(NVS_OFFSET), path)


def device_name_for(new_file, books):
    """Return (name on device, is it currently there)."""
    base = os.path.basename(new_file)
    if base.lower().endswith(".epub"):
        base = base[:-5] + ".txt"
    elif not base.endswith(".txt"):
        base += ".txt"
    hits = [b for b in books if simplify(b) == simplify(base)]
    if len(hits) > 1:
        raise ReplaceError(f"Mehrere Bücher auf dem Pala passen zu '{base}'. Abbruch.")
    return (hits[0], True) if hits else (base, False)


def upload_as(port, new_file, device_name):
    """Upload under exactly the device's name: the reading position hangs on it."""
    with tempfile.TemporaryDirectory(prefix="pala_") as tmp:
        name = device_name
        if new_file.lower().endswith(".epub"):
            name = name[:-4] + ".epub"
        copy = os.path.join(tmp, name)
        shutil.copyfile(new_file, copy)
        for _ in range(3):
            if pala_upload.upload_book(port, copy) == 0:
                return True
            time.sleep(3)
    return False


def replace(port, new_file, show_only=False, assume_yes=False):
    if not os.path.isfile(new_file) or os.path.getsize(new_file) == 0:
        raise ReplaceError(f"Datei fehlt oder ist leer: {new_file}")
    esptool_cmd()  # fail early

    books = pala_upload.fetch_books(port)
    if not isinstance(books, list):
        raise ReplaceError("Konnte die Bücherliste nicht lesen.")
    name, present = device_name_for(new_file, books)

    print("Sichere den Lesestand ...")
    backup = backup_nvs(port)
    print(f"Sicherung: {backup}")
    page = read_backup(backup).get(book_key("/books/" + name) + "_p")
    if page is None:
        listing = "\n".join("  " + b for b in books)
        raise ReplaceError(
            f"Kein Lesestand für '{name}' im Hauptordner gefunden, nichts geändert.\n"
            "Heißt die neue Datei wie das Buch auf dem Pala? Liegt es dort in einem Unterordner?\n"
            f"Bücher auf dem Pala:\n{listing}")

    print(f"\nBuch:      {name}\nLesestand: Seite {page + 1}\n")
    if show_only:
        return 0
    if not assume_yes and input("Stimmt die Seite? Buch jetzt ersetzen? [j/N] ").strip().lower() not in ("j", "ja", "y"):
        print("Abgebrochen, nichts geändert.")
        return 1

    # Missing but with a saved position: an earlier run stopped after deleting.
    if present and pala_upload.delete_book(port, name) != 0:
        raise ReplaceError("Das alte Buch konnte nicht gelöscht werden.")
    uploaded = False
    try:
        uploaded = upload_as(port, new_file, name)
    finally:
        print("Schreibe den Lesestand zurück ...")
        try:
            restore_nvs(port, backup)
        except ReplaceError as e:
            raise ReplaceError(f"{e}\n\nDer Lesestand ist gesichert. Zurückspielen mit:\n"
                               f'  pala_replace.py --restore "{backup}"')
    if not uploaded:
        raise ReplaceError("Upload fehlgeschlagen, der Lesestand ist aber noch da.\n"
                           "Diesen Befehl einfach nochmal starten. Vorher NICHT synchronisieren.")
    print(f"\nFertig: '{name}' ist ersetzt, Lesestand Seite {page + 1}.")
    return 0


def main():
    p = argparse.ArgumentParser(description="Buch auf dem Pala ersetzen, Lesestand behalten")
    p.add_argument("file", nargs="?", help="neue Version (.txt/.epub), gleicher Name wie auf dem Pala")
    p.add_argument("--show", action="store_true", help="nur den Lesestand anzeigen")
    p.add_argument("--yes", action="store_true", help="ohne Rückfrage ersetzen")
    p.add_argument("--restore", metavar="BIN", help="gesicherten Lesestand zurückspielen")
    p.add_argument("--port", help="serieller Port (Standard: automatisch)")
    a = p.parse_args()
    if not a.file and not a.restore:
        p.error("Datei oder --restore angeben")
    port = a.port or pala_upload.find_port()
    if not port:
        print("Kein Pala über USB gefunden.")
        return 2
    try:
        if a.restore:
            restore_nvs(port, a.restore)
            print("Lesestand zurückgespielt.")
            return 0
        return replace(port, a.file, a.show, a.yes)
    except (ReplaceError, OSError) as e:
        print(f"\n{e}")
        return 1


if __name__ == "__main__":
    sys.exit(main())
