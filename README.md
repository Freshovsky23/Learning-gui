# QuizApp (Learning-gui)

[Polski](#wersja-polska) | [English](#english-version)

---

## Wersja polska

**QuizApp** to wieloplatformowa aplikacja do tworzenia, zarządzania i rozwiązywania quizów oraz fiszek, działająca na systemach **Windows (Desktop)**, **Linux** oraz **Android (ARM64 / x86_64)**. Projekt został zbudowany w architekturze klient–serwer (C++17 / Qt 6 + FastAPI + PostgreSQL 16) z obsługą trybu offline, zdjęć zakodowanych w Base64, importu CSV oraz zestawem testów jednostkowych.

### Główne funkcjonalności
- **Pełny CRUD testów i pytań:** tworzenie, edycja i usuwanie testów oraz pytań (jednokrotnego wyboru, wielokrotnego wyboru oraz **pytań otwartych** z wpisywaniem odpowiedzi) z opcjonalnym zdjęciem i wyjaśnieniem.
- **Tryb Quizu oraz tryb Fiszek:**
  - automatyczne losowanie kolejności pytań i odpowiedzi (`std::shuffle`),
  - blokada przypadkowego wyjścia klawiszem `Esc` (okno potwierdzenia),
  - natychmiastowy feedback dla pytań otwartych i zamkniętych oraz tryb nauki za pomocą fiszek.
- **Wyszukiwanie, filtrowanie i sortowanie:** dynamiczne filtrowanie po kategorii, wyszukiwanie po frazie oraz sortowanie listy testów (po tytule lub liczbie pytań).
- **Tryb offline (Local Cache):** automatyczne zapisywanie pobranych testów do lokalnego pliku `tests_cache.json` (`QStandardPaths::AppDataLocation`). W przypadku braku połączenia z serwerem aplikacja płynnie ładuje dane z cache'u.
- **Import CSV i obsługa obrazów (`Ctrl+V`):** wczytywanie pytań zamkniętych i otwartych z plików CSV (UTF-8) z walidacją struktury oraz dodawanie zdjęć z dysku lub bezpośrednio ze schowka skrótem **`Ctrl+V`** (kodowanie Base64).
- **Wsparcie dla Androida:** asynchroniczne okna dialogowe (`open()` zamiast blokującego `exec()`) oraz automatyczne ukrywanie klawiatury ekranowej (`QGuiApplication::inputMethod()->hide()`), eliminujące problem deadlocka powierzchni OpenGL/EGL (`SIGABRT`) na urządzeniach mobilnych.
- **Testy jednostkowe:** zestaw testów w `Qt Test` (`QuizAppTests`) z obsługą raportowania pokrycia kodu (`gcov`).

### Architektura projektu

Kod klienta został podzielony na trzy niezależne warstwy, oddzielające logikę biznesową od interfejsu użytkownika:

1. **Warstwa modeli (`src/models/`)**
   - `QuizTest`, `Question` – czyste struktury domenowe reprezentujące testy i pytania oraz ich serializacja/deserializacja do formatu JSON (bez zależności od widżetów UI).
2. **Warstwa usług i logiki (`src/services/`)**
   - `StorageService` – komunikacja HTTP REST z backendem (`QNetworkAccessManager`, timeout 10 s), kodowanie/dekodowanie obrazów Base64, parsowanie i walidacja plików CSV oraz obsługa lokalnego cache'u JSON (`tests_cache.json`).
   - `TestManager` – zarządzanie kolekcją testów w pamięci, wyszukiwanie, filtrowanie i sortowanie.
3. **Warstwa prezentacji (`src/ui/`)**
   - `MainWindow` oraz okna dialogowe – wyświetlanie danych, kreator pytań, tryb Quizu/Fiszek, obsługa zdarzeń użytkownika i walidacja formularzy.
4. **Backend (`backend/`)**
   - Serwer REST API w Pythonie 3.12 (**FastAPI** + **Uvicorn** + **Psycopg 3**), udostępniający endpointy `/health` oraz `/tests` (`GET`, `POST`, `PUT`, `DELETE`).
5. **Baza danych (`db/`)**
   - **PostgreSQL 16 (Alpine)** uruchamiany w kontenerze Docker (`quiz_db`, port `5434 -> 5432`) z automatyczną inicjalizacją schematu przez `db/init.sql`.

### Struktura katalogów
```text
Learning-gui/
├── android/                  # Zasoby i konfiguracja dla platformy Android
├── backend/                  # Backend FastAPI (main.py, requirements.txt, Dockerfile)
├── db/                       # Skrypt inicjalizacyjny bazy PostgreSQL (init.sql)
├── resources/                # Ikony i zasoby Qt (.qrc)
├── src/
│   ├── main.cpp              # Punkt wejścia aplikacji
│   ├── models/               # Modele danych (QuizTest, Question)
│   ├── services/             # Logika API, CSV, JSON, Base64 (StorageService, TestManager)
│   └── ui/                   # Interfejs użytkownika (MainWindow, dialogi)
├── tests/
│   └── unit/
│       └── test_quizapp.cpp  # Testy jednostkowe (Qt Test)
├── app_icon.rc               # Ikona aplikacji dla systemu Windows
├── CMakeLists.txt            # Konfiguracja budowania CMake (Desktop, Android, Testy)
├── docker-compose.yml        # Kontenery PostgreSQL + FastAPI
├── .gitignore
└── README.md
```

### Wymagania środowiskowe
- **Backend i baza:** Docker Desktop (Windows/macOS) lub Docker Engine + Docker Compose (Linux).
- **Desktop (Windows):** Qt 6 (np. 6.12.0 MinGW 64-bit), CMake 3.16+, Ninja.
- **Desktop (Linux):** `build-essential`, `cmake`, `ninja-build`, `qt6-base-dev`, `qt6-tools-dev`.
- **Android (opcjonalnie):** Qt 6 dla Androida (`android_arm64_v8a` / `android_x86_64`), Android SDK, Android NDK, JDK 17.

### Krok 1: Uruchomienie backendu i bazy danych

W głównym folderze projektu uruchom:
```bash
docker compose up -d --build
```
Tabele w bazie utworzą się automatycznie na podstawie `db/init.sql`.

Weryfikacja działania:
- Healthcheck: `http://127.0.0.1:8000/health` (oczekiwane: `{"status":"ok"}`)
- Swagger UI: `http://127.0.0.1:8000/docs`
- Lista testów (JSON): `http://127.0.0.1:8000/tests`

### Krok 2: Konfiguracja adresu API dla Androida

Domyślny adres backendu jest ustawiany w `src/services/StorageService.cpp` w metodzie `StorageService::apiBaseUrl()`:
- **Windows / Linux (Desktop):** `http://127.0.0.1:8000`
- **Android (Emulator):** `http://10.0.2.2:8000` *(wartość domyślna w repozytorium)*
- **Android (Fizyczny telefon – Wi-Fi / Hotspot):**
  1. Sprawdź lokalne IPv4 komputera:
     - **Windows:** wpisz `ipconfig` w PowerShellu (pole `IPv4 Address` aktywnej karty Wi-Fi/hotspota, np. `192.168.1.50`).
     - **Linux:** wpisz `hostname -I`.
  2. Podmień `10.0.2.2` w `StorageService::apiBaseUrl()` na IP komputera i przebuduj APK.
  3. Odblokuj port `8000` w Zaporze systemu Windows (PowerShell jako Administrator):
     ```powershell
     New-NetFirewallRule -DisplayName "QuizApp FastAPI 8000" -Direction Inbound -LocalPort 8000 -Protocol TCP -Action Allow
     ```

### Krok 3: Budowanie aplikacji i testów

#### 1. Windows (PowerShell + Qt MinGW)
> **Wskazówka:** Jeśli projekt leży w folderze **OneDrive**, zamiast `-B build` użyj katalogu lokalnego poza OneDrive (np. `-B C:\Temp\quizapp-windows`), aby uniknąć blokowania plików przez synchronizację.

```powershell
$qtVer = "6.12.0"
$mingwBin = (Get-ChildItem "C:\Qt\Tools\mingw*_64\bin" | Sort-Object FullName -Descending | Select-Object -First 1).FullName
$env:PATH = "$mingwBin;C:\Qt\$qtVer\mingw_64\bin;C:\Qt\Tools\Ninja;$env:PATH"

& "C:\Qt\Tools\CMake_64\bin\cmake.exe" -S . -B build -G Ninja -DCMAKE_PREFIX_PATH="C:\Qt\$qtVer\mingw_64" -DCMAKE_BUILD_TYPE=Release
& "C:\Qt\Tools\CMake_64\bin\cmake.exe" --build build --target QuizApp QuizAppTests -j
```
`CMakeLists.txt` automatycznie wywołuje `windeployqt --compiler-runtime` i kopiuje biblioteki Qt/MinGW obok `build\QuizApp.exe`.

Uruchomienie aplikacji i testów:
```powershell
.\build\QuizApp.exe
ctest --test-dir build --output-on-failure
```

#### 2. Linux (Ubuntu / Debian)
```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target QuizApp QuizAppTests -j
./build/QuizApp
ctest --test-dir build --output-on-failure
```

#### 3. Android (ARM64 / `arm64-v8a` – Windows PowerShell)
```powershell
$qtVer = "6.12.0"
$env:ANDROID_SDK_ROOT = "$env:LOCALAPPDATA\Android\Sdk"
$env:ANDROID_NDK_ROOT = (Get-ChildItem "$env:ANDROID_SDK_ROOT\ndk" | Sort-Object Name -Descending | Select-Object -First 1).FullName
$env:JAVA_HOME = (Get-ChildItem "C:\Program Files\Eclipse Adoptium\jdk-17*", "C:\Program Files\Java\jdk-17*", "C:\Program Files\Android\Android Studio\jbr" -ErrorAction SilentlyContinue | Select-Object -First 1).FullName
$env:PATH = "C:\Qt\Tools\Ninja;$env:PATH"

& "C:\Qt\$qtVer\android_arm64_v8a\bin\qt-cmake.bat" -S . -B build-android -G Ninja -DCMAKE_BUILD_TYPE=Debug
& "C:\Qt\Tools\CMake_64\bin\cmake.exe" --build build-android --target apk -j
```
Gotowy plik APK znajduje się w `build-android\android-build\build\outputs\apk\debug\android-build-debug.apk`.
Instalacja po USB (z włączonym debugowaniem USB):
```powershell
& "$env:LOCALAPPDATA\Android\Sdk\platform-tools\adb.exe" -d install -r "build-android\android-build\build\outputs\apk\debug\android-build-debug.apk"
```

### Obsługiwane formaty plików

#### Format CSV (import pytań)
Kodowanie **UTF-8**, separator **średnik (`;`)**, minimum 5 kolumn:
```text
Treść pytania;Ścieżka_do_zdjęcia_lub_puste;Odpowiedź_0;[Odpowiedź_1;...];Indeksy_poprawne;Wyjaśnienie
```
- Wymagana jest co najmniej **1 niepusta odpowiedź** (dokładnie 1 odpowiedź z indeksem `0` tworzy **pytanie otwarte**).
- Indeksy poprawnych odpowiedzi są numerowane od `0`. Dla pytań wielokrotnego wyboru indeksy rozdziela się przecinkiem (np. `0,2`).
- Przykład (pytanie wielokrotnego wyboru + pytanie otwarte):
  ```csv
  Które z poniższych są językami kompilowanymi?;;C++;Python;Rust;Bash;0,2;C++ i Rust są kompilowane do kodu maszynowego.
  Wpisz skrót protokołu niezawodnego transportu w sieci;;TCP;0;Pytanie otwarte z jedną poprawną odpowiedzią.
  ```

#### Format JSON (API oraz cache offline `tests_cache.json`)
Przechowuje pełną tablicę obiektów testów wraz z pytaniami, odpowiedziami, indeksami poprawnych odpowiedzi, wyjaśnieniami oraz obrazkami zakodowanymi w Base64 (z prefiksem `base64:` po stronie klienta).

---

## English Version

**QuizApp** is a cross-platform application for creating, managing, and solving quizzes and flashcards, targeting **Windows (Desktop)**, **Linux**, and **Android (ARM64 / x86_64)**. Built on a client–server architecture (C++17 / Qt 6 + FastAPI + PostgreSQL 16), it features automatic offline caching, Base64 image support, CSV question import, and a Qt Test unit test suite.

### Key Features
- **Full CRUD for Tests & Questions:** Create, edit, and delete tests and questions (single-choice, multiple-choice, and **open-ended text input** questions) with optional images and explanations.
- **Quiz & Flashcard Modes:**
  - Automatic question and answer shuffling (`std::shuffle`),
  - Accidental exit protection on `Esc` key (confirmation dialog),
  - Instant feedback for both closed and open-ended questions, plus a dedicated flashcard study mode.
- **Search, Filter & Sort:** Real-time search by phrase, category filtering, and sorting (by title or question count).
- **Offline Mode (Local Cache):** Automatically caches fetched tests to `tests_cache.json` (`QStandardPaths::AppDataLocation`). If the API is unreachable, the app seamlessly falls back to local data.
- **CSV Import & Image Pasting (`Ctrl+V`):** Bulk-import closed and open-ended questions from UTF-8 CSV files with validation, plus image loading from disk or direct clipboard pasting via **`Ctrl+V`** (Base64 encoded).
- **Mobile-Ready Android UI:** Uses non-blocking asynchronous dialogs (`open()` instead of `exec()`) and hides the soft keyboard (`QGuiApplication::inputMethod()->hide()`) to prevent Android OpenGL/EGL surface deadlocks (`SIGABRT`).
- **Unit Testing:** `Qt Test` suite (`QuizAppTests`) with `gcov` code coverage instrumentation.

### Architecture

The client follows a clean three-layer separation between business logic and UI:

1. **Models Layer (`src/models/`)**
   - `QuizTest`, `Question` – pure domain models and JSON serialization/deserialization without any UI widget dependencies.
2. **Services / Logic Layer (`src/services/`)**
   - `StorageService` – handles HTTP REST communication (`QNetworkAccessManager`, 10 s timeout), Base64 image conversion, CSV parsing/validation, and local JSON cache management (`tests_cache.json`).
   - `TestManager` – manages the in-memory test collection, searching, filtering, and sorting.
3. **Presentation Layer (`src/ui/`)**
   - `MainWindow` and dialog classes – rendering data, question editor, Quiz/Flashcards modes, event handling, and form validation.
4. **Backend (`backend/`)**
   - Python 3.12 REST API powered by **FastAPI**, **Uvicorn**, and **Psycopg 3**, exposing `/health` and `/tests` (`GET`, `POST`, `PUT`, `DELETE`).
5. **Database (`db/`)**
   - **PostgreSQL 16 (Alpine)** running in Docker (`quiz_db`, port `5434 -> 5432`) with automatic schema initialization via `db/init.sql`.

### Directory Structure
```text
Learning-gui/
├── android/                  # Android platform resources and configuration
├── backend/                  # FastAPI backend (main.py, requirements.txt, Dockerfile)
├── db/                       # PostgreSQL initialization script (init.sql)
├── resources/                # Qt resources and icons (.qrc)
├── src/
│   ├── main.cpp              # Application entry point
│   ├── models/               # Domain models (QuizTest, Question)
│   ├── services/             # API, CSV, JSON, Base64 logic (StorageService, TestManager)
│   └── ui/                   # User interface (MainWindow, dialogs)
├── tests/
│   └── unit/
│       └── test_quizapp.cpp  # Unit tests (Qt Test)
├── app_icon.rc               # Windows executable icon resource
├── CMakeLists.txt            # CMake build configuration (Desktop, Android, Tests)
├── docker-compose.yml        # PostgreSQL + FastAPI containers
├── .gitignore
└── README.md
```

### Prerequisites
- **Backend & DB:** Docker Desktop (Windows/macOS) or Docker Engine + Docker Compose (Linux).
- **Desktop (Windows):** Qt 6 (e.g., 6.12.0 MinGW 64-bit), CMake 3.16+, Ninja.
- **Desktop (Linux):** `build-essential`, `cmake`, `ninja-build`, `qt6-base-dev`, `qt6-tools-dev`.
- **Android (optional):** Qt 6 for Android (`android_arm64_v8a` / `android_x86_64`), Android SDK, Android NDK, JDK 17.

### Step 1: Start the Backend & Database

Run from the project root directory:
```bash
docker compose up -d --build
```
Database tables are created automatically on first launch from `db/init.sql`.

Verify endpoints:
- Healthcheck: `http://127.0.0.1:8000/health` (expected: `{"status":"ok"}`)
- Swagger UI: `http://127.0.0.1:8000/docs`
- Tests JSON: `http://127.0.0.1:8000/tests`

### Step 2: API & Network Configuration (Android)

The default API base URL is configured in `src/services/StorageService.cpp` (`StorageService::apiBaseUrl()`):
- **Windows / Linux (Desktop):** `http://127.0.0.1:8000`
- **Android (Emulator):** `http://10.0.2.2:8000` *(default in repository)*
- **Android (Physical Device – Wi-Fi / Hotspot):**
  1. Find your PC's local IPv4 address:
     - **Windows:** run `ipconfig` in PowerShell and copy the `IPv4 Address` of your active Wi-Fi/hotspot adapter (e.g., `192.168.1.50`).
     - **Linux:** run `hostname -I`.
  2. Replace `10.0.2.2` in `StorageService::apiBaseUrl()` with your PC's IP and rebuild the APK.
  3. Allow inbound TCP port `8000` in Windows Firewall (elevated PowerShell):
     ```powershell
     New-NetFirewallRule -DisplayName "QuizApp FastAPI 8000" -Direction Inbound -LocalPort 8000 -Protocol TCP -Action Allow
     ```

### Step 3: Build & Run

#### 1. Windows (PowerShell + Qt MinGW)
> **Tip:** If the project is inside a **OneDrive** folder, use a local build directory outside OneDrive (e.g., `-B C:\Temp\quizapp-windows`) to avoid file-locking issues.

```powershell
$qtVer = "6.12.0"
$mingwBin = (Get-ChildItem "C:\Qt\Tools\mingw*_64\bin" | Sort-Object FullName -Descending | Select-Object -First 1).FullName
$env:PATH = "$mingwBin;C:\Qt\$qtVer\mingw_64\bin;C:\Qt\Tools\Ninja;$env:PATH"

& "C:\Qt\Tools\CMake_64\bin\cmake.exe" -S . -B build -G Ninja -DCMAKE_PREFIX_PATH="C:\Qt\$qtVer\mingw_64" -DCMAKE_BUILD_TYPE=Release
& "C:\Qt\Tools\CMake_64\bin\cmake.exe" --build build --target QuizApp QuizAppTests -j
```
`CMakeLists.txt` automatically runs `windeployqt --compiler-runtime` and bundles Qt/MinGW runtime DLLs alongside `build\QuizApp.exe`.

Run the app and unit tests:
```powershell
.\build\QuizApp.exe
ctest --test-dir build --output-on-failure
```

#### 2. Linux (Ubuntu / Debian)
```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target QuizApp QuizAppTests -j
./build/QuizApp
ctest --test-dir build --output-on-failure
```

#### 3. Android (ARM64 / `arm64-v8a` – Windows PowerShell)
```powershell
$qtVer = "6.12.0"
$env:ANDROID_SDK_ROOT = "$env:LOCALAPPDATA\Android\Sdk"
$env:ANDROID_NDK_ROOT = (Get-ChildItem "$env:ANDROID_SDK_ROOT\ndk" | Sort-Object Name -Descending | Select-Object -First 1).FullName
$env:JAVA_HOME = (Get-ChildItem "C:\Program Files\Eclipse Adoptium\jdk-17*", "C:\Program Files\Java\jdk-17*", "C:\Program Files\Android\Android Studio\jbr" -ErrorAction SilentlyContinue | Select-Object -First 1).FullName
$env:PATH = "C:\Qt\Tools\Ninja;$env:PATH"

& "C:\Qt\$qtVer\android_arm64_v8a\bin\qt-cmake.bat" -S . -B build-android -G Ninja -DCMAKE_BUILD_TYPE=Debug
& "C:\Qt\Tools\CMake_64\bin\cmake.exe" --build build-android --target apk -j
```
The generated APK is located at `build-android\android-build\build\outputs\apk\debug\android-build-debug.apk`.
Install over USB (with USB Debugging enabled):
```powershell
& "$env:LOCALAPPDATA\Android\Sdk\platform-tools\adb.exe" -d install -r "build-android\android-build\build\outputs\apk\debug\android-build-debug.apk"
```

### Supported File Formats

#### CSV Format (Question Import)
**UTF-8** encoding, **semicolon (`;`)** delimiter, minimum 5 columns:
```text
Question_Text;Image_Path_Or_Empty;Answer_0;[Answer_1;...];Correct_Indices;Explanation
```
- Requires at least **1 non-empty answer** (exactly 1 answer with index `0` creates an **open-ended question**).
- Correct answer indices are `0`-based. Multiple-choice answers use comma-separated indices (e.g., `0,2`).
- Example (multiple-choice + open-ended):
  ```csv
  Which of the following are compiled languages?;;C++;Python;Rust;Bash;0,2;C++ and Rust compile directly to machine code.
  Enter the acronym for the reliable transport protocol;;TCP;0;Open-ended question with a single expected answer.
  ```

#### JSON Format (REST API & Offline Cache `tests_cache.json`)
Stores the complete array of test objects including questions, answer lists, correct answer indices, explanations, and Base64-encoded images (prefixed with `base64:` on the client side).