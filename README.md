# ESP32 Grow

ESP32 GrowBox upravljački sustav koji šalje podatke senzora na Node.js REST API i upravlja rasvjetom te ventilacijom na temelju postavki dobivenih sa servera.

## Funkcije

- čitanje temperature i relativne vlage zraka DHT11 senzorom
- slanje temperature i vlage na telemetrijsku API rutu
- dohvaćanje korisničkih podataka, postavki rasvjete i temperatura za ventilaciju
- automatsko uključivanje i isključivanje rasvjete u zadano vrijeme
- upravljanje ispuhom i upuhom pomoću pragova temperature
- skladištenje WiFi SSID-a i lozinke u trajnoj ESP32 memoriji
- konfiguracijski WiFi portal i DNS captive portal
- ponovno povezivanje na WiFi mrežu pri gubitku veze
- dohvaćanje točnog vremena putem NTP servisa
- prikaz statusa i grešaka kroz Serial Monitor na 115200 baudova

## Kako radi

Nakon pokretanja ESP32 učitava spremljene WiFi podatke iz NVS memorije. Ako nema povezivih podatke ili se WiFi ne uspije povezati, uređaj pokreće mrežu:

```text
SmartGrowBox-xxxxxx
```

Naziv Access Pointa završava zadnjih šest znakova tokena uređaja. Zadana lozinka portala je `Korisnik123`, a portal je dostupan na adresi `192.168.73.84`.

U normalnom radu uređaj svakih 30 sekundi:

1. provjerava WiFi vezu,
2. šalje telemetriju na Node.js API,
3. dohvaća postavke uređaja sa servera,
4. sinkronizira lokalno vrijeme putem NTP-a,
5. upravlja relejem rasvjete,
6. čita DHT11 senzor i upravlja ventilacijom.

## Korištenje

1. Spoji DHT11 senzor i relejne module prema tablici pinova.
2. Napajanje senzora i releja prilagodi njihovim električnim zahtjevima i separiraj signalni/naponski dio ako je potrebno.
3. Pri prvom pokretanju spoji se na konfiguracijsku WiFi mrežu uređaja i otvori prikazani captive portal.
4. Odaberi vlastitu WiFi mrežu i spremi podatke.
5. U Serial Monitoru prati status povezivanja, API zahtjeve i očitanja.
