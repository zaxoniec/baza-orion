# Raytracer

Raytracing w czasie rzeczywistym na **Atari XL/XE (64 KB, PAL)** z cartridgem **A8PicoCart** (RP2040).
Pico liczy kule, odbicia i cienie, a Atari wyświetla obraz w 50 klatkach na sekundę.

*Real-time ray tracing on a 64 KB PAL Atari XL/XE: the RP2040 in the A8PicoCart traces the picture, the Atari displays it at 50 fps.*

![Podgląd z emulatora](podglad.png)

## Uruchomienie

Wgraj `Raytracer_65XE_A8PicoCart.uf2` tak samo jak grę: przytrzymaj BOOTSEL, podłącz Pico do komputera i skopiuj plik na dysk RPI-RP2.
Program zastępuje firmware cartridge'a. **Nigdy nie podłączaj cartridge'a jednocześnie do USB i do Atari.**

## Sterowanie

Po włączeniu pokaz działa sam.

| Klawisz | Działanie |
|---|---|
| strzałki | kamera |
| OPTION / SELECT | więcej / mniej kul (1–7) |
| START | powrót do pokazu, a podczas pokazu pauza |
| SPACJA | przeplatanie linii: ukrywa poziome paski, może lekko migotać |

Dolna linia pokazuje liczbę klatek na sekundę, czas liczenia klatki i zegar Pico.

## Budowanie

```
export PICO_SDK_PATH=/sciezka/do/pico-sdk
cmake -S raytracer/src -B build-raytracer -DCMAKE_BUILD_TYPE=Release
make -C build-raytracer
```

Potrzebne to samo co do gry: CMake, `arm-none-eabi-gcc` i pico-sdk 1.5.1.
