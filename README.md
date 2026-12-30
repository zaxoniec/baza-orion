# Baza Orion

Gra FPP w bazie kosmicznej na **Atari XL/XE (64 KB, PAL)** z cartridgem **A8PicoCart** (zwykły klon Raspberry Pi Pico, RP2040).
Pico liczy obraz 3D, a Atari wyświetla go w 50 klatkach na sekundę: 88×114 punktów, 16 jasności i 16 barw (GTIA, tryby 9 i 11).

*First-person shooter for a 64 KB PAL Atari XL/XE with an A8PicoCart. The RP2040 renders the 3D view, the Atari displays it at 50 fps.*

![Podgląd z emulatora](podglad.png)

## Uruchomienie

1. Wyjmij cartridge z Atari.
2. Przytrzymaj BOOTSEL i podłącz Pico do komputera przez USB.
3. Skopiuj `Orion_65XE_A8PicoCart.uf2` na dysk RPI-RP2.
4. Odłącz USB, włóż cartridge do Atari i włącz je.

**Nigdy nie podłączaj cartridge'a jednocześnie do USB i do Atari.**
Gra zastępuje firmware cartridge'a. Aby wrócić do poprzedniego, wgraj jego plik UF2.

## Sterowanie

| Klawisz | Działanie |
|---|---|
| strzałki | chodzenie i obrót; na ekranie tytułowym wybór poziomu trudności i sektora |
| SHIFT | do przodu, także podczas skrętu |
| SPACJA lub START | strzał, start gry |
| SELECT / OPTION | krok w lewo / w prawo |
| SELECT na ekranie tytułowym | rodzaj obrazu: XE / ZWYKŁY |
| M | mapa, liczba klatek i punkty |
| SELECT + OPTION (pół sekundy) | powrót do ekranu tytułowego |

Joystick w porcie 1 też działa. Bez klawiszy po chwili rusza demo.

## Obraz: XE czy ZWYKŁY

Niektóre Atari XE pokazują w trybach GTIA każdy bit 1 punktu z jasnością rejestru COLPF1. Obraz jest wtedy blady i w jasne paski.
W ustawieniu **XE** (domyślnym) gra dobiera kody punktów do takiego układu. Na innych komputerach lepszy może być obraz **ZWYKŁY**.

## Cel gry

W każdym z trzech sektorów znajdź niebieską kartę, potem czerwoną i dojdź do windy.
Roboty budzą się na dźwięk strzałów, a wybuch beczki niszczy te, które stoją blisko.

## Budowanie

Potrzebne: CMake, kompilator `arm-none-eabi-gcc` i [pico-sdk](https://github.com/raspberrypi/pico-sdk) 1.5.1.

```
export PICO_SDK_PATH=/sciezka/do/pico-sdk
cmake -S src -B build -DCMAKE_BUILD_TYPE=Release
make -C build
```

- `src/game.c` – silnik i gra
- `src/main.c` – obsługa szyny cartridge'a
- `src/gen.py` – generuje grafikę i mapy do `tab.h` (Python, numpy, Pillow)
- `src/boot.asx` – kod dla Atari (xasm); wynik to `boot.bin`
- `src/crt0_fast.S` – szybki start, żeby Atari znalazło cartridge od razu po włączeniu

## Podziękowania

- Obsługa szyny i układ wyprowadzeń według [A8PicoCart](https://github.com/robinhedwards/A8PicoCart) Robina Edwardsa.
- `crt0_fast.S` to zmieniony plik z pico-sdk (Raspberry Pi, licencja BSD-3-Clause).
- Kod, grafika i muzyka powstały z pomocą Claude (Anthropic).
