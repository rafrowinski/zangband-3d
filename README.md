# Zangband 3D

Projekt dla zabawy: strzelanka 3D w czasie rzeczywistym, w stylu Dooma, działająca w przeglądarce. Świat do niej generuje prawdziwy **Zangband 2.7.5**, skompilowany do WebAssembly.

Zangband działa „pod spodem” i robi to, w czym jest dobry: generuje dzicz, miasta, lochy i potwory. Gra 3D bierze z niego teren i potwory. Potwory zostają w Zangbandzie unieruchomione, a ruchem, walką i AI steruje gra 3D. Gdy zabijesz potwora w 3D, gra usuwa go także w Zangbandzie.

Wersja online (artefakt w Claude): https://claude.ai/artifact/MGjRMMwBaQyb6SQMQeo8Uj

## Co działa

- **Powierzchnia.** Każda gra to nowy, losowy świat Zangbanda. Startujesz w mieście. Gdy idziesz przez dzicz, Zangband dogenerowuje kolejne bloki terenu (16×16 pól) razem z potworami. Gra trzyma wokół ciebie obszar 144×144 pól, czyli tyle, ile Zangband ma w pamięci podręcznej dziczy.
- **Ukształtowanie terenu.** Zangband buduje dzicz z mapy wysokości (`hgt_map`), ale normalnie wyrzuca ją po wygenerowaniu terenu. Łatka w `wild1.c`, którą nakłada `build-wasm.sh`, zachowuje tę mapę. Gra robi z niej teren z pagórkami: wygładza wysokości między blokami (interpolacja bicubic) i dokłada drobne nierówności. Miasta są spłaszczone i łagodnie przechodzą w okoliczne wzgórza. Drzewa, domy, potwory, przedmioty i pociski stoją na gruncie albo lecą nad nim, a pocisk, który trafi w zbocze, gaśnie.
- **Miasta.** Zangband rysuje budynki jednym rodzajem stałej ściany (id 60–62), a mur miejski innym (id 63). Gra rozpoznaje to po id ściany i robi z budynków domy z muru pruskiego ze spadzistymi dachami. Drzwi stoją tam, gdzie w Zangbandzie są wejścia do sklepów. Mur dostaje blanki. Mieszkańcy, czyli potwory na poziomie 0, nie atakują, dopóki ich nie zaczepisz.
- **Lochy.** `>` prowadzi w dół, a `<` w górę, aż z powrotem na powierzchnię. Każdy poziom generuje na żywo prawdziwy generator Zangbanda.
- **Grafika.** Gra używa kafelków 16×16 Adama Bolta, dołączonych do Zangbanda (`lib/xtra/graf`). Przypisanie kafelków do terenu i potworów pochodzi z `lib/pref/graf-new.prf` i obejmuje 773 potwory. Sprite'y potworów są wygładzone algorytmem Scale2x. Drzewa, krzaki i głazy to proste bryły 3D, kolorowane według kafelka.
- **Przedmioty i złoto.** To prawdziwe przedmioty Zangbanda leżące w lochach. Po zabiciu potwora Zangband sam losuje łup (`monster_death`). Przedmioty podnosisz, wchodząc na nie. Ekwipunek otwierasz klawiszem `I`.
  - Broń daje cios z bliska z kośćmi obrażeń Zangbanda, a zbroja zmniejsza obrażenia.
  - Pochodnia albo latarnia wyznacza zasięg światła.
  - Mikstury, zwoje, jedzenie, olej, różdżki, laski i pręty działają według nazwy przedmiotu. Na przykład Phase Door teleportuje kawałek dalej, Word of Recall przenosi między miastem a lochem (`zb_recall`), Speed przyspiesza, a Cure leczy.
  - Startujesz ze sztyletem, pochodnią, 2 miksturami Cure Light Wounds, 2 zwojami Phase Door i 100 sztukami złota.
- **Sklepy.** Każde wejście do sklepu w mieście to pole (field) Zangbanda z szyldem. Wejście na nie otwiera sklep z prawdziwym towarem. Ceny liczy `price_item`, a sklep uzupełnia towar z upływem czasu (`store_maint`). Możesz kupować i sprzedawać. W domu (Home) leczysz się do pełna.
- **Pułapki.** To pola Zangbanda w lochach. Na początku są ukryte i zauważasz je, gdy podejdziesz blisko. Klawiszem `E` próbujesz je rozbroić. Efekty odpowiadają skryptom z `t_info.txt`: zapadnia zrzuca piętro niżej, doły i strzałki ranią, a runy teleportują, przywołują potwory (`summon_specific`), zabierają połowę złota i tak dalej. Drzwi zamknięte na klucz trzeba chwilę „mocować”.
- **Dzień i noc.** Upływ czasu liczy zegar Zangbanda: 100 000 tur na dobę, czyli około 17 minut gry. W nocy niebo ciemnieje, świeci pochodnia i okna domów, a potwory zauważają cię z większej odległości. Godzina jest na pasku na dole ekranu.
- **Pociski.** Lecą tam, gdzie patrzysz, także w górę i w dół. Rzucony olej leci łukiem. Pociski potworów celują w wysokość twojej głowy.
- **Łup.** Po zabiciu potwora w dzienniku pojawia się, co wypadło (albo że nic, albo że zostały tylko kości). Świeży łup chwilę świeci, a po najechaniu celownikiem na przedmiot widać jego nazwę.
- **Walka.** Pierwszy przycisk myszy to cios bronią z bliska albo magiczny pocisk, a drugi to kula ognia za manę. Zdobywasz doświadczenie i poziomy postaci. Potwory gonią cię po polu odległości, czyli BFS. Te, które w Zangbandzie mają czary, strzelają pociskami.
- **Mapa.** Minimapa w rogu ekranu. Klawisz `M` powiększa ją na cały ekran. Każdy rodzaj terenu ma czytelny kolor: trawa, las, krzaki, ziemia i drogi, piasek, śnieg, skały i góry, woda, lawa, mur miejski i domy. Na powierzchni dochodzi cieniowanie wzgórz z mapy wysokości, a w lochu ściany przy korytarzach są rozjaśnione. Mapa pokazuje też złoto, przedmioty, znalezione pułapki, wejścia do sklepów i widziane potwory.

Sterowanie: `WASD` ruch, mysz albo `←→` obrót, `LPM` albo `Spacja` cios bronią z bliska albo magiczny pocisk, `PPM` albo `F` kula ognia, `I` ekwipunek, `E` rozbrajanie pułapki, `M` mapa, `Shift` bieg, `V` debugowy lot.

**Lot (debug).** Klawisz `V` włącza swobodny lot bez kolizji i bez obrażeń: `WASD` i mysz sterują, `Spacja` to w górę, `C` w dół, a `Shift` to turbo. W powietrzu gra nie uruchamia schodów, pułapek i sklepów ani nie podnosi przedmiotów, ale świat dogenerowuje się dalej. Ponowne `V` ląduje na najbliższym wolnym polu.

Uproszczenia: grasz zawsze wojownikiem, więc księgi magii są bezużyteczne. Efekty przedmiotów są dopasowywane po nazwie i nie są pełną mechaniką Zangbanda. Wszystkie czary potworów to jeden rodzaj pocisku. Dom nie ma schowka.

## Struktura

```
game/                gotowa gra, wystarczy ją podać przez serwer HTTP
  index.html         gra 3D (Three.js r128 z cdnjs)
  zbw.js             własny, minimalny WASI w pamięci + wrapper API Zangbanda
  zb.wasm            Zangband 2.7.5 jako biblioteka (bez interfejsu)
  lib.b64.txt        pliki lib/, których Zangband potrzebuje w czasie gry (spakowane, base64)
  graf.json          przypisanie teren/potwór/przedmiot/pole → kafelek (z graf-new.prf)
  tiles.png          kafelki Adama Bolta (teren)
  tilesa.png         te same kafelki z przezroczystością z mask.bmp (potwory)
engine/
  zbw.c              API Zangbanda wystawione do JS: świat (zb_init, zb_dump, zb_move, zb_down, zb_up, zb_fall, zb_recall),
                     potwory (zb_kill z łupem, zb_summon), przedmioty (zb_pick), pola/pułapki (zb_field_del), czas (zb_turns, zb_is_day)
  zbstore.c          sklepy (zb_store_open, zb_store_list, zb_store_buy); dołącza store.c przez #include, więc kompiluje się zamiast niego
  wshim/             zaślepki dla WASI: setjmp/longjmp dla Lui, uid/gid, getpwnam
  build-wasm.sh      pełny build: pobiera źródła Zangbanda, kompiluje do WASM, robi assety
  tools/             make-raw.mjs (kompiluje edit/*.txt do *.raw), make-assets.py (kafelki, graf.json, paczka lib)
```

## Uruchomienie lokalnie

Na Windowsie wystarczy dwuklik w **`start.bat`**. Uruchamia lokalny serwer na porcie 8000 i otwiera grę w przeglądarce. Zamknięcie okna konsoli wyłącza serwer.

Do serwera potrzebny jest [Python](https://www.python.org/downloads/). Jeśli go nie ma, skrypt sam instaluje Pythona 3.12 przez [winget](https://learn.microsoft.com/windows/package-manager/winget/). Instalacja idzie tylko dla bieżącego użytkownika, bez uprawnień administratora. Gdyby winget był niedostępny albo instalacja się nie udała, gra rusza na zapasowym serwerze w PowerShellu (`tools/serve.ps1`), który jest w każdym Windowsie. Venv nie jest potrzebny, bo serwer korzysta tylko z biblioteki standardowej.

Gra pobiera pliki przez `fetch`, więc nie zadziała po dwukliku w `index.html`. Ręcznie uruchamiasz ją przez dowolny serwer HTTP:

```
cd game
python -m http.server 8000
# potem otwórz http://localhost:8000
```

Potrzebny jest internet, bo Three.js ładuje się z cdnjs.

## Przebudowa silnika

Wymaga Linuksa albo WSL na Windowsie: gcc, make, clang-18 z wasm-ld, Pythona z Pillow, Node 18+ oraz pakietu pip `ziglang`.

```
cd engine
./build-wasm.sh
```

Skrypt pobiera oryginalne źródła 2.7.5 z mirrora Ubuntu i robi najpierw natywny build, który generuje bindingi tolua. Potem kompiluje wszystko do `wasm32-wasi`: preprocessing robi zig, bo daje nagłówki wasi-libc, a kompilację clang-18, bo clang wbudowany w ziga wywraca się na kilku plikach. Na końcu linkuje moduł w trybie reactor i odtwarza assety w `game/`.

Pułapki, które już są obsłużone:

- **Hang na 64 bitach.** Natywnie na x86_64 trzeba kompilować z `-DL64`, bo inaczej `u32b` ma 64 bity i generator liczb losowych wpada w nieskończoną pętlę.
- **`-fcommon`.** W WASM nie wolno go używać, bo clang się na nim wywraca.
- **Ponowna inicjalizacja.** `zb_init` można wywołać tylko raz na instancję. Nowa gra tworzy nową instancję modułu.

## Licencja

Kod Zangbanda ma licencję Moria/Angband, która pozwala tylko na użycie niekomercyjne. Kafelki Adama Bolta są udostępnione do użytku w wariantach Angbanda. Ten projekt jest wyłącznie do prywatnej zabawy: nie sprzedawaj go i nie publikuj jako własnej gry.
