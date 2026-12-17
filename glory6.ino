
#define ENABLE_USER_AUTH
#define ENABLE_DATABASE

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <FirebaseClient.h>
#include <DHT.h>
#include <LittleFS.h>
#include <WebServer.h>
#include <Preferences.h>
#include <time.h>

// ==========================================
// GLORY ACTIVITY 6
// ==========================================

// FIREBASE CONFIGURATION


#define API_KEY "AIzaSyCLxmuu8NrYaIJEYzhej_sQ6t-gDxgP7Ac"

#define USER_EMAIL "gloryannceleste1@gmail.com"
#define USER_PASSWORD "Glory123@"

#define DATABASE_URL "https://glory-33a47-default-rtdb.firebaseio.com"

// HARDWARE PINS

#define DHT_PIN 4
#define DHT_TYPE DHT11

#define RELAY1_PIN 26
#define RELAY2_PIN 27

#define RELAY_ON LOW
#define RELAY_OFF HIGH

// INTERVALS

const unsigned long SENSOR_INTERVAL = 10000;
const unsigned long WIFI_RETRY_INTERVAL = 15000;

// WIFI MANAGER

const char* AP_SSID = "Glory_WiFi_Manager";

WebServer server(80);
Preferences preferences;

String savedSSID = "";
String savedPassword = "";

unsigned long lastWiFiAttempt = 0;
unsigned long lastSensorUpload = 0;

bool firebaseInitialized = false;
bool relayStreamStarted = false;

// SENSOR

DHT dht(DHT_PIN, DHT_TYPE);

float temperature = 0;
float humidity = 0;

// RELAY STATES

bool relay1State = false;
bool relay2State = false;

// FIREBASE CLIENTS

WiFiClientSecure ssl_client;
WiFiClientSecure stream_ssl_client;

using AsyncClient = AsyncClientClass;

AsyncClient aClient(ssl_client);
AsyncClient streamClient(stream_ssl_client);

UserAuth user_auth(
  API_KEY,
  USER_EMAIL,
  USER_PASSWORD
);

FirebaseApp app;
RealtimeDatabase Database;

// FUNCTION DECLARATIONS

void processData(AsyncResult &aResult);
void processRelayStream(AsyncResult &aResult);

void loadWiFiCredentials();
void saveWiFiCredentials(String ssid, String password);

void startWiFiAccessPoint();
void connectToSavedWiFi();

void setupWiFiManager();
void handleWiFiManager();
void maintainWiFi();

void setupFirebase();
void startRelayStream();

void setRelay1(bool state);
void setRelay2(bool state);

void uploadSensorData();

String getDateString();
String getTimeString();

String getContentType(String filename);

// ==========================================
// LOAD WIFI CREDENTIALS
// ==========================================

void loadWiFiCredentials() {

  preferences.begin("glory-wifi", true);

  savedSSID = preferences.getString("ssid", "");
  savedPassword = preferences.getString("password", "");

  preferences.end();

  Serial.println("Saved WiFi credentials loaded.");
}

// ==========================================
// SAVE WIFI CREDENTIALS
// ==========================================

void saveWiFiCredentials(String ssid, String password) {

  preferences.begin("glory-wifi", false);

  preferences.putString("ssid", ssid);
  preferences.putString("password", password);

  preferences.end();

  savedSSID = ssid;
  savedPassword = password;

  Serial.println("WiFi credentials saved.");
}

// ==========================================
// START WIFI ACCESS POINT
// ==========================================

void startWiFiAccessPoint() {

  WiFi.mode(WIFI_AP_STA);

  bool result = WiFi.softAP(AP_SSID);

  if (result) {

    Serial.println("GLORY WIFI MANAGER STARTED");

    Serial.print("WiFi Name: ");
    Serial.println(AP_SSID);

    Serial.print("IP Address: ");
    Serial.println(WiFi.softAPIP());

  } else {

    Serial.println("Failed to start WiFi AP.");

  }
}

// ==========================================
// CONNECT TO SAVED WIFI
// ==========================================

void connectToSavedWiFi() {

  if (savedSSID.length() == 0) {

    Serial.println("No saved WiFi credentials.");

    return;
  }

  Serial.print("Connecting to ");
  Serial.println(savedSSID);

  WiFi.begin(
    savedSSID.c_str(),
    savedPassword.c_str()
  );

  unsigned long startTime = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - startTime < 15000
  ) {

    delay(500);
    Serial.print(".");

  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("HOME WIFI CONNECTED");

    Serial.print("Dashboard IP: ");
    Serial.println(WiFi.localIP());

  } else {

    Serial.println("WiFi connection failed.");

  }
}

// ==========================================
// FILE CONTENT TYPE
// ==========================================

String getContentType(String filename) {

  if (filename.endsWith(".html"))
    return "text/html";

  if (filename.endsWith(".css"))
    return "text/css";

  if (filename.endsWith(".js"))
    return "application/javascript";

  if (filename.endsWith(".ico"))
    return "image/x-icon";

  return "text/plain";
}

// ==========================================
// WIFI MANAGER WEB SERVER
// ==========================================

void setupWiFiManager() {

  server.on("/", HTTP_GET, []() {

    IPAddress remoteIP = server.client().remoteIP();
    IPAddress apIP = WiFi.softAPIP();

    bool fromAP =
      remoteIP[0] == apIP[0] &&
      remoteIP[1] == apIP[1] &&
      remoteIP[2] == apIP[2];

    String path = fromAP ? "/wifi.html" : "/index.html";

    if (!LittleFS.exists(path)) {

      server.send(404, "text/plain", path + " not found.");

      return;
    }

    File file = LittleFS.open(path, "r");

    server.streamFile(file, "text/html");

    file.close();

  });

  // SAVE WIFI SETTINGS

  server.on("/save-wifi", HTTP_POST, []() {

    String newSSID = server.arg("ssid");
    String newPassword = server.arg("password");

    newSSID.trim();

    if (newSSID.length() == 0) {

      server.send(400, "text/plain", "WiFi name is required.");

      return;
    }

    saveWiFiCredentials(newSSID, newPassword);

    server.send(
      200,
      "text/html",
      "<h2>WiFi Settings Saved!</h2>"
      "<p>ESP32 is restarting.</p>"
    );

    delay(2000);

    ESP.restart();

  });

  // CHANGE WIFI

  server.on("/change-wifi", HTTP_GET, []() {

    if (!LittleFS.exists("/wifi.html")) {

      server.send(404, "text/plain", "wifi.html not found.");

      return;
    }

    File file = LittleFS.open("/wifi.html", "r");

    server.streamFile(file, "text/html");

    file.close();

  });

  // SERVE CSS AND JAVASCRIPT

  server.onNotFound([]() {

    String path = server.uri();

    if (path == "/favicon.ico") {

      server.send(204, "text/plain", "");

      return;
    }

    if (!LittleFS.exists(path)) {

      server.send(404, "text/plain", "File not found.");

      return;
    }

    File file = LittleFS.open(path, "r");

    server.streamFile(file, getContentType(path));

    file.close();

  });

  server.begin();

  Serial.println("Glory Web Server started.");

}

// ==========================================
// HANDLE WEB SERVER
// ==========================================

void handleWiFiManager() {

  server.handleClient();

}

// ==========================================
// AUTOMATIC WIFI RECONNECTION
// ==========================================

void maintainWiFi() {

  if (WiFi.status() == WL_CONNECTED)
    return;

  if (savedSSID.length() == 0)
    return;

  if (
    millis() - lastWiFiAttempt >= WIFI_RETRY_INTERVAL
  ) {

    lastWiFiAttempt = millis();

    Serial.println("Reconnecting to WiFi...");

    WiFi.begin(
      savedSSID.c_str(),
      savedPassword.c_str()
    );

  }

}

// ==========================================
// FIREBASE INITIALIZATION
// ==========================================

void setupFirebase() {

  if (firebaseInitialized)
    return;

  if (WiFi.status() != WL_CONNECTED)
    return;

  Serial.println("Initializing Firebase...");

  ssl_client.setInsecure();
  stream_ssl_client.setInsecure();

  initializeApp(
    aClient,
    app,
    getAuth(user_auth),
    processData,
    "authTask"
  );

  app.getApp<RealtimeDatabase>(Database);

  Database.url(DATABASE_URL);

  firebaseInitialized = true;

  Serial.println("Firebase initialization submitted.");

}

// ==========================================
// FIREBASE RELAY STREAM
// ==========================================

void startRelayStream() {

  if (relayStreamStarted || !app.ready())
    return;

  streamClient.setSSEFilters(
    "get,put,patch,keep-alive,cancel,auth_revoked"
  );

  Database.get(
    streamClient,
    "/Relay_Control",
    processRelayStream,
    true,
    "relayControlStream"
  );

  relayStreamStarted = true;

  Serial.println("Relay stream started.");

}

// ==========================================
// FIREBASE GENERAL CALLBACK
// ==========================================

void processData(AsyncResult &aResult) {

  if (!aResult.isResult())
    return;

  if (aResult.isEvent()) {

    Serial.printf(
      "[FIREBASE EVENT] %s\n",
      aResult.eventLog().message().c_str()
    );

  }

  if (aResult.isDebug()) {

    Serial.printf(
      "[FIREBASE DEBUG] %s\n",
      aResult.debug().c_str()
    );

  }

  if (aResult.isError()) {

    Serial.printf(
      "[FIREBASE ERROR] %s\n",
      aResult.error().message().c_str()
    );

  }

}

// ==========================================
// FIREBASE RELAY STREAM CALLBACK
// ==========================================

void processRelayStream(AsyncResult &aResult) {

  if (!aResult.isResult())
    return;

  if (aResult.isError()) {

    Serial.println(
      aResult.error().message()
    );

    return;
  }

  if (!aResult.available())
    return;

  RealtimeDatabaseResult &stream =
    aResult.to<RealtimeDatabaseResult>();

  if (!stream.isStream())
    return;

  String dataPath = stream.dataPath();
  String rawValue = stream.to<String>();

  dataPath.trim();
  rawValue.trim();

  Serial.println("========== RELAY STREAM ==========");

  Serial.println(dataPath);
  Serial.println(rawValue);

  if (rawValue != "true" && rawValue != "false")
    return;

  if (dataPath == "/LED1") {

    setRelay1(rawValue == "true");

  }

  else if (dataPath == "/LED2") {

    setRelay2(rawValue == "true");

  }

}

// ==========================================
// RELAY 1 CONTROL
// ==========================================

void setRelay1(bool state) {

  relay1State = state;

  digitalWrite(
    RELAY1_PIN,
    state ? RELAY_ON : RELAY_OFF
  );

  Serial.print("RELAY 1: ");
  Serial.println(state ? "ON" : "OFF");

  if (app.ready()) {

    Database.set<bool>(
      aClient,
      "/Relay_Status/LED1",
      state,
      processData,
      "relay1Status"
    );

  }

}

// ==========================================
// RELAY 2 CONTROL
// ==========================================

void setRelay2(bool state) {

  relay2State = state;

  digitalWrite(
    RELAY2_PIN,
    state ? RELAY_ON : RELAY_OFF
  );

  Serial.print("RELAY 2: ");
  Serial.println(state ? "ON" : "OFF");

  if (app.ready()) {

    Database.set<bool>(
      aClient,
      "/Relay_Status/LED2",
      state,
      processData,
      "relay2Status"
    );

  }

}

// ==========================================
// GET PHILIPPINE DATE
// ==========================================

String getDateString() {

  struct tm timeinfo;

  if (!getLocalTime(&timeinfo, 1000))
    return "";

  char buffer[12];

  strftime(
    buffer,
    sizeof(buffer),
    "%Y-%m-%d",
    &timeinfo
  );

  return String(buffer);

}

// ==========================================
// GET PHILIPPINE TIME
// ==========================================

String getTimeString() {

  struct tm timeinfo;

  if (!getLocalTime(&timeinfo, 1000))
    return "";

  char buffer[12];

  strftime(
    buffer,
    sizeof(buffer),
    "%H:%M:%S",
    &timeinfo
  );

  return String(buffer);

}

// ==========================================
// DHT11 SENSOR DATA UPLOAD
// ==========================================

void uploadSensorData() {

  if (!app.ready())
    return;

  float newHumidity = dht.readHumidity();
  float newTemperature = dht.readTemperature();

  if (
    isnan(newHumidity) ||
    isnan(newTemperature)
  ) {

    Serial.println("DHT11 reading failed.");

    return;
  }

  humidity = newHumidity;
  temperature = newTemperature;

  String date = getDateString();
  String time = getTimeString();

  if (date.length() == 0 || time.length() == 0) {

    Serial.println("Waiting for time synchronization.");

    return;
  }

  String firebasePath =
    "/ESP32_Data/" + date + "/" + time;

  JsonWriter writer;

  object_t json;
  object_t tempObject;
  object_t humidityObject;

  writer.create(
    tempObject,
    "temperature",
    temperature
  );

  writer.create(
    humidityObject,
    "humidity",
    humidity
  );

  writer.join(
    json,
    2,
    tempObject,
    humidityObject
  );

  Serial.println("========== SENSOR DATA ==========");

  Serial.print("Temperature: ");
  Serial.print(temperature);
  Serial.println(" C");

  Serial.print("Humidity: ");
  Serial.print(humidity);
  Serial.println(" %");

  Serial.print("Firebase path: ");
  Serial.println(firebasePath);

  Database.set<object_t>(
    aClient,
    firebasePath,
    json,
    processData,
    "sensorUpload"
  );

  Serial.println("Sensor upload submitted.");

}

// ==========================================
// SETUP
// ==========================================

void setup() {

  Serial.begin(115200);

  delay(1000);

  Serial.println();
  Serial.println("====================================");
  Serial.println(" GLORY ACTIVITY 6");
  Serial.println(" ESP32 FIREBASE MONITORING");
  Serial.println(" DHT11 + TWO RELAYS + WIFI MANAGER");
  Serial.println("====================================");

  // RELAY INITIALIZATION

  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);

  digitalWrite(RELAY1_PIN, RELAY_OFF);
  digitalWrite(RELAY2_PIN, RELAY_OFF);

  relay1State = false;
  relay2State = false;

  Serial.println("Relays initialized.");

  // DHT11 INITIALIZATION

  dht.begin();

  Serial.println("DHT11 initialized.");

  // LITTLEFS INITIALIZATION

  if (!LittleFS.begin(true)) {

    Serial.println("LittleFS initialization failed!");

  } else {

    Serial.println("LittleFS initialized.");

  }

  // LOAD WIFI CREDENTIALS

  loadWiFiCredentials();

  // START WIFI ACCESS POINT

  startWiFiAccessPoint();

  // START WEB SERVER

  setupWiFiManager();

  // CONNECT TO HOME WIFI

  connectToSavedWiFi();

  // PHILIPPINE TIME CONFIGURATION

  if (WiFi.status() == WL_CONNECTED) {

    configTime(
      8 * 3600,
      0,
      "pool.ntp.org",
      "time.google.com",
      "time.nist.gov"
    );

    Serial.println("Time synchronization started.");

  }

  // FIREBASE INITIALIZATION

  if (WiFi.status() == WL_CONNECTED) {

    setupFirebase();

  }

  Serial.println();
  Serial.println("========== GLORY ESP32 READY ==========");

  Serial.print("WiFi Manager: http://");
  Serial.println(WiFi.softAPIP());

  if (WiFi.status() == WL_CONNECTED) {

    Serial.print("Dashboard: http://");
    Serial.println(WiFi.localIP());

  } else {

    Serial.println("Waiting for home WiFi setup.");

  }

  Serial.println("======================================");

}

// ==========================================
// MAIN LOOP
// ==========================================

void loop() {

  // HANDLE WEB SERVER

  handleWiFiManager();

  // AUTOMATIC WIFI RECONNECTION

  maintainWiFi();

  // FIREBASE OPERATIONS

  if (WiFi.status() == WL_CONNECTED) {

    if (!firebaseInitialized) {

      setupFirebase();

    }

    if (firebaseInitialized) {

      // FIREBASE BACKGROUND TASKS

      app.loop();

      // START RELAY STREAM

      if (app.ready()) {

        startRelayStream();

      }

      // UPLOAD SENSOR DATA EVERY 10 SECONDS

      if (
        app.ready() &&
        millis() - lastSensorUpload >= SENSOR_INTERVAL
      ) {

        lastSensorUpload = millis();

        uploadSensorData();

      }

    }

  }

  delay(5);

}
