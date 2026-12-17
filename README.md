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

## Uruchomienie wersji mobilnej

```powershell
cd mobile_web
python server.py
```

Serwer wypisze adres lokalny. Telefon musi być podłączony do tej samej sieci Wi-Fi.

## Dane

Notowania i historia wykresów są pobierane z zewnętrznych usług Yahoo Finance i NBP. Do działania wymagane jest połączenie z internetem.
