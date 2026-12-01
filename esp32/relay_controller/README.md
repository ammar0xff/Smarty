# ESP32 relay controller

This sketch is the hardware counterpart to Smarty's two dashboard buttons. It
subscribes to the Firebase Realtime Database root, reads the `value` field from
`/press1` and `/press2`, pulses GPIO 26 or GPIO 27 for 500 ms, and writes
`{"value":0}` back after the pulse completes.

## Setup

1. Install the Arduino ESP32 core, **FirebaseClient v2.x**, and **ArduinoJson**.
2. Copy `ExampleFunctions.h` from the FirebaseClient examples into this
   sketch's directory.
3. Edit `WIFI_SSID`, `WIFI_PASSWORD`, and `DATABASE_URL` at the top of
   `relay_controller.ino`.
4. Wire the relay driver inputs to GPIO 26 and GPIO 27. Use a transistor and a
   flyback diode for each coil; never connect a relay coil directly to an ESP32
   GPIO.
5. Flash the sketch and open the serial monitor at 115200 baud.

The database must contain objects shaped like:

```json
{ "value": 1, "timestamp": 1758000000000 }
```

The example intentionally acknowledges with an object rather than a bare
integer so the stream contract remains stable. It also keeps pulse timing in
`loop()` instead of blocking the Firebase stream callback, so two commands
arriving close together are queued instead of being dropped.

This example assumes the open `NoAuth` rules used by the demo. Add Firebase
Authentication and restrictive Realtime Database rules before connecting a
relay to a real load.
