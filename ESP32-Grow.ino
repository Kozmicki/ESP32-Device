
#include <WiFi.h>                       // WiFi povezivanje i Access Point.
#include <WiFiClient.h>                 // Obična HTTP TCP veza.
#include <WiFiClientSecure.h>           // HTTPS TCP veza.
#include <HTTPClient.h>                 // Slanje HTTP GET i POST zahtjeva.
#include <WebServer.h>                  // Konfiguracijski web server.
#include <DNSServer.h>                  // Captive Portal DNS server.
#include <Preferences.h>                // Trajna pohrana podataka u NVS.
#include <ArduinoJson.h>                // Parsiranje JSON odgovora.
#include <math.h>                       // Provjera valjanosti temperatura.
#include <time.h>
#include <DHT11.h>


// ====================================================== 
// 1. IDENTITET UREĐAJA
// ======================================================

// Jedinstveni 64-znamenkasti heksadecimalni token uređaja.
// Ovo je samo primjer. Generiraj nasumičan token za svaki uređaj.
const char* DEVICE_TOKEN =
  "a94f2c81d7e3065b6c0e18b3f42a9d75e13a8c6f204db9570f72c9a13e5b684d"; // Ljubomir Ćirić;

// const char* DEVICE_TOKEN =
//   "a94f2c81d7e3065b6c0e18b3f42a9d75e13a8c6f204db9570f72c9a13e5b6840"; // Nenad Kežić

// Serijski broj ESP32 ujedno se koristi kao Bearer token.
// Ova vrijednost mora odgovarati tokenu registriranom na Node.js serveru.
const char* DEVICE_SERIAL = DEVICE_TOKEN;

// ======================================================
// 2. NODE.JS SERVER
// ======================================================

// Ovdje upiši stvarnu adresu svog Node.js REST API-ja.
// Možeš koristiti HTTPS ili HTTP.
const char* API_URL = "http://192.168.1.2:3000/api/devices/raw";

// Adresa Node.js API rute za slanje ocitanja senzora POST metodom.
const char* TELEMETRY_API_URL = "http://192.168.1.2:3000/api/devices/telemetry";

// Interval dohvaćanja podataka sa servera.
// const unsigned long API_INTERVAL = 300000; // 5 minuta
// const unsigned long API_INTERVAL = 5000; // 5 sekundi
// const unsigned long API_INTERVAL = 10000; // 10 sekundi
// const unsigned long API_INTERVAL = 15000; // 15 sekundi
// const unsigned long API_INTERVAL = 20000; // 20 sekundi
const unsigned long API_INTERVAL = 30000; // 30 sekundi

// Vrijeme čekanja HTTP odgovora.
const unsigned long HTTP_TIMEOUT = 10000;














// PODACI IZ JSONA
bool timerRasvjeta;
String timerOn;
String timerOff;

String relayOnTemp;
String relayOffTemp;

// REAL TIME CLOCK
const char* NTP_SERVER_1 = "pool.ntp.org";
const char* NTP_SERVER_2 = "time.google.com";
const char* NTP_SERVER_3 = "time.cloudflare.com";

const char* TIME_ZONE = "CET-1CEST,M3.5.0/2,M10.5.0/3";

unsigned long lastNtpUpdate = 0;
const unsigned long NTP_UPDATE_INTERVAL = 10000;

bool timeSynced = false;

String currentTimestamp = "";
String vrijemeSada;

// DHT11 SENZOR VLAGE I TEMPERATURE
DHT11 dht11(13);

int sensorTemperature = 0;
int sensorHumidity = 0;

// PINOVI VENTILACIJE (UPUH I ISPUH)
#define ISPUH 32
#define UPUH 33












// ======================================================
// 3. WIFI KONFIGURACIJA
// ======================================================

// Naziv konfiguracijske WiFi mreže automatski će se generirati.
String AP_SSID = "";

// Lozinka konfiguracijske WiFi mreže.
// U produkciji koristi jedinstvenu lozinku po uređaju.
const char* AP_PASSWORD = "Korisnik123";

// IP adresa konfiguracijskog portala.
IPAddress AP_IP(192, 168, 73, 84);

// Gateway konfiguracijskog portala.
IPAddress AP_GATEWAY(192, 168, 73, 84);

// Maska podmreže.
IPAddress AP_SUBNET(255, 255, 255, 0);

// GPIO za konfiguracijsku tipku.
const int CONFIG_BUTTON_PIN = 27;


// Igranje sa pinom, vremenom i relejima
const int relayPin = 26;
bool relayState = false;


// Vrijeme držanja tipke za pokretanje konfiguracije.
const unsigned long BUTTON_HOLD_TIME = 5000;

// Maksimalno vrijeme pokušaja WiFi povezivanja.
const unsigned long WIFI_TIMEOUT = 20000;

// ======================================================
// 4. OBJEKTI
// ======================================================

// HTTP server konfiguracijskog portala na portu 80.
WebServer server(80);

// DNS server za Captive Portal.
DNSServer dnsServer;

// Objekt za spremanje WiFi podataka.
Preferences preferences;

// HTTP klijent za običnu HTTP komunikaciju.
WiFiClient wifiClient;

// HTTPS klijent za sigurnu komunikaciju.
WiFiClientSecure secureClient;

// ======================================================
// 5. GLOBALNE VARIJABLE
// ======================================================

// Spremljeni WiFi SSID.
String savedSSID = "";

// Spremljena WiFi lozinka.
String savedPassword = "";

// Označava radi li konfiguracijski portal.
bool portalActive = false;

// Vrijeme posljednjeg API zahtjeva.
unsigned long previousApiMillis = 0;

// Vrijeme početka držanja konfiguracijske tipke.
unsigned long buttonPressStart = 0;

// Označava je li tipka već aktivirala portal.
bool buttonTriggered = false;

// ======================================================
// 6. PROVJERA TOKENA
// ======================================================

// Provjerava ima li token točno 64 heksadecimalna znaka.
bool validateDeviceToken() {

  // Provjerava duljinu tokena.
  if (strlen(DEVICE_TOKEN) != 64) {

    // Vraća grešku ako duljina nije 64.
    return false;
  }

  // Prolazi kroz svaki znak tokena.
  for (int i = 0; i < 64; i++) {

    // Čita trenutni znak.
    char c = DEVICE_TOKEN[i];

    // Provjerava je li znak broj ili slovo a-f.
    bool valid =
      (c >= '0' && c <= '9') ||
      (c >= 'a' && c <= 'f') ||
      (c >= 'A' && c <= 'F');

    // Prekida ako znak nije heksadecimalan.
    if (!valid) {

      // Vraća neispravan rezultat.
      return false;
    }
  }

  // Token je ispravan.
  return true;
}

// ======================================================
// 7. HTML ESCAPE
// ======================================================

// Pretvara posebne znakove u siguran HTML tekst.
String htmlEscape(String value) {

  // Zamjenjuje znak &.
  value.replace("&", "&amp;");

  // Zamjenjuje znak <.
  value.replace("<", "&lt;");

  // Zamjenjuje znak >.
  value.replace(">", "&gt;");

  // Zamjenjuje dvostruke navodnike.
  value.replace("\"", "&quot;");

  // Vraća siguran tekst.
  return value;
}

// ======================================================
// 8. SPREMANJE WIFI PODATAKA
// ======================================================

// Sprema WiFi podatke u trajnu memoriju.
void saveWiFiCredentials(String ssid, String password) {

  // Otvara NVS prostor za pisanje.
  preferences.begin("wifi", false);

  // Sprema naziv WiFi mreže.
  preferences.putString("ssid", ssid);

  // Sprema WiFi lozinku.
  preferences.putString("password", password);

  // Zatvara NVS prostor.
  preferences.end();

  // Ispisuje potvrdu.
  Serial.println("WiFi podaci spremljeni.");
}

// ======================================================
// 9. UČITAVANJE WIFI PODATAKA
// ======================================================

// Učitava prethodno spremljene WiFi podatke.
bool loadWiFiCredentials() {

  // Otvara NVS prostor za čitanje.
  preferences.begin("wifi", true);

  // Učitava SSID.
  savedSSID = preferences.getString("ssid", "");

  // Učitava lozinku.
  savedPassword = preferences.getString("password", "");

  // Zatvara NVS prostor.
  preferences.end();

  // Provjerava postoji li spremljeni SSID.
  return savedSSID.length() > 0;
}

// ======================================================
// 10. WIFI POVEZIVANJE
// ======================================================

// Pokušava povezati ESP32 na zadanu WiFi mrežu.
bool connectToWiFi(String ssid, String password) {

  // Ispisuje informaciju o povezivanju.
  Serial.println("Povezivanje na WiFi...");

  // Odabire WiFi način rada.
  WiFi.mode(portalActive ? WIFI_AP_STA : WIFI_STA);

  // Pokreće povezivanje.
  WiFi.begin(ssid.c_str(), password.c_str());

  // Sprema početno vrijeme povezivanja.
  unsigned long startTime = millis();

  // Čeka povezivanje ili istek vremena.
  while (WiFi.status() != WL_CONNECTED &&
         millis() - startTime < WIFI_TIMEOUT) {

    // Ako portal radi, obrađuje DNS zahtjeve.
    if (portalActive) {
      dnsServer.processNextRequest();
    }

    // Čeka 250 milisekundi.
    delay(250);

    // Ispisuje točku u Serial Monitoru.
    Serial.print(".");
  }

  // Provjerava je li povezivanje uspjelo.
  if (WiFi.status() == WL_CONNECTED) {

    // Ispisuje uspješno povezivanje.
    Serial.println();
    Serial.println("WiFi povezan!");

    // Ispisuje lokalnu IP adresu.
    Serial.print("IP adresa: ");
    Serial.println(WiFi.localIP());

    // Vraća uspjeh.
    return true;
  }

  // Ispisuje grešku.
  Serial.println();
  Serial.println("WiFi povezivanje nije uspjelo!");

  // Vraća neuspjeh.
  return false;
}

// ======================================================
// 11. GENERIRANJE HTML STRANICE
// ======================================================

// Generira konfiguracijsku web stranicu.
String generateHTML() {

  // Kreira HTML dokument.
  String html = R"rawliteral(
<!DOCTYPE html>
<html lang="hr">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>ESP32 konfiguracija</title>
<style>
* { box-sizing: border-box; }
body {
  margin: 0;
  padding: 20px;
  background: #101827;
  color: white;
  font-family: Arial, sans-serif;
}
.container {
  max-width: 420px;
  margin: 40px auto;
  padding: 25px;
  background: #1d293b;
  border-radius: 14px;
}
h1 { font-size: 24px; }
p { color: #aab7c8; }
label {
  display: block;
  margin: 20px 0 8px;
}
select, input {
  width: 100%;
  padding: 13px;
  background: #101827;
  color: white;
  border: 1px solid #42516a;
  border-radius: 8px;
  font-size: 16px;
}
button {
  width: 100%;
  padding: 14px;
  margin-top: 20px;
  background: #16865d;
  color: white;
  border: none;
  border-radius: 8px;
  font-size: 16px;
}
.refresh { background: #34445c; }
</style>
</head>
<body>
<div class="container">
<h1>ESP32 konfiguracija</h1>
<p>Uređaj: DEVICE_SERIAL_PLACEHOLDER</p>
<p>Odaberi WiFi mrežu.</p>
<form action="/save" method="POST">
<label>WiFi mreža</label>
<select name="ssid" required>
NETWORK_OPTIONS
</select>
<label>WiFi lozinka</label>
<input type="password" name="password"
placeholder="WiFi lozinka" autocomplete="new-password">
<button type="submit">Spremi i poveži</button>
</form>
<form action="/scan" method="GET">
<button class="refresh">Osvježi mreže</button>
</form>
</div>
</body>
</html>
)rawliteral";

  // Umeće serijski broj u HTML.
  html.replace("DEVICE_SERIAL_PLACEHOLDER", DEVICE_SERIAL);

  // Pokreće skeniranje WiFi mreža.
  int networkCount = WiFi.scanNetworks();

  // Kreira popis HTML opcija.
  String options = "";

  // Prolazi kroz pronađene mreže.
  for (int i = 0; i < networkCount; i++) {

    // Čita naziv mreže.
    String ssid = WiFi.SSID(i);

    // Preskače mreže bez naziva.
    if (ssid.length() == 0) {
      continue;
    }

    // Dodaje naziv mreže u HTML.
    options += "<option value=\"" + htmlEscape(ssid) + "\">";

    // Dodaje naziv i jačinu signala.
    options += htmlEscape(ssid);
    options += " (" + String(WiFi.RSSI(i)) + " dBm)";

    // Zatvara HTML opciju.
    options += "</option>";
  }

  // Prikazuje poruku ako nema mreža.
  if (options.length() == 0) {
    options = "<option value=\"\">Nema mreza</option>";
  }

  // Umeće popis mreža u HTML.
  html.replace("NETWORK_OPTIONS", options);

  // Briše rezultat skeniranja iz memorije.
  WiFi.scanDelete();

  // Vraća HTML dokument.
  return html;
}

// ======================================================
// 12. HTTP HANDLERI KONFIGURACIJSKOG PORTALA
// ======================================================

// Prikazuje početnu stranicu.
void handleRoot() {

  // Generira HTML.
  String html = generateHTML();

  // Šalje HTML pregledniku.
  server.send(200, "text/html; charset=utf-8", html);
}

// Osvježava popis mreža.
void handleScan() {

  // Preusmjerava preglednik na početnu stranicu.
  server.sendHeader("Location", "/", true);

  // Šalje HTTP preusmjeravanje.
  server.send(302, "text/plain", "");
}

// ======================================================
// 13. SPREMANJE I TESTIRANJE WIFI PODATAKA
// ======================================================

// Obrađuje podatke iz konfiguracijskog obrasca.
void handleSave() {

  // Provjerava postoji li SSID.
  if (!server.hasArg("ssid")) {

    // Vraća HTTP grešku.
    server.send(400, "text/plain", "SSID nedostaje.");

    // Prekida funkciju.
    return;
  }

  // Čita novi SSID.
  String newSSID = server.arg("ssid");

  // Čita novu lozinku.
  String newPassword = server.arg("password");

  // Provjerava duljinu SSID-a.
  if (newSSID.length() == 0 || newSSID.length() > 32) {

    // Vraća grešku.
    server.send(400, "text/plain", "Neispravan SSID.");

    // Prekida funkciju.
    return;
  }

  // Dopušta otvorenu mrežu ili WPA lozinku od 8 do 63 znaka.
  if (newPassword.length() != 0 &&
      (newPassword.length() < 8 || newPassword.length() > 63)) {

    // Vraća grešku.
    server.send(400, "text/plain", "Neispravna lozinka.");

    // Prekida funkciju.
    return;
  }

  // Ispisuje odabranu mrežu.
  Serial.println("Odabrana mreza: " + newSSID);

  // Pokušava povezivanje na novu mrežu.
  bool connected = connectToWiFi(newSSID, newPassword);

  // Provjerava je li povezivanje uspjelo.
  if (connected) {

    // Sprema podatke tek nakon uspješnog povezivanja.
    saveWiFiCredentials(newSSID, newPassword);

    // Šalje potvrdu pregledniku.
    server.send(
      200,
      "text/html",
      "<h2>WiFi uspjesno povezan!</h2><p>ESP32 se ponovno pokrece.</p>"
    );

    // Čeka slanje odgovora pregledniku.
    delay(1500);

    // Zaustavlja DNS server.
    dnsServer.stop();

    // Zaustavlja konfiguracijski web server.
    server.stop();

    // Isključuje Access Point.
    WiFi.softAPdisconnect(true);

    // Prebacuje uređaj u WiFi stanica način rada.
    WiFi.mode(WIFI_STA);

    // Ponovno pokreće ESP32.
    ESP.restart();

  } else {

    // Šalje grešku pregledniku.
    server.send(
      400,
      "text/html",
      "<h2>Povezivanje nije uspjelo.</h2><a href='/'>Pokusaj ponovno</a>"
    );
  }
}

// Preusmjerava nepoznate URL adrese.
void handleNotFound() {

  // Postavlja adresu konfiguracijske stranice.
  server.sendHeader("Location", "http://192.168.73.84/", true);

  // Šalje preusmjeravanje.
  server.send(302, "text/plain", "");
}

// ======================================================
// 14. POKRETANJE CAPTIVE PORTALA
// ======================================================

// Pokreće konfiguracijsku WiFi mrežu.
void startConfigPortal() {

  // Provjerava je li portal već aktivan.
  if (portalActive) {
    return;
  }

  // Označava da portal radi.
  portalActive = true;

  // Generira naziv Access Pointa.
  AP_SSID = "SmartGrowBox-" + String(DEVICE_SERIAL).substring(String(DEVICE_SERIAL).length() - 6);

  // Ispisuje status.
  Serial.println("Pokretanje konfiguracijskog portala.");

  // Omogućuje Access Point i WiFi stanicu.
  WiFi.mode(WIFI_AP_STA);

  // Postavlja IP adresu Access Pointa.
  WiFi.softAPConfig(AP_IP, AP_GATEWAY, AP_SUBNET);

  // Pokreće konfiguracijsku WiFi mrežu.
  bool apStarted = WiFi.softAP(AP_SSID.c_str(), AP_PASSWORD);

  // Provjerava uspješno pokretanje.
  if (!apStarted) {

    // Ispisuje grešku.
    Serial.println("Access Point greska!");

    // Prekida funkciju.
    return;
  }

  // Pokreće DNS server.
  dnsServer.start(53, "*", AP_IP);

  // Registrira početnu stranicu.
  server.on("/", HTTP_GET, handleRoot);

  // Registrira osvježavanje mreža.
  server.on("/scan", HTTP_GET, handleScan);

  // Registrira spremanje WiFi podataka.
  server.on("/save", HTTP_POST, handleSave);

  // Registrira Android Captive Portal provjeru.
  server.on("/generate_204", HTTP_GET, handleRoot);

  // Registrira iOS Captive Portal provjeru.
  server.on("/hotspot-detect.html", HTTP_GET, handleRoot);

  // Registrira Windows Captive Portal provjeru.
  server.on("/connecttest.txt", HTTP_GET, handleRoot);

  // Registrira nepoznate adrese.
  server.onNotFound(handleNotFound);

  // Pokreće HTTP server.
  server.begin();

  // Ispisuje naziv mreže.
  Serial.println("WiFi mreza: " + AP_SSID);

  // Ispisuje IP adresu.
  Serial.println("Adresa: http://192.168.73.84");

}

// ======================================================
// 15. KONFIGURACIJSKA TIPKA
// ======================================================

// Aktivira portal nakon držanja tipke 5 sekundi.
void checkConfigButton() {

  // Čita stanje tipke.
  bool pressed = digitalRead(CONFIG_BUTTON_PIN) == LOW;

  // Registrira početak pritiska.
  if (pressed && buttonPressStart == 0) {

    // Sprema početno vrijeme.
    buttonPressStart = millis();
  }

  // Resetira mjerenje nakon puštanja tipke.
  if (!pressed) {

    // Briše vrijeme pritiska.
    buttonPressStart = 0;

    // Omogućuje novo aktiviranje.
    buttonTriggered = false;
  }

  // Provjerava je li tipka držana 5 sekundi.
  if (pressed &&
      !buttonTriggered &&
      millis() - buttonPressStart >= BUTTON_HOLD_TIME) {

    // Označava da je tipka aktivirana.
    buttonTriggered = true;

    // Pokreće konfiguracijski portal.
    startConfigPortal();
  }
}

// ======================================================
// 16. POMOĆNE JSON FUNKCIJE
// ======================================================

// Ispisuje jednu JSON vrijednost u Serial Monitor.
// Obične tekstualne vrijednosti ispisuje bez navodnika,
// dok brojeve, bool vrijednosti, objekte i polja ispisuje kao JSON.
void printJsonField(const char* label, JsonVariantConst value) {
  Serial.print(label);
  Serial.print(": ");

  if (value.isNull()) {
    Serial.println("null / polje ne postoji");
    return;
  }

  if (value.is<const char*>()) {
    Serial.println(value.as<const char*>());
    return;
  }

  if (value.is<JsonObjectConst>() || value.is<JsonArrayConst>()) {
    Serial.println();
    serializeJsonPretty(value, Serial);
    Serial.println();
    return;
  }

  serializeJson(value, Serial);
  Serial.println();
}

// Ispisuje cijeli objekt ili polje u čitljivom JSON obliku.
// Koristi se za ispis controlSettings.relay.
void printCompleteJsonObject(const char* label, JsonVariantConst value) {
  Serial.println();
  Serial.println(label);
  Serial.println("----------------------------------------");

  if (value.isNull()) {
    Serial.println("null / polje ne postoji");
  } else {
    serializeJsonPretty(value, Serial);
    Serial.println();
  }

  Serial.println("----------------------------------------");
}

// Ispisuje temperaturni prag iz JSON-a u °C s dvije decimale.
// Ako vrijednost nedostaje ili nije broj, ispisuje objašnjenje umjesto lažne vrijednosti.
void printVentilationTemperature(const char* label, JsonVariantConst value) {
  Serial.print(label);
  Serial.print(": ");

  if (!value.is<float>() || !isfinite(value.as<float>())) {
    Serial.println(value.isNull() ? "nije poslan" : "neispravna vrijednost");
    return;
  }

  Serial.print(value.as<float>(), 2);
  Serial.println(" C");
}

// ======================================================
// 18. NODE.JS REST API - DOHVAĆANJE I IZDVAJANJE JSON PODATAKA
// ======================================================

// Dohvaća podatke sa Node.js servera i izdvaja tražena polja.
void getServerData() {

  // Provjerava WiFi vezu.
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Nema WiFi veze!");
    return;
  }

  // Kreira HTTP klijent.
  HTTPClient http;

  // Provjerava koristi li URL HTTPS.
  bool isHTTPS = String(API_URL).startsWith("https://");

  // Otvara vezu prema serveru.
  bool initialized = false;

  if (isHTTPS) {
    // PRIVREMENO: prihvaća svaki certifikat.
    // Za produkciju zamijeni ovo provjerom CA certifikata.
    secureClient.setInsecure();
    initialized = http.begin(secureClient, API_URL);
  } else {
    initialized = http.begin(wifiClient, API_URL);
  }

  // Provjerava je li veza inicijalizirana.
  if (!initialized) {
    Serial.println("HTTP inicijalizacija nije uspjela!");
    return;
  }

  // Postavlja vrijeme čekanja odgovora.
  http.setTimeout(HTTP_TIMEOUT);

  // Kreira Bearer Token zaglavlje.
  String authorization = "Bearer " + String(DEVICE_TOKEN);

  // Dodaje Authorization i Accept zaglavlja.
  http.addHeader("Authorization", authorization);
  http.addHeader("Accept", "application/json");

  // Ispisuje informacije o zahtjevu.
  Serial.println();
  Serial.println("NODE.JS API ZAHTJEV");
  Serial.println(API_URL);
  Serial.println(DEVICE_SERIAL);

  // Šalje HTTP GET zahtjev.
  int httpCode = http.GET();

  // Ispisuje HTTP status.
  Serial.print("HTTP status: ");
  Serial.println(httpCode);

  // Obrada uspješnog HTTP odgovora.
  if (httpCode == HTTP_CODE_OK) {

    // Preuzima JSON odgovor.
    String payload = http.getString();

    // // Ispisuje cijeli primljeni JSON.
    // Serial.println();
    // Serial.println("CIJELI JSON ODGOVOR:");
    // Serial.println("========================================");
    // Serial.println(payload);
    // Serial.println("========================================");

    // Kreira dokument za parsiranje JSON-a.
    JsonDocument doc;

    // Parsira JSON tekst.
    DeserializationError error = deserializeJson(doc, payload);

    // Provjerava rezultat parsiranja.
    if (error) {
      Serial.print("JSON greska: ");
      Serial.println(error.c_str());
      http.end();
      return;
    }


    // ODE SE VRŠI PARSING IZ JSON DOKUMENTA PODATAK PO PODATAK

    // USER
    const char* userId = doc["user"]["id"];
    const char* userName = doc["user"]["name"];
    const char* userEmail = doc["user"]["email"];
    const char* userRole = doc["user"]["role"];
    bool userIsActive = doc["user"]["isActive"];

    // DEVICE
    const char* deviceId = doc["device"]["id"];
    const char* deviceMacAddress = doc["device"]["macAddress"];
    const char* deviceName = doc["device"]["name"];
    bool deviceIsActive = doc["device"]["isActive"];

    // CONTROLS LIGHT
    bool lightEnabled = doc["device"]["controlSettings"]["light"]["enabled"];
    String lightOnTime = doc["device"]["controlSettings"]["light"]["onTime"];
    String lightOffTime = doc["device"]["controlSettings"]["light"]["offTime"];

    // CONTROLS RELAYS
    bool relayMode = doc["device"]["controlSettings"]["light"]["enabled"];
    String relayTurnOnTemperatureC = doc["device"]["controlSettings"]["relay"]["turnOnTemperatureC"];
    String relayTurnOffTemperatureC = doc["device"]["controlSettings"]["relay"]["turnOffTemperatureC"];

    // dodjeljivanje varijabli glavnoj funkciji
    timerRasvjeta = relayMode;
    timerOn = lightOnTime;
    timerOff = lightOffTime;

    relayOnTemp = relayTurnOnTemperatureC;
    relayOffTemp = relayTurnOffTemperatureC;


    // Ispisuje parsirane podatke korisnika
    Serial.println();
    Serial.println("KORISNIČKI PODACI");
    Serial.println("========================================");
    Serial.print("ID Korisnika: ");
    Serial.println(userId);
    Serial.print("Korisnik: ");
    Serial.println(userName);
    Serial.print("Email: ");
    Serial.println(userEmail);
    Serial.print("Tip korisnika: ");
    Serial.println(userRole);
    Serial.print("Aktivan korisnik: ");
    Serial.println(userIsActive);
    Serial.println("========================================");
    Serial.println();

    Serial.println();
    Serial.println("O UREĐAJU");
    Serial.println("========================================");
    Serial.print("ID Uređaja: ");
    Serial.println(deviceId);
    Serial.print("Mac adresa ređaja: ");
    Serial.println(deviceMacAddress);
    Serial.print("Naziv uređaja: ");
    Serial.println(deviceName);
    Serial.print("Aktivan uređaj: ");
    Serial.println(deviceIsActive);
    Serial.println("========================================");
    Serial.println();

    Serial.println();
    Serial.println("KONTROLA SVJETLA");
    Serial.println("========================================");
    Serial.print("Timer ukljkučen: ");
    Serial.println(lightEnabled);
    Serial.print("Vrijeme uključivanja: ");
    Serial.println(lightOnTime);
    Serial.print("Vrijeme isključivanja: ");
    Serial.println(lightOffTime);
    Serial.println("========================================");
    Serial.println();

    Serial.println();
    Serial.println("KONTROLA VENTILACIJE");
    Serial.println("========================================");
    Serial.print("Mod releja: ");
    Serial.println(relayMode);
    Serial.print("Temperatura uključivanja ispuha: ");
    Serial.println(relayTurnOnTemperatureC);
    Serial.print("Temperatura uključivanja upuha: ");
    Serial.println(relayTurnOffTemperatureC);
    Serial.println("========================================");
    Serial.println();

    // Provjerava je li API javio uspjeh.
    bool success = doc["success"] | false;

    if (!success) {
      // Serial.println("Server je vratio success=false.");
      // printJsonField("Poruka servera", doc["message"]);
      http.end();
      return;
    }

    // Dohvaća reference na glavne objekte JSON dokumenta.
    JsonVariantConst user = doc["user"];
    JsonVariantConst device = doc["device"];
    JsonVariantConst latestReadings = doc["latestReadings"];
    JsonVariantConst controlSettings = doc["controlSettings"];

    // -------------------------------------------------- 5VH6W4282D6225WE
    // USER PODACI
    // --------------------------------------------------

    Serial.println();
    Serial.println("========== USER ==========");

    printJsonField("user.name", user["name"]);
    printJsonField("user.email", user["email"]);
    printJsonField("user.role", user["role"]);
    printJsonField("user.isActive", user["isActive"]);

    // --------------------------------------------------
    // DEVICE PODACI
    // --------------------------------------------------

    Serial.println();
    Serial.println("========== DEVICE ==========");

    printJsonField("device.id", device["id"]);
    printJsonField("device.macAddress", device["macAddress"]);
    printJsonField("device.name", device["name"]);
    printJsonField("device.isActive", device["isActive"]);

    // --------------------------------------------------
    // LATEST READINGS - OČITANJA SENZORA
    // --------------------------------------------------

    Serial.println();
    Serial.println("========== LATEST READINGS ==========");

    // Ispisuje se temperatura koju je server vratio u latestReadings.
    printJsonField(
      "latestReadings.temperatureC",
      latestReadings["temperatureC"]
    );

    printJsonField(
      "latestReadings.humidityPercent",
      latestReadings["humidityPercent"]
    );

    printJsonField(
      "latestReadings.soilMoisture1Percent",
      latestReadings["soilMoisture1Percent"]
    );

    printJsonField(
      "latestReadings.soilMoisture2Percent",
      latestReadings["soilMoisture2Percent"]
    );

    printJsonField(
      "latestReadings.soilMoisture3Percent",
      latestReadings["soilMoisture3Percent"]
    );

    printJsonField(
      "latestReadings.soilMoisture4Percent",
      latestReadings["soilMoisture4Percent"]
    );

    // --------------------------------------------------
    // CONTROL SETTINGS - CIJELI RELAY OBJEKT
    // --------------------------------------------------

    // Ispisuje cijeli controlSettings.relay objekt,
    // uključujući sva njegova podpolja i njihove vrijednosti.
    printCompleteJsonObject(
      "controlSettings.relay - CIJELI OBJEKT",
      controlSettings["relay"]
    );

    // Ispisuje pragove paljenja i gašenja ventilacije iz JSON-a.
    JsonVariantConst relaySettings = controlSettings["relay"];
    printVentilationTemperature(
      "Temperatura paljenja ventilacije (turnOnTemperatureC)",
      relaySettings["turnOnTemperatureC"]
    );
    printVentilationTemperature(
      "Temperatura gašenja ventilacije (turnOffTemperatureC)",
      relaySettings["turnOffTemperatureC"]
    );
    printJsonField(
      "controlSettings.relay.turnOnTemperatureC",
      relaySettings["turnOnTemperatureC"]
    );
    printJsonField(
      "controlSettings.relay.turnOffTemperatureC",
      relaySettings["turnOffTemperatureC"]
    );

    // Ispis završetka obrade.
    Serial.println();
    Serial.println("JSON PODACI USPJESNO IZDVOJENI.");

  } else {

    // Ispisuje grešku HTTP zahtjeva.
    Serial.println("HTTP ZAHTJEV NIJE USPJEO!");
    Serial.println(http.errorToString(httpCode));

    // Razlikuje grešku autentifikacije od ostalih grešaka.
    if (httpCode == 401 || httpCode == 403) {
      Serial.println("Server je odbio Bearer token.");
    } else if (httpCode < 0) {
      Serial.println("Server nije dostupan.");
    } else {
      Serial.print("HTTP greska: ");
      Serial.println(httpCode);
    }

  }

  // Zatvara HTTP vezu i oslobađa resurse.
  http.end();
}

// ======================================================
// 19. NODE.JS REST API - SLANJE TELEMETRIJE POST METODOM
// ======================================================

// Salje ocitanja senzora Node.js serveru HTTP POST metodom.
// Za autentifikaciju koristi serijski broj ESP32 kao Bearer token.
// JSON tijelo zahtjeva sadrzi temperaturu, vlagu zraka i cetiri
// ocitanja vlage tla.
void sendTelemetryData() {

  // Provjerava je li ESP32 povezan na WiFi mrezu.
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("POST nije poslan: nema WiFi veze.");
    return;
  }

  // Kreira HTTP klijent za slanje POST zahtjeva.
  HTTPClient http;

  // Provjerava koristi li adresa HTTPS protokol.
  bool isHTTPS = String(TELEMETRY_API_URL).startsWith("https://");

  // Varijabla oznacava je li HTTP veza uspjesno otvorena.
  bool initialized = false;

  if (isHTTPS) {

    // PRIVREMENO prihvaca svaki HTTPS certifikat.
    // Za produkciju treba koristiti provjeru CA certifikata.
    secureClient.setInsecure();

    // Otvara HTTPS vezu.
    initialized = http.begin(secureClient, TELEMETRY_API_URL);

  } else {

    // Otvara obicnu HTTP vezu prema lokalnom Node.js serveru.
    initialized = http.begin(wifiClient, TELEMETRY_API_URL);
  }

  // Prekida funkciju ako veza nije uspjesno otvorena.
  if (!initialized) {
    Serial.println("POST HTTP inicijalizacija nije uspjela!");
    return;
  }

  // Postavlja maksimalno vrijeme cekanja odgovora servera.
  http.setTimeout(HTTP_TIMEOUT);

  // Kreira Authorization zaglavlje.
  // DEVICE_SERIAL je serijski broj ESP32 i istovremeno Bearer token.
  String authorization = "Bearer " + String(DEVICE_SERIAL);

  // Dodaje Bearer token u HTTP zaglavlje.
  http.addHeader("Authorization", authorization);

  // Oznacava da je tijelo zahtjeva JSON.
  http.addHeader("Content-Type", "application/json");

  // Trazi JSON odgovor od Node.js servera.
  http.addHeader("Accept", "application/json");

  // Kreira JSON dokument koji ce biti poslan serveru.
  JsonDocument telemetryDoc;

  // Temperatura zraka u stupnjevima Celzija.
  telemetryDoc["temperatureC"] = sensorTemperature;

  // Relativna vlaga zraka u postocima.
  telemetryDoc["humidityPercent"] = sensorHumidity;

  // Vlaga tla - senzor broj 1.
  telemetryDoc["soilMoisture1Percent"] = 11.1;

  // Vlaga tla - senzor broj 2.
  telemetryDoc["soilMoisture2Percent"] = 22.2;

  // Vlaga tla - senzor broj 3.
  telemetryDoc["soilMoisture3Percent"] = 33.3;

  // Vlaga tla - senzor broj 4.
  telemetryDoc["soilMoisture4Percent"] = 44.4;

  // Pretvara JSON dokument u tekst koji se salje HTTP POST zahtjevom.
  String requestBody;
  serializeJson(telemetryDoc, requestBody);

  // Ispisuje osnovne informacije o zahtjevu.
  Serial.println();
  Serial.println("========== TELEMETRY POST ==========");
  Serial.print("API adresa: ");
  Serial.println(TELEMETRY_API_URL);

  // Ne ispisuje stvarni token radi sigurnosti.
  Serial.println("Authorization: Bearer [TOKEN]");
  Serial.println("JSON podaci koji se salju:");

  // Ispisuje JSON u citljivom obliku.
  Serial.println("----------------------------------------");
  serializeJsonPretty(telemetryDoc, Serial);
  Serial.println();
  Serial.println("----------------------------------------");

  // Salje JSON podatke serveru HTTP POST metodom.
  int httpCode = http.POST(requestBody);

  // Ispisuje HTTP status koji je vratio server.
  Serial.print("POST HTTP status: ");
  Serial.println(httpCode);

  // Preuzima tijelo odgovora servera.
  // Ovo je korisno i kod uspjeha i kod greske, primjerice 400 ili 401.
  String response = http.getString();

  // Ispisuje odgovor Node.js servera.
  Serial.println("ODGOVOR NODE.JS SERVERA:");

  if (response.length() > 0) {
    Serial.println(response);
  } else {
    Serial.println("(Server nije vratio tijelo odgovora.)");
  }

  // Obraduje sve uspjesne HTTP statuse iz raspona 200-299.
  if (httpCode >= 200 && httpCode < 300) {

    Serial.println("TELEMETRIJA USPJESNO POSLANA.");

  } else {

    // Ispisuje detalj transportne greske ako je status negativan.
    if (httpCode < 0) {
      Serial.print("HTTP greska: ");
      Serial.println(http.errorToString(httpCode));

    // Posebno oznacava gresku autentifikacije.
    } else if (httpCode == 401 || httpCode == 403) {
      Serial.println("Server je odbio Bearer token.");

    // Prikazuje ostale HTTP greske.
    } else {
      Serial.print("POST HTTP greska: ");
      Serial.println(httpCode);
    }
  }

  // Zatvara HTTP vezu i oslobada resurse.
  http.end();
}



















// =====================================
// FUNKCIJA ZA AUTOMATSKO UPRAVLJANJE
// =====================================

void rasvjeta() {

    // Aktualni sat i minuta
    int currentHour = vrijemeSada.substring(12, 14).toInt();
    int currentMinute = vrijemeSada.substring(15, 17).toInt();

    // Pretvori ON vrijeme u sate i minute
    int onHour = timerOn.substring(0, 2).toInt();
    int onMinute = timerOn.substring(3, 5).toInt();

    // Pretvori OFF vrijeme u sate i minute
    int offHour = timerOff.substring(0, 2).toInt();
    int offMinute = timerOff.substring(3, 5).toInt();

    // Pretvori vrijeme u ukupne minute dana
    int currentTime = currentHour * 60 + currentMinute;
    int onTime = onHour * 60 + onMinute;
    int offTime = offHour * 60 + offMinute;

    // Provjera vremena uključivanja
    if (currentTime == onTime) {

        digitalWrite(relayPin, HIGH);
        relayState = true;

        Serial.println("");
        Serial.println("RAD SA RASVJETOM");
        Serial.println("========================================");
        Serial.print("Rasvjeta uključena ");
        Serial.println(vrijemeSada);
        Serial.println("========================================");
        Serial.println("");
    }

    // Provjera vremena isključivanja
    if (currentTime == offTime) {

        digitalWrite(relayPin, LOW);
        relayState = false;

        Serial.println("");
        Serial.println("RAD SA RASVJETOM");
        Serial.println("========================================");
        Serial.print("Rasvjeta isključena ");
        Serial.println(vrijemeSada);
        Serial.println("========================================");
        Serial.println("");
    }
}

// REAL TIME CLOCK
void updateInternetTime() {

    // Izvršavanje svakih 60 sekundi
    if (millis() - lastNtpUpdate < NTP_UPDATE_INTERVAL && timeSynced) {
        return;
    }

    lastNtpUpdate = millis();

    // Postavljanje vremenske zone i NTP servera
    configTzTime(
        TIME_ZONE,
        NTP_SERVER_1,
        NTP_SERVER_2,
        NTP_SERVER_3
    );

    struct tm timeInfo;

    if (getLocalTime(&timeInfo, 5000)) {

        char buffer[30];

        strftime(
            buffer,
            sizeof(buffer),
            "%d.%m.%Y. %H:%M:%S",
            &timeInfo
        );

        currentTimestamp = String(buffer);

        timeSynced = true;



        // Serial.println("");
        // Serial.println("VRIJEME SA INTERNETA");
        // Serial.println("========================================");
        // Serial.print("Točno vrijeme: ");
        // Serial.println(currentTimestamp);
        // Serial.println("========================================");
        // Serial.println("");

        vrijemeSada = currentTimestamp;

    } else {

        timeSynced = false;

        Serial.println("[NTP] Sinkronizacija nije uspjela!");

    }
}

// FUNKCIJA ZA RAD SA VENTILACIJOM

void ventilacija() {

    int result = dht11.readTemperatureHumidity(sensorTemperature, sensorHumidity);

    if (result == 0) {
        Serial.println("");
        Serial.println("RAD SA VENTILACIJOM");
        Serial.println("========================================");
        Serial.print("Temperatura: ");
        Serial.print(sensorTemperature);
        Serial.print(" °C\tVlaga: ");
        Serial.print(sensorHumidity);
        Serial.println(" %");

        if (sensorTemperature >= relayOnTemp.toInt()) {
          Serial.println("Ispuh uključen");
            digitalWrite(ISPUH, HIGH);
        } else {
          Serial.println("Ispuh isključen");
            digitalWrite(ISPUH, LOW);
        }

        if (sensorTemperature >= relayOffTemp.toInt()) {
          Serial.println("Upuh uključen");
          digitalWrite(UPUH, HIGH);
        } else {
          Serial.println("Upuh isključen");
          digitalWrite(UPUH, LOW);
        }

        Serial.println("========================================");
        Serial.println("");

    } else {
        Serial.println(DHT11::getErrorString(result));
    }
}





























// ======================================================
// 20. SETUP
// ======================================================

// Izvršava se jednom nakon pokretanja ESP32.
void setup() {

  // Pokreće Serial Monitor.
  Serial.begin(115200);

  // Igranje sa vremenom relejima i pinovima
  pinMode(relayPin, OUTPUT);
  digitalWrite(relayPin, LOW);

  // Postavlja konfiguracijsku tipku s internim pull-upom.
  pinMode(CONFIG_BUTTON_PIN, INPUT_PULLUP);

  // Postavljanje pinova za ventilaciju
  pinMode(ISPUH, OUTPUT);
  pinMode(UPUH, OUTPUT);

  digitalWrite(ISPUH, LOW);
  digitalWrite(UPUH, LOW);

  // Ispisuje početnu poruku.
  Serial.println();
  Serial.println("ESP32 POKRENUT");

  // Provjerava ispravnost 64-znamenkastog tokena.
  if (!validateDeviceToken()) {

    // Ispisuje grešku tokena.
    Serial.println("GRESKA: TOKEN MORA IMATI 64 HEX ZNAKA!");

    // Zaustavlja daljnji rad programa.
    while (true) {

      // Čeka bez daljnjeg izvršavanja.
      delay(1000);
    }
  }

  // Ispisuje serijski broj bez otkrivanja tokena.
  Serial.println("Token format: ispravan (64 hex znaka)");

  // Učitava spremljene WiFi podatke.
  bool credentialsExist = loadWiFiCredentials();

  // Provjerava je li konfiguracijska tipka pritisnuta pri pokretanju.
  bool forceConfig = digitalRead(CONFIG_BUTTON_PIN) == LOW;

  // Provjerava postoje li WiFi podaci.
  if (credentialsExist && !forceConfig) {

    // Pokušava povezivanje na spremljenu mrežu.
    bool connected = connectToWiFi(savedSSID, savedPassword);

    // Provjerava uspješnost povezivanja.
    if (connected) {

      // Ispisuje normalni način rada.
      Serial.println("NORMALNI NACIN RADA");

      // Postavlja vrijeme početnog API zahtjeva.
      previousApiMillis = millis() - API_INTERVAL;

      // Završava setup.
      return;
    }
  }

  // Ako nema WiFi podataka ili veza nije uspjela...
  Serial.println("Pokrecem konfiguraciju.");

  // Pokreće konfiguracijski portal.
  startConfigPortal();
}

// ======================================================
// 21. LOOP
// ======================================================

// Neprekidno se izvršava nakon setup funkcije.
void loop() {

  // Ako konfiguracijski portal radi...
  if (portalActive) {

    // Obrađuje DNS zahtjeve.
    dnsServer.processNextRequest();

    // Obrađuje HTTP zahtjeve.
    server.handleClient();

    // Provjerava konfiguracijsku tipku.
    checkConfigButton();

    // Kratka pauza.
    delay(2);

    // Preskače normalnu API komunikaciju.
    return;
  }

  // Provjerava konfiguracijsku tipku.
  checkConfigButton();

  // Bilježi trenutno vrijeme.
  unsigned long currentMillis = millis();

  // Provjerava je li vrijeme za novi API zahtjev.
  if (currentMillis - previousApiMillis >= API_INTERVAL) {

    // Sprema vrijeme zahtjeva.
    previousApiMillis = currentMillis;

    // Provjerava je li WiFi veza aktivna.
    if (WiFi.status() != WL_CONNECTED) {

      // Pokušava ponovno povezivanje na spremljenu mrežu.
      bool connected = connectToWiFi(savedSSID, savedPassword);

      // Ako povezivanje ne uspije...
      if (!connected) {

        // Pokreće konfiguracijski portal.
        startConfigPortal();

        // Završava ovu iteraciju.
        return;
      }
    }

    // Salje testna ocitanja senzora Node.js serveru POST metodom.
    sendTelemetryData();

    // Zadrzava postojece GET dohvacanje podataka sa servera.
    getServerData();
  
  
  
    updateInternetTime();

    if (timerRasvjeta == 1) {
      rasvjeta();
    } else {
      digitalWrite(relayPin, LOW);

      Serial.println("");
      Serial.println("RAD SA RASVJETOM");
      Serial.println("========================================");
      Serial.println("Tajmer rasvjete je trenutno onemogućen");
      Serial.println("========================================");
      Serial.println("");
    }

    ventilacija();
  }


  // Kratka pauza između iteracija.
  delay(10);
}
