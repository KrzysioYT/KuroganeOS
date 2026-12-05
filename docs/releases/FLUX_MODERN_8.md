# KuroganeOS 8.0.0 — Flux Modern

Status **BLOCKED**. To szkic informacji o wydaniu. Zakwalifikowany w poniższym
zakresie obraz zgłasza wersję `7.0.0-dev`.

## Zamrożenie zakresu

Gałąź `integration/flux8-reconciliation` jest objęta zamrożeniem Flux 8.
Dopuszczalne są poprawki krytyczne i regresyjne, zmiany testów i CI,
dokumentacja, wersjonowanie oraz przygotowanie publikacji. Nowe funkcje
pozostają poza zakresem zamrożonej gałęzi.

Zamrożenie zachowuje obowiązujący kontrakt 8.0. Pozycje P1 opisane niżej
wymagają spełnienia kontraktu albo jawnej zmiany zakresu wydania przez
właściciela projektu. Kwalifikacja fizycznego sprzętu i widoczny VirtualBox
z USB pozostają poza obowiązkową macierzą tego wydania. Pokrycie wejścia to
widoczny VirtualBox z PS/2 oraz osobny QEMU z USB HID.

## Kontrola rozwoju po kandydacie — 2026-11-16

Zintegrowana gałąź zawiera nowe porządkowanie Docka i zachowuje stabilne
identyfikatory aplikacji oraz skróty klawiaturowe. Home umożliwia przesuwanie
pozycji i zapisuje wersjonowaną permutację, zachowując odczyt starszego
jednobajtowego pliku `desktop.cfg`. Wprowadzono hostowe testy kolejności,
odrzucania nieprawidłowych permutacji oraz zgodności ABI. Nowe przyciski
nie naruszają filtrowanego widoku Home ani jego opcji wylogowania.

Dokładny commit z kompletem zielonych kontroli automatycznych:
[`b02547cdace922d00fbd4ae80527b3ef6a7c0498`](https://github.com/KrzysioYT/KuroganeOS/commit/b02547cdace922d00fbd4ae80527b3ef6a7c0498).
Przebiegi: [Flux host/UBSan + QEMU](https://github.com/KrzysioYT/KuroganeOS/actions/runs/43906695706),
[ISO/UEFI](https://github.com/KrzysioYT/KuroganeOS/actions/runs/43906708769),
[reliable-file](https://github.com/KrzysioYT/KuroganeOS/actions/runs/43906707586),
[credential](https://github.com/KrzysioYT/KuroganeOS/actions/runs/43906707179) i
[CLA](https://github.com/KrzysioYT/KuroganeOS/actions/runs/43906707341) — PASS.

**Granice dowodu:** QEMU kwalifikuje istniejące wejście, cykl życia aplikacji,
Settings, instalację i odtworzenie profilu, ale nie wykonuje jeszcze osobnego
scenariusza: kliknij przycisk zmiany kolejności Docka → zimny restart →
porównaj kolejność. Obecny zapis `/home/desktop.cfg` nie zapewnia jeszcze
publikacji transakcyjnej z kopią awaryjną; przerwanie zapisu należy przetestować
i naprawić przed zamknięciem tego punktu. Przechowywanie pozycji/rozmiarów
okien po restarcie także pozostaje otwarte. Wydanie nadal **BLOCKED**.
Nie wolno przenosić PASS z tego SHA na przyszłą wersję `8.0.0`.

## Aktualna kwalifikacja Docka — 2026-11-16

Dokładny commit `ed25f832c17d137b8c8ff26363ece96fe46496ae` ma
**5/5 zakończonych kontroli GitHub Actions — PASS**:
[Flux USB/QEMU, instalacja i zimny restart](https://github.com/KrzysioYT/KuroganeOS/actions/runs/43927864024),
[ISO/UEFI](https://github.com/KrzysioYT/KuroganeOS/actions/runs/43927874583),
[reliable-file](https://github.com/KrzysioYT/KuroganeOS/actions/runs/43927874572),
[credential](https://github.com/KrzysioYT/KuroganeOS/actions/runs/43927874552)
oraz [CLA](https://github.com/KrzysioYT/KuroganeOS/actions/runs/43927874589).

W tym zakresie Home zmienia kolejność Docka przez faktyczne zdarzenia
klawiatury USB, zapisuje wersjonowany rekord `/home/desktop.cfg` z sumą
kontrolną i kopią awaryjną, po czym QEMU wykonuje zimny restart z dysku.
Test sprawdza przywróconą kolejność i niezależnie odczytuje bajty profilu
z zainstalowanego FAT32. Hostowe regresje obejmują uszkodzenia rekordu,
krótkie odczyty/zapisy i przerwany zapis.

**Granica dowodu:** PASS dotyczy wyłącznie wskazanego SHA i jego obrazu.
Późniejsze poprawki przywracania stanu po awarii IPC i walidacji odczytu
zwrotnego muszą przejść własne testy. W dalszym ciągu brak kwalifikacji
trwałej geometrii okien, pełnej skali pulpitu, odzyskiwania usług na końcowym
ISO i widocznego VirtualBox dla finalnego obrazu. Kwalifikacja docelowego
`8.0.0` i całej roadmapy do `15.0.0 Stable` nadal **BLOCKED**.

## Poprawki geometrii okien i odzyskiwania ustawień

Przypięte skróty w stylach Modern i Classic mieszczą się między górną
krawędzią obszaru roboczego a Dockiem. Układ uwzględnia skalę tekstu,
kolejność aplikacji i rozmiar ekranu. Test menedżera okien przypina osiem
aplikacji, zmienia kolejność i sprawdza granice oraz kliknięcia w pięciu
rozdzielczościach od 320×200 do 1920×1080 przy skali 100, 125, 150 i 200%.
Test renderera sprawdza też, czy ikona i podpis zostawiają widoczne piksele
wewnątrz kafelka i czy nie zamalowują sąsiednich obszarów.

Files i Terminal odczytują końcową pozycję i rozmiar okna po zamknięciu.
Dopasowanie zapisanego układu do mniejszego ekranu zachowuje oryginalny
profil do chwili, gdy użytkownik zmieni geometrię. Scenariusz QEMU sprawdza
dokładne granice Terminala po ponownym otwarciu i zimnym starcie z dysku.

Jeśli główna baza ustawień i jej kopia są uszkodzone, Settings zgłasza
problem, a usługa pozwala uruchomić pulpit i zachowuje oba pliki.
Scenariusz QEMU sprawdza logowanie, otwarcie Settings i zawartość obu
plików na oddzielnej kopii zainstalowanego dysku. Wyniki kwalifikacji
dotyczą wyłącznie SHA i sumy ISO z danego przebiegu.

## Co obejmuje kandydat

- Natywny pulpit Modern z Home, Dockiem, wyszukiwaniem i zachowanym trybem
  Classic. Files i Terminal są osobnymi aplikacjami Ring 3.
- Ustawienia palety, tapety, stylu i skali 100/125/150/200%. Na VDI ustawienia
  są odtwarzane po restarcie. Try stosuje je w bieżącej sesji.
- Wyszukiwanie i nawigacja w Files, tworzenie katalogów i zmiana nazw na
  zapisywalnym woluminie oraz Terminal z historią i przewijaniem.
- Instalator UEFI, logowanie hasłem na zainstalowanym systemie, odrzucenie
  uszkodzonego profilu oraz powrót do Try, gdy brak zapisywalnego celu.
- Obsługa błędów w Settings, w tym ponowne połączenie po niejednoznacznej
  odpowiedzi IPC i próba przywrócenia poprzedniego stanu.

## Dowody kwalifikacji

Źródła `d0bb7511ebd4ab1a67928d02e7d9b364defffab9`. SHA-256 obrazu
`5f24b9c49811f4137e7a92cd26e97e5bf0bc8cbe4ddbde529fe6de22e2ad6d5d`.
[Obraz kandydata](https://github.com/KrzysioYT/KuroganeOS/actions/runs/42546543990/artifacts/13643782633)

Widoczna kwalifikacja VirtualBox z PS/2 daje 9/9 w sprawdzonym zakresie.
QEMU z klawiaturą i tabletem USB ma osobny przebieg. W macierzy rozróżniono
logi, zrzuty i obserwacje z pierwotnej sesji.
[Macierz VirtualBox](../FLUX8_VIRTUALBOX_MATRIX.md) ·
[Flux USB](https://github.com/KrzysioYT/KuroganeOS/actions/runs/42546543990) ·
[UEFI, ABI i system plików](https://github.com/KrzysioYT/KuroganeOS/actions/runs/42546548720)

Powtórzona kwalifikacja lokalna dla tego SHA obejmowała Debug i Release,
regresję hosta oraz core UBSan. QEMU uruchomiło pobrany obraz w trybie
USB-only, zainstalowało go i uruchomiło dwa razy z dysku. Przeszły też próby
odzyskiwania po wyborze celu tylko do odczytu, bezpiecznego anulowania
instalacji i odrzucenia brakującego profilu. Po restarcie sprawdzono kolor,
tapetę, skalę i nową nazwę katalogu.

Projekt `fluxdemo` wygenerowany z publicznego szablonu GUI i zbudowany
przy użyciu sysroota z tego SHA przeszedł osobną próbę na kopii dysku QEMU.
Terminal uruchomił go poleceniem `open /apps/fluxdemo`. Okno wyświetliło
się, przyjęło klawisz i kliknięcie oraz zakończyło pracę po zamknięciu.
Kopia różniła się od dysku kwalifikacyjnego dodanym plikiem aplikacji.

## Otwarte bramki

| Priorytet | Pozostały zakres |
| --- | --- |
| P0, kwalifikacja | Końcowe ISO z runtime `8.0.0` wymaga osobnej kwalifikacji. Wyniki powyżej odnoszą się do SHA i sumy kandydata `7.0.0-dev`. |
| P1, kontrakt | Skala obejmuje tekst i geometrię natywnych kontrolek. Trzy rozdzielczości GOP sprawdzono w osobnych startach. Pełne skalowanie pulpitu i zmiana rozdzielczości podczas sesji pozostają otwarte. |
| P1, kontrakt | Zmiana kolejności Docka, zabezpieczony zapis i próba zimnego restartu przeszły na `ed25f832` w QEMU. Kolejne poprawki odtwarzania/IPC i trwała geometria Files i Terminala wymagają kwalifikacji na końcowym ISO. |
| P1, dowód | Testy hosta obejmują awarie IPC, zapisu i przywracanie stanu. Przebieg na końcowym ISO musi potwierdzić wymagany zakres odzyskiwania sesji i Settings po awarii usługi. |
| P2, ograniczenia | Ustawienia wyglądu są globalne. Renderowanie używa ograniczonego atlasu znaków i kerningu par. Kwalifikacja fizycznego sprzętu i szeroka zgodność aplikacji pozostają w późniejszych zakresach roadmapy. |

[Kontrakt Flux 8](../roadmap/FLUX8_MODERN_COMPLETION.md) ·
[Roadmapa](../roadmap/MASTER_ROADMAP_15.md)

## Sekwencja wydania

1. Domknąć punkty blokujące kontrakt. Zaktualizować tożsamość w
   `common/version.h` i odpowiadającą jej kontrolę w workflow Flux. Sprawdzić
   wspólną wersję w bootloaderze, instalatorze, Login, About, nazwach ISO
   i manifestach. Bieżące etykiety `DEV BETA` i historyczny komunikat
   instalatora w COM1 wymagają przeglądu przy zmianie tożsamości.
2. Zbudować ISO i zapisać SHA źródeł oraz SHA-256 obrazu. Na tym obrazie
   powtórzyć pełne kontrole automatyczne oraz widoczny smoke PS/2. Objąć
   nim Try → Login → Home, About i układ nagłówka przy 1024×768 i 200%,
   uruchomienie Files i Terminala, instalację na świeżym VDI oraz start
   bez ISO z odtworzeniem niedomyślnych ustawień. Wynik zapisać dla sumy
   nowego ISO.
3. Uzyskać niezależną akceptację końcowego HEAD. Ochrona `main` wymaga
   aktualnej gałęzi i kontroli `iso-qualification`, `reliable-file` oraz
   `Verify contributor CLA acceptance`. [PR #58](https://github.com/KrzysioYT/KuroganeOS/pull/58)
4. Po scaleniu zakwalifikować obraz z dokładnego SHA na `main`. Dopiero dla
   potwierdzonego obrazu utworzyć `v8.0.0` i dołączyć ISO, sumę, changelog
   oraz informacje o wydaniu.
