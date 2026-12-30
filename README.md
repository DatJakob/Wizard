# Wizard Scorepad (CYD)

Digitaler **"Block der Wahrheit"** für das Kartenspiel **Wizard** auf dem Cheap Yellow Display (ESP32 + ST7789 320x240 + XPT2046 Touch).

## Funktionen

- **Authentisches Block-Layout**: Spieler-Spalten mit getrennter Punkte- (links) und Ansage-Zelle (rechts), Zebra-Zeilen und 4-stufiger Grau-Schattierung am linken Rand (Runden 1–10, 11–12, 13–15, 16–20).
- **3 bis 6 Spieler**: Automatische Rundenanzahl (`60 / Spieler`: 20, 15, 12 oder 10 Runden) und farblich markierter Geber (`*`).
- **Schnelle Eingabe per Einzeltipp**: Adaptive Zahlen-Buttons (`0..Runde`) für Ansagen und Stiche mit automatischem Weiterspringen zum nächsten Spieler.
- **Live-Prüfung**:
  - Optionale Hausregel **`Summe != R`** (sperrt die verbotene Zahl beim letzten Ansagenden).
  - Live-Vorschau für Treffer (grün) / Fehler (rot) und Punkte-Delta beim Eintragen der Stiche.
  - Automatische Rest-Hervorhebung, wenn nur noch ein Spieler offen ist.
- **Korrektur jederzeit**: Tippe auf eine beliebige abgeschlossene Runde im Block, um Ansagen oder Stiche nachträglich zu korrigieren — alle Folgerunden werden sofort neu berechnet.
- **Deutsche QWERTZ-Tastatur**: Große Tasten zum schnellen Eingeben von Spielernamen (bis 8 Zeichen, inkl. `123`-Modus).
- **Rangliste & Endergebnis**: Sortiert nach Punkten und Treffern mit geteilten Plätzen bei Gleichstand.
- **Persistenz (NVS)**: Aktuelles Spiel, Spielernamen, Regel-Optionen und Display-Helligkeit bleiben nach dem Ausschalten gespeichert.

## Hardware

Getestet mit dem CYD (ST7789 SPI + XPT2046 Touch):

- Display: ST7789, 320x240 Landscape (`TFT_BL = 21`, `TFT_CS = 15`, `TFT_DC = 2`, `MOSI = 13`, `MISO = 12`, `SCLK = 14`)
- Touch: XPT2046 auf HSPI (`CLK = 25`, `MOSI = 32`, `MISO = 39`, `CS = 33`, `IRQ = 36`)
- Pinout & Kalibrierung: `include/Setup501_ST7789.h`

## Build & Upload (PlatformIO)

```powershell
pio run
pio run -t upload --upload-port COM3
pio device monitor -b 115200
```
