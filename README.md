# Nakładka Finansowa

Lekka nakładka na pulpit pokazująca kursy wybranych aktywów i walut. Aplikacja odświeża notowania, pozwala zmieniać przezroczystość i położenie okna oraz otwierać wykresy. Wersja mobilna udostępnia podobny podgląd w przeglądarce lokalnej sieci.

## Zrzuty ekranu

Widok nakładki z notowaniami:

![Nakładka Finansowa — notowania](screenshots/widget.png)

Widok wykresu historycznego:

![Nakładka Finansowa — wykres](screenshots/chart.png)

## Funkcje

- BTC/PLN, BTC/USD, USD/PLN, EUR/PLN, ropa Brent, złoto, ETH/PLN, NASDAQ i S&P 500
- automatyczne odświeżanie notowań
- wykresy historyczne dla instrumentów
- przezroczyste okno, przeciąganie i ustawienie zawsze na wierzchu
- mobilny interfejs WWW

## Wymagania

- C++17
- Qt 5 lub Qt 6: Core, Gui, Widgets i Network
- CMake 3.16 lub nowszy

## Kompilacja (CMake)

```powershell
cmake -S . -B build
cmake --build build --config Release
```

Można też otworzyć `PriceWidget.pro` w Qt Creatorze.

## Lokalny serwer i wersja mobilna

Folder `mobile_web` zawiera stronę WWW oraz prosty serwer HTTP napisany w Pythonie. Serwer udostępnia mobilny interfejs, dostarcza stronie bieżące notowania i obsługuje zapytania o dane do wykresów. Dzięki temu możesz otworzyć podgląd finansowy na telefonie lub innym urządzeniu w tej samej sieci lokalnej.

Serwer wymaga Pythona 3. Korzysta wyłącznie z bibliotek standardowych, więc nie trzeba instalować dodatkowych pakietów.

Uruchom w PowerShellu z katalogu projektu:

```powershell
python .\mobile_web\server.py
```

Możesz też uruchomić `start_iphone_server.bat`. Po starcie serwer pokaże adres komputera. Na tym komputerze otwórz `http://localhost:8080`, a na telefonie wpisz adres LAN podany przez program, np. `http://192.168.1.20:8080`. Telefon i komputer muszą być połączone z tą samą siecią Wi-Fi. Jeśli strona nie odpowiada, sprawdź, czy zapora systemu pozwala Pythonowi przyjmować połączenia w sieci prywatnej.

Serwer udostępnia:

- `/` i `/index.html` — mobilną stronę aplikacji;
- `/manifest.json` — manifest aplikacji WWW;
- `/api/prices` — listę aktualnych notowań; odpowiedź jest buforowana przez 20 sekund;
- `/api/prices?force=1` — pobranie świeżych notowań bez użycia bieżącej pamięci podręcznej;
- `/api/chart?ticker=BTC-USD&range=30d` — punkty do wykresu dla wybranego symbolu i zakresu; dla złota strona przekazuje dodatkowo `isNbpGold=1`.

Ceny są pobierane przez serwer z Yahoo Finance i NBP, a następnie przekazywane stronie jako JSON. Przeglądarka telefonu komunikuje się z komputerem; nie łączy się bezpośrednio z tymi usługami. Zatrzymaj serwer skrótem `Ctrl+C` w oknie, w którym został uruchomiony.

Serwer nasłuchuje na interfejsach sieciowych komputera na porcie `8080` i nie ma logowania. Używaj go w zaufanej sieci lokalnej; nie wystawiaj portu `8080` do publicznego internetu.

## Dane

Notowania i historia wykresów są pobierane z zewnętrznych usług Yahoo Finance i NBP. Do działania wymagane jest połączenie z internetem.
