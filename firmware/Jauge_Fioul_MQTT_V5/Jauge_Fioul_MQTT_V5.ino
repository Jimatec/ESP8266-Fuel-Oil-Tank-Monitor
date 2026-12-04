#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <ArduinoOTA.h>
#include <Updater.h>
#include <EEPROM.h>
#include <math.h>

// =========================
// WIFI
// =========================
#define WIFI_SSID       "YOUR_WIFI_SSID"
#define WIFI_PASSWORD   "YOUR_WIFI_PASSWORD"

IPAddress local_IP(192, 168, 1, 84);
IPAddress gateway(192, 168, 1, 1);
IPAddress subnet(255, 255, 255, 0);
IPAddress dns(192, 168, 1, 1);

// =========================
// MQTT
// =========================
#define MQTT_SERVER     "YOUR_MQTT_SERVER"
#define MQTT_PORT       1883
#define MQTT_USER       "YOUR_MQTT_USER"
#define MQTT_PASSWORD   "YOUR_MQTT_PASSWORD"

#define DEVICE_NAME     "Wemos_Fioul"
#define FRIENDLY_NAME   "Jauge Fioul"

// Page /update accessible sans authentification sur le reseau local.

// =========================
// JSN-SR
// =========================
#define TRIG_PIN D5
#define ECHO_PIN D6

// =========================
// EEPROM / CONFIG
// =========================
#define EEPROM_SIZE 512
#define CONFIG_MAGIC 0xBEEFCAFE

struct TankConfig {
  uint32_t magic;
  float longueur;
  float largeur;
  float hauteur;
  float offset;
  unsigned long measureIntervalMs;
};

TankConfig cfg;

// =========================
// MESURE / FILTRAGE
// =========================
const unsigned long MQTT_RECONNECT_MS = 5000;

// Adapté JSN-SR
const int NB_SAMPLES = 5;
const float MIN_DISTANCE_CM = 15.0;
const float MAX_DISTANCE_CM = 250.0;

// filtre moins agressif
const float ALPHA_NORMAL = 0.10;
const float ALPHA_LARGE_DELTA = 0.25;
const float LARGE_DELTA_CM = 12.0;

// =========================
// TOPICS MQTT
// =========================
const char* STATE_TOPIC = "homeassistant/jauge_fioul/state";

const char* DISCOVERY_DISTANCE_TOPIC = "homeassistant/sensor/jauge_fioul_distance/config";
const char* DISCOVERY_HEIGHT_TOPIC   = "homeassistant/sensor/jauge_fioul_hauteur/config";
const char* DISCOVERY_VOLUME_TOPIC   = "homeassistant/sensor/jauge_fioul_volume/config";
const char* DISCOVERY_PERCENT_TOPIC  = "homeassistant/sensor/jauge_fioul_percent/config";

// =========================
// OBJETS
// =========================
WiFiClient espClient;
PubSubClient client(espClient);
ESP8266WebServer server(80);

// =========================
// VARIABLES
// =========================
unsigned long lastMeasureTime = 0;
unsigned long lastMqttReconnectAttempt = 0;

bool firstMeasure = true;
float filteredDistance = 0.0;
int refillCandidateCount = 0;
float refillCandidateDistance = 0.0;
const float REFILL_THRESHOLD_CM = 3.0;
const float REFILL_CONFIRM_TOLERANCE_CM = 1.5;
const int REFILL_CONFIRM_COUNT = 3;

// Dernières valeurs calculées
float lastInstantDistanceCm = 0.0;
float lastMedianDistanceCm = 0.0;
float lastRawDistanceCm = 0.0;
float lastDistanceCm = 0.0;
float lastHauteurCm  = 0.0;
float lastVolumeL    = 0.0;
float lastPercent    = 0.0;
bool  lastMeasureValid = false;
bool webUpdateSuccess = false;
bool webUpdateFailed = false;
bool webRestartPending = false;
unsigned long webRestartAt = 0;
unsigned long lastMeasureTimestamp = 0;

// =========================
// OUTILS
// =========================
float clampFloat(float value, float minVal, float maxVal) {
  if (value < minVal) return minVal;
  if (value > maxVal) return maxVal;
  return value;
}

float sortAndMedian(float *arr, int size) {
  for (int i = 0; i < size - 1; i++) {
    for (int j = i + 1; j < size; j++) {
      if (arr[j] < arr[i]) {
        float tmp = arr[i];
        arr[i] = arr[j];
        arr[j] = tmp;
      }
    }
  }

  if (size % 2 == 1) return arr[size / 2];
  return (arr[size / 2 - 1] + arr[size / 2]) / 2.0;
}

String htmlHeader(const String& title) {
  String s;
  s += "<!DOCTYPE html><html><head><meta charset='utf-8'>";
  s += "<meta name='viewport' content='width=device-width,initial-scale=1'>";
  s += "<title>" + title + "</title>";
  s += "<style>";
  s += "body{font-family:Arial,sans-serif;max-width:760px;margin:20px auto;padding:0 14px;background:#f7f7f7;color:#222;}";
  s += "h1,h2{color:#111;}";
  s += ".card{background:#fff;border-radius:10px;padding:16px;margin:14px 0;box-shadow:0 2px 8px rgba(0,0,0,.08);}";
  s += "label{display:block;margin-top:10px;font-weight:bold;}";
  s += "input{width:100%;padding:10px;margin-top:4px;box-sizing:border-box;border:1px solid #ccc;border-radius:8px;}";
  s += "button,a.btn{display:inline-block;margin-top:14px;padding:10px 14px;border:none;border-radius:8px;background:#0b6efd;color:#fff;text-decoration:none;cursor:pointer;}";
  s += ".ok{color:green;font-weight:bold;}";
  s += ".bad{color:#b00020;font-weight:bold;}";
  s += "table{width:100%;border-collapse:collapse;}td{padding:8px;border-bottom:1px solid #ddd;vertical-align:top;}";
  s += "</style></head><body>";
  return s;
}

String htmlFooter() {
  return "</body></html>";
}

// =========================
// CONFIG
// =========================
void setDefaultConfig() {
  cfg.magic = CONFIG_MAGIC;
  cfg.longueur = 149.0;
  cfg.largeur = 148.0;
  cfg.hauteur = 138.0;
  cfg.offset = 3.5;
  cfg.measureIntervalMs = 120000; // 2 min
}

void saveConfig() {
  EEPROM.put(0, cfg);
  EEPROM.commit();
  Serial.println("Configuration sauvegardee en EEPROM");
}

void loadConfig() {
  EEPROM.begin(EEPROM_SIZE);
  EEPROM.get(0, cfg);

  if (cfg.magic != CONFIG_MAGIC ||
      isnan(cfg.longueur) || isnan(cfg.largeur) || isnan(cfg.hauteur) || isnan(cfg.offset) ||
      cfg.longueur <= 0 || cfg.largeur <= 0 || cfg.hauteur <= 0 ||
      cfg.measureIntervalMs < 5000 || cfg.measureIntervalMs > 86400000UL) {
    Serial.println("Configuration invalide, chargement des valeurs par defaut");
    setDefaultConfig();
    saveConfig();
  } else {
    Serial.println("Configuration chargee depuis EEPROM");
  }

  Serial.printf("Cuve: %.1f x %.1f x %.1f cm, offset=%.1f cm, intervalle=%lu ms\n",
                cfg.longueur, cfg.largeur, cfg.hauteur, cfg.offset, cfg.measureIntervalMs);
}

// =========================
// WIFI
// =========================
void setupWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.hostname(DEVICE_NAME);

  if (!WiFi.config(local_IP, gateway, subnet, dns)) {
    Serial.println("Erreur configuration IP fixe");
  }

  Serial.printf("Connexion WiFi a %s", WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  int timeout = 0;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    timeout++;
    if (timeout > 60) {
      Serial.println("\nTimeout WiFi, restart...");
      ESP.restart();
    }
  }

  Serial.println();
  Serial.println("WiFi connecte");
  Serial.print("Adresse IP : ");
  Serial.println(WiFi.localIP());
  Serial.print("RSSI : ");
  Serial.println(WiFi.RSSI());
}

// =========================
// OTA
// =========================
void setupOTA() {
  ArduinoOTA.setHostname(DEVICE_NAME);

  ArduinoOTA.onStart([]() {
    Serial.println("OTA demarrage");
  });

  ArduinoOTA.onEnd([]() {
    Serial.println("\nOTA termine");
  });

  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("OTA: %u%%\r", (progress * 100) / total);
  });

  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("Erreur OTA [%u]\n", error);
  });

  ArduinoOTA.begin();
  Serial.println("OTA pret");
}

// =========================
// MQTT
// =========================
bool mqttConnect() {
  if (client.connected()) return true;

  Serial.print("Connexion MQTT... ");
  bool ok = client.connect(DEVICE_NAME, MQTT_USER, MQTT_PASSWORD);

  if (ok) {
    Serial.println("OK");
    return true;
  }

  Serial.print("ECHEC, rc=");
  Serial.println(client.state());
  return false;
}

void publishOneDiscovery(const char* topic,
                         const char* name,
                         const char* uniqueId,
                         const char* unit,
                         const char* valueTemplate,
                         const char* deviceClass,
                         const char* stateClass,
                         const char* icon) {
  StaticJsonDocument<512> doc;

  doc["name"] = name;
  doc["unique_id"] = uniqueId;
  doc["state_topic"] = STATE_TOPIC;
  doc["unit_of_measurement"] = unit;
  doc["value_template"] = valueTemplate;

  if (strlen(deviceClass) > 0) doc["device_class"] = deviceClass;
  if (strlen(stateClass) > 0) doc["state_class"] = stateClass;
  if (strlen(icon) > 0) doc["icon"] = icon;

  JsonObject device = doc.createNestedObject("device");
  device["name"] = FRIENDLY_NAME;
  device["manufacturer"] = "DIY";
  device["model"] = "ESP8266 + JSN-SR";

  JsonArray identifiers = device.createNestedArray("identifiers");
  identifiers.add("wemos_fioul");

  String payload;
  serializeJson(doc, payload);

  bool ok = client.publish(topic, payload.c_str(), true);

  Serial.print("Discovery ");
  Serial.print(name);
  Serial.print(" : ");
  Serial.println(ok ? "OK" : "ECHEC");
}

void publishDiscovery() {
  publishOneDiscovery(
    DISCOVERY_DISTANCE_TOPIC,
    "Distance Fioul",
    "jauge_fioul_distance_v6",
    "cm",
    "{{ value_json.distance_cm }}",
    "distance",
    "measurement",
    ""
  );

  publishOneDiscovery(
    DISCOVERY_HEIGHT_TOPIC,
    "Hauteur Fioul",
    "jauge_fioul_hauteur_v6",
    "cm",
    "{{ value_json.hauteur_cm }}",
    "",
    "measurement",
    "mdi:ruler"
  );

  publishOneDiscovery(
    DISCOVERY_VOLUME_TOPIC,
    "Volume Fioul",
    "jauge_fioul_volume_v6",
    "L",
    "{{ value_json.volume_l }}",
    "volume",
    "measurement",
    "mdi:oil"
  );

  publishOneDiscovery(
    DISCOVERY_PERCENT_TOPIC,
    "Niveau Fioul",
    "jauge_fioul_percent_v6",
    "%",
    "{{ value_json.pourcent }}",
    "",
    "measurement",
    "mdi:percent"
  );

  Serial.println("MQTT Discovery publie");
}

// =========================
// ULTRASON JSN-SR
// =========================
float readDistanceOnce() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(10);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(20);
  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH, 25000UL);
  if (duration == 0) return -1.0;

  return duration * 0.0343 / 2.0;
}

float readFilteredRawDistance() {
  float samples[NB_SAMPLES];
  int validCount = 0;
  float lastValidInstant = -1.0;

  for (int i = 0; i < NB_SAMPLES; i++) {
    yield();

    float d = readDistanceOnce();

    if (d >= MIN_DISTANCE_CM && d <= MAX_DISTANCE_CM) {
      samples[validCount++] = d;
      lastValidInstant = d;
      Serial.printf("Mesure instantanee valide %d : %.2f cm\n", i + 1, d);
    } else {
      Serial.printf("Mesure instantanee invalide %d : %.2f cm\n", i + 1, d);
    }

    delay(150);
    yield();
  }

  if (lastValidInstant > 0) {
    lastInstantDistanceCm = lastValidInstant + cfg.offset;
  }

  if (validCount < 2) {
    Serial.println("Pas assez de mesures valides");
    return -1.0;
  }

  float median = sortAndMedian(samples, validCount);
  lastMedianDistanceCm = median + cfg.offset;

  Serial.print("Distance mediane brute : ");
  Serial.print(lastMedianDistanceCm, 2);
  Serial.println(" cm");

  return lastMedianDistanceCm;
}

// =========================
// FILTRAGE
// =========================
bool updateFilteredDistance(float newDistance) {
  if (firstMeasure) {
    filteredDistance = newDistance;
    firstMeasure = false;
    Serial.printf("Premiere mesure acceptee : %.2f cm\n", filteredDistance);
    return true;
  }

  // Une baisse de distance indique une hausse du niveau de fioul.
  // Confirmer sur plusieurs cycles pour ne pas confondre bruit et remplissage.
  if (newDistance < filteredDistance - REFILL_THRESHOLD_CM) {
    if (refillCandidateCount == 0 ||
        fabs(newDistance - refillCandidateDistance) > REFILL_CONFIRM_TOLERANCE_CM) {
      refillCandidateCount = 1;
      refillCandidateDistance = newDistance;
    } else {
      refillCandidateCount++;
      refillCandidateDistance = 0.5f * (refillCandidateDistance + newDistance);
    }
    if (refillCandidateCount >= REFILL_CONFIRM_COUNT) {
      filteredDistance = newDistance;
      refillCandidateCount = 0;
      Serial.println("Remplissage confirme : recalage immediat du filtre");
      return true;
    }
    Serial.printf("Hausse niveau en attente de confirmation (%d/%d)\n",
                  refillCandidateCount, REFILL_CONFIRM_COUNT);
    return false;
  }

  refillCandidateCount = 0;
  float delta = fabs(newDistance - filteredDistance);
  // Les ecarts tres importants sont ignores plutot que de deformer la mesure.
  if (delta > LARGE_DELTA_CM) {
    Serial.printf("Mesure aberrante ignoree : ecart %.2f cm\n", delta);
    return false;
  }

  filteredDistance += ALPHA_NORMAL * (newDistance - filteredDistance);
  Serial.printf("Nouvelle distance filtree : %.2f cm\n", filteredDistance);
  return true;
}

// =========================
// CALCULS CUVE
// =========================
void computeTankData(float distanceCm, float &hauteurCm, float &volumeL, float &percent) {
  hauteurCm = cfg.hauteur - distanceCm;
  hauteurCm = clampFloat(hauteurCm, 0.0, cfg.hauteur);

  float volumeCm3 = cfg.longueur * cfg.largeur * hauteurCm;
  volumeL = volumeCm3 / 1000.0;

  float maxVolumeL = (cfg.longueur * cfg.largeur * cfg.hauteur) / 1000.0;
  percent = (volumeL / maxVolumeL) * 100.0;
  percent = clampFloat(percent, 0.0, 100.0);
}

// =========================
// PUBLICATION ETAT
// =========================
void publishState(float distanceCm, float hauteurCm, float volumeL, float percent) {
  StaticJsonDocument<384> doc;
  doc["distance_cm"] = round(distanceCm * 100.0) / 100.0;
  doc["distance_brute_cm"] = round(lastRawDistanceCm * 100.0) / 100.0;
  doc["distance_mediane_cm"] = round(lastMedianDistanceCm * 100.0) / 100.0;
  doc["distance_instantanee_cm"] = round(lastInstantDistanceCm * 100.0) / 100.0;
  doc["hauteur_cm"]  = round(hauteurCm * 10.0) / 10.0;
  doc["volume_l"]    = round(volumeL);
  doc["pourcent"]    = round(percent * 10.0) / 10.0;
  doc["wifi_rssi"]   = WiFi.RSSI();
  doc["ip"]          = WiFi.localIP().toString();
  doc["heap_free"]   = ESP.getFreeHeap();

  String payload;
  serializeJson(doc, payload);

  bool ok = client.publish(STATE_TOPIC, payload.c_str(), true);

  if (ok) {
    Serial.println("Etat MQTT publie :");
    Serial.println(payload);
  } else {
    Serial.println("Erreur publication MQTT");
  }
}

// =========================
// WEB
// =========================
void handleRoot() {
  String html = htmlHeader("Jauge Fioul");

  html += "<h1>Jauge Fioul</h1>";

  html += "<div class='card'><h2>Etat actuel</h2><table>";
  html += "<tr><td>IP</td><td>" + WiFi.localIP().toString() + "</td></tr>";
  html += "<tr><td>RSSI</td><td>" + String(WiFi.RSSI()) + " dBm</td></tr>";
  html += "<tr><td>Heap libre</td><td>" + String(ESP.getFreeHeap()) + " octets</td></tr>";
  html += "<tr><td>MQTT</td><td>" + String(client.connected() ? "<span class='ok'>connecte</span>" : "<span class='bad'>deconnecte</span>") + "</td></tr>";
  html += "<tr><td>Distance instantanee</td><td>" + String(lastInstantDistanceCm, 2) + " cm</td></tr>";
  html += "<tr><td>Distance mediane</td><td>" + String(lastMedianDistanceCm, 2) + " cm</td></tr>";
  html += "<tr><td>Distance filtree</td><td>" + String(lastDistanceCm, 2) + " cm</td></tr>";
  html += "<tr><td>Hauteur</td><td>" + String(lastHauteurCm, 1) + " cm</td></tr>";
  html += "<tr><td>Volume</td><td>" + String(lastVolumeL, 0) + " L</td></tr>";
  html += "<tr><td>Niveau</td><td>" + String(lastPercent, 1) + " %</td></tr>";
  html += "<tr><td>Derniere mesure</td><td>" + String(lastMeasureValid ? "<span class='ok'>valide</span>" : "<span class='bad'>invalide</span>") + "</td></tr>";
  html += "<tr><td>Age mesure</td><td>" + String((millis() - lastMeasureTimestamp) / 1000UL) + " s</td></tr>";
  html += "</table>";
  html += "<a class='btn' href='/config'>Configuration</a> ";
  html += "<a class='btn' href='/json'>JSON</a> ";
  html += "<a class='btn' href='/update'>Mise a jour firmware</a>";
  html += "</div>";

  html += "<div class='card'><h2>Configuration cuve</h2><table>";
  html += "<tr><td>Longueur</td><td>" + String(cfg.longueur, 1) + " cm</td></tr>";
  html += "<tr><td>Largeur</td><td>" + String(cfg.largeur, 1) + " cm</td></tr>";
  html += "<tr><td>Hauteur</td><td>" + String(cfg.hauteur, 1) + " cm</td></tr>";
  html += "<tr><td>Offset</td><td>" + String(cfg.offset, 1) + " cm</td></tr>";
  html += "<tr><td>Intervalle</td><td>" + String(cfg.measureIntervalMs / 1000UL) + " s</td></tr>";
  html += "</table></div>";

  html += htmlFooter();
  server.send(200, "text/html", html);
}

void handleJson() {
  StaticJsonDocument<512> doc;
  doc["ip"] = WiFi.localIP().toString();
  doc["wifi_rssi"] = WiFi.RSSI();
  doc["mqtt_connected"] = client.connected();
  doc["heap_free"] = ESP.getFreeHeap();
  doc["distance_instantanee_cm"] = lastInstantDistanceCm;
  doc["distance_mediane_cm"] = lastMedianDistanceCm;
  doc["distance_filtree_cm"] = lastDistanceCm;
  doc["hauteur_cm"] = round(lastHauteurCm * 10.0) / 10.0;
  doc["volume_l"] = round(lastVolumeL);
  doc["pourcent"] = round(lastPercent * 10.0) / 10.0;
  doc["measure_valid"] = lastMeasureValid;
  doc["measure_age_s"] = (millis() - lastMeasureTimestamp) / 1000UL;

  JsonObject c = doc.createNestedObject("config");
  c["longueur"] = cfg.longueur;
  c["largeur"] = cfg.largeur;
  c["hauteur"] = cfg.hauteur;
  c["offset"] = cfg.offset;
  c["measure_interval_s"] = cfg.measureIntervalMs / 1000UL;

  String payload;
  serializeJsonPretty(doc, payload);
  server.send(200, "application/json", payload);
}

void handleConfigPage() {
  String html = htmlHeader("Configuration cuve");
  html += "<h1>Configuration cuve</h1>";
  html += "<div class='card'>";
  html += "<form method='POST' action='/save'>";
  html += "<label>Longueur (cm)</label><input type='number' step='0.1' name='longueur' value='" + String(cfg.longueur, 1) + "'>";
  html += "<label>Largeur (cm)</label><input type='number' step='0.1' name='largeur' value='" + String(cfg.largeur, 1) + "'>";
  html += "<label>Hauteur (cm)</label><input type='number' step='0.1' name='hauteur' value='" + String(cfg.hauteur, 1) + "'>";
  html += "<label>Offset capteur (cm)</label><input type='number' step='0.1' name='offset' value='" + String(cfg.offset, 1) + "'>";
  html += "<label>Intervalle mesure (secondes)</label><input type='number' step='1' name='intervalle' value='" + String(cfg.measureIntervalMs / 1000UL) + "'>";
  html += "<button type='submit'>Sauvegarder</button> ";
  html += "<a class='btn' href='/'>Retour</a>";
  html += "</form></div>";
  html += htmlFooter();

  server.send(200, "text/html", html);
}

void handleSaveConfig() {
  if (!server.hasArg("longueur") || !server.hasArg("largeur") ||
      !server.hasArg("hauteur") || !server.hasArg("offset") ||
      !server.hasArg("intervalle")) {
    server.send(400, "text/plain", "Parametres manquants");
    return;
  }

  float longueur = server.arg("longueur").toFloat();
  float largeur = server.arg("largeur").toFloat();
  float hauteur = server.arg("hauteur").toFloat();
  float offset = server.arg("offset").toFloat();
  unsigned long intervalleSec = server.arg("intervalle").toInt();

  if (longueur <= 0 || largeur <= 0 || hauteur <= 0 || intervalleSec < 5 || intervalleSec > 86400UL) {
    server.send(400, "text/plain", "Valeurs invalides");
    return;
  }

  cfg.longueur = longueur;
  cfg.largeur = largeur;
  cfg.hauteur = hauteur;
  cfg.offset = offset;
  cfg.measureIntervalMs = intervalleSec * 1000UL;

  saveConfig();

  String html = htmlHeader("Configuration sauvegardee");
  html += "<h1>Configuration sauvegardee</h1>";
  html += "<div class='card'><p>Les nouveaux parametres ont ete enregistres.</p>";
  html += "<a class='btn' href='/'>Retour accueil</a></div>";
  html += htmlFooter();

  server.send(200, "text/html", html);
}

// =========================
// MISE A JOUR WEB (.bin)
// =========================
void handleUpdatePage() {
  String html = htmlHeader("Mise a jour firmware");
  html += "<h1>Mise a jour du firmware</h1>";
  html += "<div class='card'><p>Selectionner uniquement le fichier .bin compile pour cette carte ESP8266.</p>";
  html += "<p>Ne pas couper l'alimentation pendant le transfert.</p>";
  html += "<form method='POST' action='/update' enctype='multipart/form-data'>";
  html += "<label>Firmware (.bin)</label><input type='file' name='firmware' accept='.bin' required>";
  html += "<button type='submit'>Installer et redemarrer</button></form>";
  html += "<a class='btn' href='/'>Retour</a></div>";
  html += htmlFooter();
  server.send(200, "text/html", html);
}

void handleUpdateUpload() {
  HTTPUpload& upload = server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    webUpdateFailed = false;
    webUpdateSuccess = false;
    Serial.printf("Debut mise a jour Web: %s\n", upload.filename.c_str());
    if (!upload.filename.endsWith(".bin")) {
      webUpdateFailed = true;
      return;
    }
    uint32_t maxSketchSpace = (ESP.getFreeSketchSpace() - 0x1000) & 0xFFFFF000;
    if (!Update.begin(maxSketchSpace, U_FLASH)) {
      Update.printError(Serial);
      webUpdateFailed = true;
    }
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (webUpdateFailed) return;
    if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
      Update.printError(Serial);
      webUpdateFailed = true;
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    if (webUpdateFailed) return;
    if (Update.end(true)) {
      webUpdateSuccess = true;
      Serial.printf("Mise a jour recue : %u octets\n", upload.totalSize);
    } else {
      Update.printError(Serial);
      webUpdateFailed = true;
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    webUpdateFailed = true;
    Serial.println("Mise a jour Web annulee");
  }
}

void handleUpdateResult() {
  if (webUpdateSuccess && !webUpdateFailed && !Update.hasError()) {
    String html = htmlHeader("Mise a jour reussie");
    html += "<h1>Firmware transfere</h1><div class='card'>";
    html += "<p>Redemarrage de la jauge dans quelques secondes.</p>";
    html += "<a class='btn' href='/'>Retour a la jauge</a></div>";
    html += htmlFooter();
    server.send(200, "text/html", html);
    webRestartPending = true;
    webRestartAt = millis() + 2000UL;
  } else {
    server.send(400, "text/plain", "Echec mise a jour : verifier le fichier .bin, la taille et la carte cible.");
  }
}

void setupWebServer() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/json", HTTP_GET, handleJson);
  server.on("/config", HTTP_GET, handleConfigPage);
  server.on("/save", HTTP_POST, handleSaveConfig);
  server.on("/update", HTTP_GET, handleUpdatePage);
  server.on("/update", HTTP_POST, handleUpdateResult, handleUpdateUpload);

  server.onNotFound([]() {
    server.send(404, "text/plain", "404 Not Found");
  });

  server.begin();
  Serial.println("Serveur web demarre sur port 80");
}

// =========================
// MESURE COMPLETE
// =========================
void doMeasureAndPublish() {
  float rawDistance = readFilteredRawDistance();
  lastMeasureTimestamp = millis();

  if (rawDistance < 0) {
    Serial.println("Mesure invalide");
    lastMeasureValid = false;
    return;
  }

  lastRawDistanceCm = rawDistance;

  if (!updateFilteredDistance(rawDistance)) {
    lastMeasureValid = true; // Lecture valide, mais non retenue pour le niveau publie.
    return;
  }

  float hauteurCm = 0.0;
  float volumeL = 0.0;
  float percent = 0.0;

  computeTankData(filteredDistance, hauteurCm, volumeL, percent);

  lastDistanceCm = filteredDistance;
  lastHauteurCm = hauteurCm;
  lastVolumeL = volumeL;
  lastPercent = percent;
  lastMeasureValid = true;

  Serial.println("------ RESULTAT ------");
  Serial.printf("Distance instantanee : %.2f cm\n", lastInstantDistanceCm);
  Serial.printf("Distance mediane     : %.2f cm\n", lastMedianDistanceCm);
  Serial.printf("Distance filtree     : %.2f cm\n", filteredDistance);
  Serial.printf("Hauteur              : %.1f cm\n", hauteurCm);
  Serial.printf("Volume               : %.0f L\n", volumeL);
  Serial.printf("Niveau               : %.1f %%\n", percent);
  Serial.printf("Heap libre           : %u\n", ESP.getFreeHeap());
  Serial.println("----------------------");

  if (client.connected()) {
    publishState(filteredDistance, hauteurCm, volumeL, percent);
  }
}

// =========================
// SETUP
// =========================
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println();
  Serial.println("Demarrage jauge fioul V5.1...");

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIG_PIN, LOW);

  loadConfig();
  setupWiFi();
  setupOTA();
  setupWebServer();

  client.setServer(MQTT_SERVER, MQTT_PORT);
  client.setBufferSize(1200);

  Serial.print("Buffer MQTT : ");
  Serial.println(client.getBufferSize());

  if (mqttConnect()) {
    publishDiscovery();
  }

  delay(1000);
  doMeasureAndPublish();
  lastMeasureTime = millis();
}

// =========================
// LOOP
// =========================
void loop() {
  ArduinoOTA.handle();
  server.handleClient();
  if (webRestartPending && (long)(millis() - webRestartAt) >= 0) {
    ESP.restart();
  }
  yield();

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi perdu, reconnexion...");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) {
      delay(500);
      Serial.print(".");
      yield();
    }
    Serial.println();
  }

  if (!client.connected()) {
    unsigned long now = millis();
    if (now - lastMqttReconnectAttempt > MQTT_RECONNECT_MS) {
      lastMqttReconnectAttempt = now;
      if (mqttConnect()) {
        publishDiscovery();
      }
    }
  } else {
    client.loop();
  }

  unsigned long now = millis();
  if (now - lastMeasureTime >= cfg.measureIntervalMs) {
    lastMeasureTime = now;
    doMeasureAndPublish();
  }
}
