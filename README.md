# Glass Tic-Tac-Toe

Animowane kółko-krzyżyk napisane w C++ pod Visual Studio Code. Gra używa
raylib, czyli renderowania GPU przez OpenGL, i generuje efekty dźwiękowe
proceduralnie w runtime. Nie ma muzyki ani assetów do pobierania poza zależnością
raylib obsługiwaną przez CMake.

## Funkcje

- szklane, półprzezroczyste panele UI,
- animowane tło, poświaty, pulsowanie pól i konfetti po wygranej,
- płynne animacje znaków X/O oraz podświetlenie na hover,
- efekty dźwiękowe kliknięcia, hovera, ruchu CPU, błędu, remisu i wygranej,
- tryb przeciwko CPU oraz lokalny tryb dla dwóch graczy,
- konfiguracja VS Code: build task, run task i debug launch.

## Wymagania

- CMake 3.24+,
- kompilator C++20 (taski VS Code używają `g++`),
- Visual Studio Code z rozszerzeniami C/C++ i CMake Tools,
- na Linuksie typowe biblioteki OpenGL/X11/audio wymagane przez raylib.

## Uruchomienie w VS Code

1. Otwórz folder repozytorium w Visual Studio Code.
2. Uruchom task `CMake: build`.
3. Uruchom task `Run Glass Tic-Tac-Toe` albo debug configuration
   `Debug Glass Tic-Tac-Toe`.

## Uruchomienie z terminala

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++
cmake --build build --parallel
./build/glass_tictactoe
```

## Sterowanie

- LPM: wykonaj ruch,
- `R`: reset,
- `M`: przełącz tryb CPU / dwóch graczy,
- `S`: włącz lub wyłącz efekty dźwiękowe.
