# eBike Live Display

[Deutsch](README.de.md) · **English**

A home-built touch display for eBikes with the Bosch smart system. It runs on the Waveshare ESP32-S3-Touch-AMOLED-2.41 and shows live data over Bluetooth through the public Live Data Interface (LDI).

![Screens of the display](docs/images/screens-en.png)

> **Status: beta.** Screen, touch and demo mode have been tried on a real board with version 1.0. The current version was tested on a PC and in an emulator. **The connection to a real bike has not been tested yet.** Reports are welcome as [issues](../../issues).

## Features

- 17 values: speed, bike battery, rider power, cadence, trip, odometer, lights, clock and more
- Up to 8 pages with 7 layouts, edited directly on the display
- Follows the bike's light sensor to set the brightness
- Demo mode that works without a bike
- English and German, ten time zones
- No Wi-Fi, no cloud, no account

Assist level, range, motor power and navigation are not available, because the interface does not provide them. The display only reads data and cannot control the bike.

## What you need

- Waveshare ESP32-S3-Touch-AMOLED-2.41, **board V2 (Rev2.0)**. V1 has a different pinout and will not work.
- An eBike with the Bosch smart system, a control unit and software v19 or newer
- The eBike Flow app
- A computer with Chrome or Edge and a USB-C data cable
- Optional: a 3.7 V LiPo battery with protection circuit and a 2-pin MX1.25 plug

## Install

1. Open [`download/Install.html`](download/Install.html) and click the download icon (“Download raw file”) at the top right.
2. Open the downloaded file in Chrome or Edge and connect the display by USB-C.
3. Click **Install**.

The [guide](docs/guide.en.md) covers pairing, operation, the battery and troubleshooting.

## Build it yourself

You need [ESP-IDF 5.5.7](https://github.com/espressif/esp-idf/tree/v5.5.7).

```sh
git clone --depth 1 -b v9.3.0 https://github.com/lvgl/lvgl components/lvgl
export IDF_COMPONENT_MANAGER=0
idf.py -DDEFAULT_ENGLISH=1 build flash
```

Leave out `-DDEFAULT_ENGLISH=1` for German as the default language.

Tests and the PC simulation of the interface:

```sh
cmake -S test -B test/build -G Ninja && ninja -C test/build
cd test && mkdir -p out && ./build/core_test && ./build/sim en
```

| Folder | Content |
|---|---|
| `main/core` | Protocol, trip values, pages, languages (no hardware needed) |
| `main/ui` | Interface built with LVGL |
| `main/hw` | Screen, touch, battery, clock, Bluetooth |
| `download` | Ready-made installers and firmware, version 1.2.0 |
| `installer` | Builds the single-file installer |
| `test` | Tests and simulation |

Code comments are in German.

## Safety and legal

- Use at your own risk. There is no warranty, see [LICENSE](LICENSE).
- Mount the display securely, do not cover other controls, and change settings only while standing still. Follow the traffic rules of your country.
- LiPo batteries can catch fire if handled incorrectly. Read the notes in the [guide](docs/guide.en.md#battery).
- This is an unofficial hobby project. It is not affiliated with, endorsed or supported by Robert Bosch GmbH, Waveshare or Espressif. Bosch and eBike Flow are named only to describe compatibility. All trademarks belong to their owners.
- Use of the interface is subject to the [terms of Bosch eBike Systems](https://www.bosch-ebike.com/fileadmin/EBC/Service/Downloads/LiveData/20260501_LiveDataInterface_V1_28042026.pdf) (section 3). Bosch can change or close the interface at any time.
- The code was written with the help of an AI (Claude).

## License

[Apache License 2.0](LICENSE). The fonts are under the SIL Open Font License 1.1. All third-party licenses are in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt).

Thanks to [ha-bosch-ebike](https://github.com/Xunil99/ha-bosch-ebike) and [bosch-ldi](https://github.com/coloboxp/bosch-ldi), which served as references for the Bluetooth sequence.
