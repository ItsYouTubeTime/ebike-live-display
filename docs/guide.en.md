# Guide

[Deutsch](anleitung.de.md) · [Back to overview](../README.md)

## Install

1. Check the board: V2 is marked “Rev2.0”.
2. Open [`Install.html`](../download/Install.html), click the download icon (“Download raw file”) and open the downloaded file in Chrome or Edge on a computer.
3. Connect the display with a USB-C data cable.
4. Click “Install” and select “USB JTAG/serial debug unit”.
5. Leave the cable plugged in until it says “Done”. If the display stays dark, press RESET once.

Updates keep your pages and trip as long as “Erase everything first” is off. If the bike no longer connects afterwards, remove the display in the app and pair again.

If the display cannot be reached, hold BOOT, briefly press RESET and release BOOT. Then try again.

## Try it without a bike

Swipe left to the last page, the settings, and turn on “Demo without bike”. The demo does not change your trip.

## Pair your bike

1. Switch the bike on and connect it to the eBike Flow app. The bike software must be v19 or newer.
2. Turn the demo off and tap “Pair bike” in the settings of the display. It can now be paired for 5 minutes.
3. In the app, open the settings of your bike, go to Components, add a new device, choose Accessories and confirm “Bike Display”.
4. “Connected” appears at the top. From then on the display connects by itself as soon as the bike is on.

Pair at home if you can, because the required method works without a PIN. Only one accessory can use this interface at a time.

## How to use it

| Action | How |
|---|---|
| Change page | Swipe or briefly press PWR |
| Change a field | Hold the field and pick a value |
| Change layout and order | Hold a field, then tap “Page” |
| Add or delete a page | Hold a field, then tap “Page” |
| Reset the trip | Settings, tap twice |
| Language and time zone | Settings, at the bottom |
| Switch on and off | Hold PWR for about two seconds |

Without a bike and without touch, the display switches off after 10 minutes. You can change this time.

## Battery

- Use a 3.7 V LiPo with protection circuit and a 2-pin MX1.25 plug, for example with 2000 mAh.
- **Measure the polarity before plugging it in.** According to the V2 schematic, pin 1 is positive and pin 2 is negative. Wire colors are swapped on some batteries.
- It charges over USB-C. Do not charge below 0 °C or unattended, and never charge a damaged or swollen battery.
- Without a battery the display runs from a USB cable or power bank. The battery reading is then wrong.

## Troubleshooting

| Message or problem | Cause and fix |
|---|---|
| No device during installation | The cable carries no data, or use BOOT and RESET as described above |
| Stays at “Ready to pair” | Bike software too old, or the app is not searching for accessories yet |
| Switches between “Connecting” and “Ready to pair” | Pairing fails. Remove the entry in the app and pair again |
| “–” in a field | The bike does not send this value |
| No time shown | It comes from the bike and appears after the first connection |
| Picture is upside down | “Rotate by 180°” in the settings |

## Selling or losing it

Before selling, tap “Delete pairings” in the settings. If you lose it, remove the display in the eBike Flow app. The memory is not encrypted: anyone holding the device can read the Bluetooth key and trip data.
