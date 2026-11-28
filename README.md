# Gnistlab

En berøringsstyrt partikkeldemo for ESP32-2432S028 (CYD). LovyanGFX håndterer
skjerm og berøring, og LVGL tegner grensesnittet.

- Trykk i feltet for et utbrudd, eller dra fingeren for et spor av gnister.
- Første knapp veksler mellom Aurora, Nova og Solar.
- **Popp!** lager et stort utbrudd i midten. **Pause** fryser animasjonen.

Åpne mappen i PlatformIO, eller bygg og last opp fra PlatformIO-terminalen.

```sh
pio run -e cyd -t upload
```
