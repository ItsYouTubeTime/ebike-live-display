import { ESPLoader, Transport } from "esptool-js";
import { ESP32S3ROM } from "esptool-js/lib/targets/esp32s3.js";
// SPDX-License-Identifier: Apache-2.0
// esptool-js 0.8.0 erbt diese Abfrage vom alten ESP32 und liest beim S3 eine
// ungueltige Adresse. Der Wert dient nur der Anzeige, also weglassen.
ESP32S3ROM.prototype.getChipRevision = undefined;
const TEXT = {
  de: {
    noPort: "Kein Gerät ausgewählt. Steckt das Display per USB-C am Computer? Das Kabel muss Daten übertragen, nicht nur laden.",
    busy: "Der Anschluss ist belegt. Schließe andere Programme oder Tabs, die auf das Display zugreifen, und versuche es noch einmal.",
    chip: "Das ist kein ESP32-S3. Bitte das Waveshare-Display auswählen.",
    failed: "Das hat nicht geklappt. Halte die BOOT-Taste, drücke kurz RESET, lass BOOT los und versuche es noch einmal.",
    connecting: "Verbinde …", erasing: "Lösche alles, das kann eine Minute dauern …", writing: "Übertrage …",
    done: "Fertig, die Software ist aufgespielt und geprüft.",
    browser: "Dieser Browser kann nicht auf USB-Geräte zugreifen. Bitte öffne die Datei in Google Chrome oder Microsoft Edge am Computer.",
  },
  en: {
    noPort: "No device selected. Is the display connected to the computer by USB-C? The cable must carry data, not just power.",
    busy: "The port is in use. Close other programs or tabs that access the display and try again.",
    chip: "This is not an ESP32-S3. Please select the Waveshare display.",
    failed: "That did not work. Hold the BOOT button, briefly press RESET, release BOOT and try again.",
    connecting: "Connecting …", erasing: "Erasing everything, this can take a minute …", writing: "Writing …",
    done: "Done. The software is installed and verified.",
    browser: "This browser cannot access USB devices. Please open the file in Google Chrome or Microsoft Edge on a computer.",
  },
};
const t = TEXT[document.documentElement.lang];
const $ = (id) => document.getElementById(id);
const log = (s) => { $("log").textContent += s + "\n"; };
const say = (s, cls = "") => { $("status").textContent = s; $("status").className = cls; };

async function firmware() {
  const bytes = Uint8Array.from(atob($("fw").textContent.trim()), (c) => c.charCodeAt(0));
  const out = new Response(new Blob([bytes]).stream().pipeThrough(new DecompressionStream("gzip")));
  return new Uint8Array(await out.arrayBuffer());
}

function explain(e) {
  const m = String((e && e.message) || e);
  if (/No port selected/i.test(m)) return t.noPort;
  if (/open serial port|already open/i.test(m)) return t.busy;
  if (/falscher Chip/.test(m)) return t.chip;
  return t.failed + " (" + m + ")";
}

async function install() {
  let transport;
  $("go").disabled = true;
  $("bar").hidden = true;
  $("next").hidden = true;
  $("log").textContent = "";
  try {
    const port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x303a }] });
    say(t.connecting);
    transport = new Transport(port, false);
    const loader = new ESPLoader({ transport, baudrate: 460800, terminal: { clean() {}, writeLine: log, write: log } });
    const chip = await loader.main();
    if (!/ESP32-S3/.test(chip)) throw new Error("falscher Chip: " + chip);
    const data = await firmware();
    const erase = $("erase").checked;
    say(erase ? t.erasing : t.writing);
    await loader.writeFlash({
      fileArray: [{ data, address: 0 }], flashSize: "keep", flashMode: "keep", flashFreq: "keep",
      eraseAll: erase, compress: true,
      reportProgress: (_i, done, total) => {
        const pct = Math.round((done / total) * 100);
        $("bar").hidden = false;
        $("bar").value = pct;
        say(t.writing + " " + pct + " %");
      },
    });
    await loader.after("hard_reset");
    say(t.done, "ok");
    $("next").hidden = false;
  } catch (e) {
    console.error(e);
    log(String((e && e.stack) || e));
    say(explain(e), "bad");
  } finally {
    try { if (transport) await transport.disconnect(); } catch (_) { /* Port ist schon zu */ }
    $("go").disabled = false;
  }
}

if ("serial" in navigator) $("go").addEventListener("click", install);
else { $("go").disabled = true; say(t.browser, "bad"); }
