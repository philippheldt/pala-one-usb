# pala-one-usb

Custom firmware and tools for the PALA One e-reader.

- [Firmware](HeltecV1_2_Pala_One_Screensaver_Solid/README.md) ([Deutsch](HeltecV1_2_Pala_One_Screensaver_Solid/README_DE.md)): USB and WiFi upload, reading planet, Pig
- [Mac app](mac/README.md): menu bar sync

## feedbackplanet × PALA One

The reading planet brings [feedbackplanet](https://github.com/philippheldt/feedbackplanet) to e-paper: every book becomes a building on your own planet, and the planet is your lock screen.

![The same planet in feedbackplanet and on the PALA One](docs/feedbackplanet.png)

The artwork comes straight from that repository, linked here as [`tools/feedbackplanet`](tools). [`tools/planet_assets.py`](tools/planet_assets.py) turns it into 1-bit sprites for the 250 × 122 px display. New buildings and finds drawn in the same style are in [`tools/planet_landmarks`](tools/planet_landmarks).
