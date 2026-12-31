#!/usr/bin/env python3
"""Read the reading planet from the Pala over USB.

The reader keeps it in /planet.bin (PlanetHeader, PlanetExtra, PlanetSite[] in the
firmware). The numbers of buildings, plants and finds are positions in the lists of
tools/planet_assets.py; mac/planet/planet-data.js has the same lists for the Mac app.
"""
import json
import struct
import sys
import time

import pala_upload

PLANET_FILE = "/planet.bin"
MAGIC = 0x33544C50          # "PLT3"
HEADER = struct.Struct("<IHH")
EXTRA = struct.Struct("<IHHHHBBBB41s7s17s3x")
SITE = struct.Struct("<IHBB4B40sBBBBH4BBB")
WORLD_SITES = 6
OPEN = 255                  # not chosen yet
# What a book adds while it is read: S = building stage, g = greenery
UNITS = "SgSgSgSgS"


def parse(data):
    """The planet as a dict, or None if the data isn't a complete planet."""
    if len(data) < HEADER.size + EXTRA.size:
        return None
    magic, count, last = HEADER.unpack_from(data)
    if magic != MAGIC or len(data) != HEADER.size + EXTRA.size + count * SITE.size:
        return None
    extra = EXTRA.unpack_from(data, HEADER.size)
    finds, worlds = extra[9], extra[11]
    sites = []
    for i in range(count):
        s = SITE.unpack_from(data, HEADER.size + EXTRA.size + i * SITE.size)
        permille, building, green, damage, built = min(s[1], 1000), s[2], s[4:8], s[9], s[18]
        units = 1 + permille * (len(UNITS) - 1) // 1000
        if damage and built:
            units = min(units, built)
        sites.append({
            "title": s[8].split(b"\0")[0].decode("utf-8", errors="ignore"),
            "permille": permille,
            "building": None if building == OPEN else building,
            "stage": UNITS[:units].count("S"),
            "green": [None if g == OPEN else g for g in green],   # tree left, right, between, bush
            "damage": min(damage, 3),
            "finds": [f - 1 for f in s[14:17] if f],
        })
    used = max(1, (count + WORLD_SITES - 1) // WORLD_SITES)
    return {
        "worlds": [0 if w == OPEN else w for w in worlds[:used]],
        "sites": sites,
        "last": last if last < count else 0,
        "finds": sum(1 for f in finds if f),
    }


def read_file(port, path):
    """Bytes of a file on the reader, False if it doesn't exist, None without an answer."""
    start, end = b"PALA:READ:START\r\n", b"\nPALA:READ:END"

    def attempt(ser, fast):
        ser.write(f"PALA:READ:{path}\n".encode())
        ser.flush()
        got = b""
        deadline = time.time() + (6 if fast else 15)
        while time.time() < deadline:
            got += ser.read(max(1, ser.in_waiting))
            if start in got:
                body = got.split(start, 1)[1]
                if end in body:
                    return body[:body.rindex(end)]
            elif b"PALA:ERR:File not found" in got:
                return False
        return None

    result = pala_upload.run_with_wake(port, attempt)
    return result if isinstance(result, bytes) or result is False else None


def read_planet(port):
    """The planet, or None (no planet yet, other firmware, no answer). Never raises."""
    try:
        data = read_file(port, PLANET_FILE)
        return parse(data) if data else None
    except Exception as e:
        print(f"Planet konnte nicht gelesen werden: {e}")
        return None


if __name__ == "__main__":
    found = pala_upload.find_port()
    planet = read_planet(found) if found else None
    if planet is None:
        sys.exit("Kein Leseplanet gefunden.")
    print(json.dumps(planet, ensure_ascii=False, indent=2))
