# eBike Live Display

**Deutsch** · [English](README.md)

Ein selbst gebautes Touch-Display für eBikes mit dem Bosch Smart System. Es läuft auf dem Waveshare ESP32-S3-Touch-AMOLED-2.41 und zeigt Live-Daten per Bluetooth über das öffentliche Live Data Interface (LDI).

![Seiten des Displays](docs/images/screens-de.png)

> **Status: Beta.** Bild, Touch und Demo wurden mit Version 1.0 auf einem echten Board ausprobiert. Die aktuelle Version wurde am PC und im Emulator getestet. **Die Verbindung mit einem echten Rad ist noch nicht getestet.** Rückmeldungen gern als [Issue](../../issues).

## Funktionen

- 17 Werte: Tempo, Rad-Akku, Fahrerleistung, Trittfrequenz, Tour, Kilometerstand, Licht, Uhrzeit und mehr
- Bis zu 8 Seiten mit 7 Aufteilungen, direkt am Display änderbar
- Helligkeit nach dem Lichtsensor des Rads
- Demo ohne Rad
- Deutsch und Englisch, zehn Zeitzonen
- Kein WLAN, keine Cloud, kein Konto

Unterstützungsstufe, Reichweite, Motorleistung und Navigation fehlen, weil die Schnittstelle sie nicht liefert. Das Display liest nur Daten und kann das Rad nicht steuern.

## Was du brauchst

- Waveshare ESP32-S3-Touch-AMOLED-2.41, **Platine V2 (Rev2.0)**. V1 hat eine andere Pinbelegung und funktioniert nicht.
- Ein eBike mit Bosch Smart System, Bedieneinheit und Software v19 oder neuer
- Die eBike Flow App
- Einen Computer mit Chrome oder Edge und ein USB-C-Datenkabel
- Optional: einen 3,7-V-LiPo-Akku mit Schutzschaltung und 2-poligem MX1.25-Stecker

## Installieren

1. [`download/Installieren.html`](download/Installieren.html) öffnen und oben rechts auf das Download-Symbol („Download raw file“) klicken.
2. Die heruntergeladene Datei in Chrome oder Edge öffnen und das Display per USB-C anschließen.
3. Auf **Installieren** klicken.

Die [Anleitung](docs/anleitung.de.md) erklärt Kopplung, Bedienung, Akku und Fehlersuche.

## Selbst bauen

Du brauchst [ESP-IDF 5.5.7](https://github.com/espressif/esp-idf/tree/v5.5.7).

```sh
git clone --depth 1 -b v9.3.0 https://github.com/lvgl/lvgl components/lvgl
export IDF_COMPONENT_MANAGER=0
idf.py build flash
```

Mit `-DDEFAULT_ENGLISH=1` ist Englisch voreingestellt.

Tests und PC-Simulation der Oberfläche:

```sh
cmake -S test -B test/build -G Ninja && ninja -C test/build
cd test && mkdir -p out && ./build/core_test && ./build/sim
```

| Ordner | Inhalt |
|---|---|
| `main/core` | Protokoll, Tourwerte, Seiten, Sprachen (ohne Hardware) |
| `main/ui` | Oberfläche mit LVGL |
| `main/hw` | Bildschirm, Touch, Akku, Uhr, Bluetooth |
| `download` | Fertige Installationsdateien und Firmware, Version 1.2.0 |
| `installer` | Baut die Installationsseite |
| `test` | Tests und Simulation |

## Sicherheit und Rechtliches

- Nutzung auf eigene Verantwortung und ohne Gewähr, siehe [LICENSE](LICENSE).
- Befestige das Display sicher, verdecke keine Bedienelemente und ändere Einstellungen nur im Stand. Beachte die Verkehrsregeln deines Landes.
- LiPo-Akkus können bei falschem Umgang brennen. Lies die Hinweise in der [Anleitung](docs/anleitung.de.md#akku).
- Dies ist ein inoffizielles Hobbyprojekt. Es steht in keiner Verbindung zu Robert Bosch GmbH, Waveshare oder Espressif und wird von ihnen weder unterstützt noch empfohlen. Bosch und eBike Flow werden nur genannt, um die Kompatibilität zu beschreiben. Alle Marken gehören ihren Inhabern.
- Für die Schnittstelle gelten die [Nutzungsbedingungen von Bosch eBike Systems](https://www.bosch-ebike.com/fileadmin/EBC/Service/Downloads/LiveData/20260501_LiveDataInterface_V1_28042026.pdf) (Abschnitt 3). Bosch kann die Schnittstelle jederzeit ändern oder schließen.
- Der Code entstand mit Hilfe einer KI (Claude).

## Lizenz

[Apache License 2.0](LICENSE). Die Schriften stehen unter der SIL Open Font License 1.1. Alle Drittlizenzen stehen in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt).

Danke an [ha-bosch-ebike](https://github.com/Xunil99/ha-bosch-ebike) und [bosch-ldi](https://github.com/coloboxp/bosch-ldi), die als Vorlage für den Bluetooth-Ablauf dienten.
