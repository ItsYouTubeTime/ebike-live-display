# Anleitung

[English](guide.en.md) · [Zurück zur Übersicht](../README.de.md)

## Aufspielen

1. Prüfe die Platine: Auf der V2 steht „Rev2.0“.
2. Öffne [`Installieren.html`](../download/Installieren.html), klicke auf das Download-Symbol („Download raw file“) und öffne die geladene Datei in Chrome oder Edge am Computer.
3. Schließe das Display mit einem USB-C-Datenkabel an.
4. Klicke auf „Installieren“ und wähle „USB JTAG/serial debug unit“.
5. Lass das Kabel stecken, bis „Fertig“ erscheint. Bleibt das Display dunkel, drücke einmal RESET.

Beim Aktualisieren bleiben Seiten und Tour erhalten, solange „Vorher alles löschen“ aus ist. Verbindet sich das Rad danach nicht mehr, entferne das Display in der App und kopple neu.

Lässt sich das Display nicht verbinden, halte BOOT, drücke kurz RESET und lass BOOT los. Versuche es dann noch einmal.

## Ohne Rad ausprobieren

Wische ganz nach links bis zu den Einstellungen und schalte „Demo ohne Rad“ ein. Die Demo verändert deine Tour nicht.

## Rad koppeln

1. Rad einschalten und mit der eBike Flow App verbinden. Die Rad-Software muss v19 oder neuer sein.
2. Demo ausschalten und in den Einstellungen des Displays „Rad koppeln“ antippen. Das Display ist jetzt 5 Minuten lang koppelbar.
3. In der App in den Einstellungen des Rads unter Komponenten ein neues Gerät hinzufügen, Zubehör wählen und „Rad Display“ bestätigen.
4. Oben erscheint „Verbunden“. Danach verbindet sich das Display von selbst, sobald das Rad an ist.

Kopple am besten zu Hause, denn das vorgegebene Verfahren arbeitet ohne PIN. Es kann immer nur ein Zubehör diese Schnittstelle nutzen.

## Bedienung

| Aktion | So geht es |
|---|---|
| Seite wechseln | Wischen oder kurz PWR drücken |
| Feld ändern | Feld gedrückt halten und einen Wert wählen |
| Aufteilung und Reihenfolge ändern | Feld gedrückt halten, dann „Seite“ antippen |
| Seite anlegen oder löschen | Feld gedrückt halten, dann „Seite“ antippen |
| Tour zurücksetzen | Einstellungen, zweimal antippen |
| Sprache und Zeitzone | Einstellungen, ganz unten |
| Ein- und ausschalten | PWR etwa zwei Sekunden halten |

Ohne Rad und ohne Berührung schaltet sich das Display nach 10 Minuten aus. Die Zeit ist einstellbar.

## Akku

- Geeignet ist ein LiPo mit 3,7 V, Schutzschaltung und 2-poligem MX1.25-Stecker, zum Beispiel mit 2000 mAh.
- **Miss die Polung vor dem Anstecken.** Laut Schaltplan der V2 ist Pin 1 Plus und Pin 2 Minus. Die Kabelfarben sind je nach Anbieter vertauscht.
- Geladen wird über USB-C. Lade nicht unter 0 °C, nicht unbeaufsichtigt und nie einen beschädigten oder aufgeblähten Akku.
- Ohne Akku läuft das Display am USB-Kabel oder an einer Powerbank. Die Akkuanzeige stimmt dann nicht.

## Fehlersuche

| Anzeige oder Problem | Ursache und Lösung |
|---|---|
| Kein Gerät bei der Installation | Kabel überträgt keine Daten, oder BOOT und RESET wie oben beschrieben nutzen |
| Bleibt bei „Warte auf Kopplung“ | Rad-Software zu alt, oder die App sucht noch nicht nach Zubehör |
| Wechselt zwischen „Verbinde“ und „Warte auf Kopplung“ | Kopplung bricht ab. Eintrag in der App entfernen und neu koppeln |
| „–“ in einem Feld | Das Rad sendet diesen Wert nicht |
| Uhrzeit fehlt | Sie kommt vom Rad und erscheint nach der ersten Verbindung |
| Bild steht auf dem Kopf | In den Einstellungen „Bild um 180° drehen“ |

## Verkaufen oder verlieren

Vor einem Verkauf in den Einstellungen „Kopplungen löschen“ antippen. Bei Verlust das Display in der eBike Flow App entfernen. Der Speicher ist nicht verschlüsselt: Wer das Gerät in der Hand hat, kann Bluetooth-Schlüssel und Tourdaten auslesen.
