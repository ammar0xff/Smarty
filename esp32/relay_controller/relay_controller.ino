// ESP32 relay controller for the Smarty Firebase dashboard.
//
// Install the FirebaseClient v2.x and ArduinoJson libraries before building.
// Copy ExampleFunctions.h from the FirebaseClient examples into this sketch
// (it supplies SSL_CLIENT for the selected Arduino board).

#define ENABLE_DATABASE
#include <Arduino.h>
#include <WiFi.h>
#include <FirebaseClient.h>
#include <ArduinoJson.h>
#include "ExampleFunctions.h"

namespace {
constexpr char WIFI_SSID[] = "replace-with-your-ssid";
constexpr char WIFI_PASSWORD[] = "replace-with-your-password";
constexpr char DATABASE_URL[] =
    "your-project-default-rtdb.us-central1.firebasedatabase.app";

constexpr uint8_t RELAY_1_PIN = 26;
constexpr uint8_t RELAY_2_PIN = 27;
constexpr unsigned long PULSE_MS = 500;
}  // namespace

SSL_CLIENT ssl_client;
SSL_CLIENT stream_ssl_client;
AsyncClientClass database_client(ssl_client);
AsyncClientClass stream_client(stream_ssl_client);
NoAuth no_auth;
FirebaseApp app;
RealtimeDatabase database;

uint8_t pending_relays = 0;
uint8_t active_relays = 0;
uint8_t relays_to_ack = 0;
unsigned long pulse_started_at = 0;

void process_stream(AsyncResult& result);

void connect_wifi() {
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
    Serial.print('.');
  }
  Serial.println();
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
}

void start_pulse(uint8_t relay_mask) {
  active_relays = relay_mask;
  pulse_started_at = millis();
  if (active_relays & 0x01) digitalWrite(RELAY_1_PIN, HIGH);
  if (active_relays & 0x02) digitalWrite(RELAY_2_PIN, HIGH);
}

void service_relays() {
  if (active_relays != 0 && millis() - pulse_started_at >= PULSE_MS) {
    digitalWrite(RELAY_1_PIN, LOW);
    digitalWrite(RELAY_2_PIN, LOW);
    relays_to_ack |= active_relays;
    active_relays = 0;
  }

  if (pending_relays != 0 && active_relays == 0) {
    const uint8_t next = pending_relays;
    pending_relays = 0;
    start_pulse(next);
  }

  if (relays_to_ack != 0 && active_relays == 0 && pending_relays == 0) {
    const uint8_t completed = relays_to_ack;
    relays_to_ack = 0;

    JsonWriter writer;
    object_t acknowledged;
    writer.create(acknowledged, "value", 0);
    if (completed & 0x01) database.set(database_client, "/press1", acknowledged);
    if (completed & 0x02) database.set(database_client, "/press2", acknowledged);
  }
}

void process_stream(AsyncResult& result) {
  if (!result.isResult() || result.isError() || !result.available()) return;

  RealtimeDatabaseResult& stream = result.to<RealtimeDatabaseResult>();
  if (!stream.isStream() || stream.type() != realtime_database_data_type_json) return;

  const String path = stream.dataPath();
  if (path != "/press1" && path != "/press2") return;

  JsonDocument command;
  if (deserializeJson(command, stream.to<const char*>()) != DeserializationError::Ok) return;

  const JsonVariant value = command["value"];
  if (value.isNull() || !value.is<int>() || value.as<int>() != 1) return;

  pending_relays |= (path == "/press1") ? 0x01 : 0x02;
}

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_1_PIN, OUTPUT);
  pinMode(RELAY_2_PIN, OUTPUT);
  digitalWrite(RELAY_1_PIN, LOW);
  digitalWrite(RELAY_2_PIN, LOW);

  connect_wifi();
  ssl_client.setInsecure();
  stream_ssl_client.setInsecure();
  initializeApp(database_client, app, getAuth(no_auth));
  app.getApp<RealtimeDatabase>(database);
  database.url(DATABASE_URL);

  // Stream the database root so dataPath() identifies /press1 and /press2.
  database.get(stream_client, "/", process_stream, true, "streamTask");
}

void loop() {
  app.loop();
  service_relays();
}
