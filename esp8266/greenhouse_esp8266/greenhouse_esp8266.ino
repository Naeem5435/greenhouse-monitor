/*
 * greenhouse_esp8266.ino - sensor and control board (NodeMCU ESP8266).
 *
 * Every 2 s it reads the DHT11, the soil sensor and the light sensor, decides
 * whether the pump, fan and bulb should be on, sends everything to the
 * STM32F429I-DISC1 over Serial1, and updates the Blynk app.
 *
 * Wiring
 *   DHT11 data      -> D5          soil sensor AO -> A0
 *   light module DO -> D6          D4 (Serial1 TX) -> STM32 PD2
 *   GND             -> STM32 GND (both boards need a common ground)
 *
 * Frame sent to the STM32 (9600 baud), see stm32/Core/Inc/link_parser.h:
 *   $GH,T=27.5,H=55,S=62,D=0,P=1,F=0,B=1*5B#
 *
 * Blynk: V0/V1/V2 buttons force the pump/fan/bulb on; V4 soil moisture,
 * V5 humidity, V6 temperature.
 *
 * Wi-Fi name, password and Blynk token go in secrets.h (copy
 * secrets.example.h). That file stays out of git.
 */
#include "secrets.h"            // must come before the Blynk include

#include <ESP8266WiFi.h>
#include <BlynkSimpleEsp8266.h>
#include <DHT.h>

/* ---- pins ---- */
#define DHT_PIN        D5
#define DHT_TYPE       DHT11
#define SOIL_PIN       A0
#define LIGHT_PIN      D6       // digital output of the light sensor module
#define LIGHT_DARK     HIGH     // level of D6 when it is dark (most LM393 modules)

/* ---- soil sensor calibration ----
 * Raw reading with the probe in dry air and in a glass of water. Check yours:
 * the serial log prints "raw" every 2 s. Most probes read higher when dry. */
#define SOIL_RAW_DRY   1023
#define SOIL_RAW_WET   0

/* ---- control thresholds (each has a gap so relays do not chatter) ---- */
#define PUMP_ON_BELOW   30      // soil moisture %: pump starts below this
#define PUMP_OFF_ABOVE  40      // ...and stops above this
#define FAN_ON_ABOVE    30.0    // temperature C
#define FAN_OFF_BELOW   29.0

#define LINK_BAUD       9600
#define UPDATE_MS       2000L

DHT dht(DHT_PIN, DHT_TYPE);
BlynkTimer timer;

bool pumpOn = false, fanOn = false, bulbOn = false;
bool forcePump = false, forceFan = false, forceBulb = false;

BLYNK_WRITE(V0) { forcePump = param.asInt(); }
BLYNK_WRITE(V1) { forceFan  = param.asInt(); }
BLYNK_WRITE(V2) { forceBulb = param.asInt(); }

/* soil moisture in %, 0 = dry, 100 = wet */
int soilMoisture(int raw)
{
  long pct = map(raw, SOIL_RAW_DRY, SOIL_RAW_WET, 0, 100);
  return (int)constrain(pct, 0, 100);
}

void sendFrame(float t, float h, int moisture, bool dark, bool pump, bool fan, bool bulb)
{
  char tStr[8] = "-", hStr[8] = "-";
  char body[64];

  if (!isnan(t)) dtostrf(t, 0, 1, tStr);
  if (!isnan(h)) snprintf(hStr, sizeof hStr, "%d", (int)(h + 0.5f));

  snprintf(body, sizeof body, "GH,T=%s,H=%s,S=%d,D=%d,P=%d,F=%d,B=%d",
           tStr, hStr, moisture, dark ? 1 : 0, pump ? 1 : 0, fan ? 1 : 0, bulb ? 1 : 0);

  uint8_t sum = 0;
  for (const char *c = body; *c; c++) sum ^= (uint8_t)*c;

  char frame[80];
  snprintf(frame, sizeof frame, "$%s*%02X#", body, sum);
  Serial1.print(frame);
  Serial1.print("\r\n");
  Serial.print("to STM32: ");
  Serial.println(frame);
}

void update()
{
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  int raw = analogRead(SOIL_PIN);
  int moisture = soilMoisture(raw);
  bool dark = digitalRead(LIGHT_PIN) == LIGHT_DARK;

  // automatic control, then the Blynk buttons on top
  if (moisture < PUMP_ON_BELOW)       pumpOn = true;
  else if (moisture > PUMP_OFF_ABOVE) pumpOn = false;

  if (!isnan(t)) {                    // keep the fan as it is if the DHT11 failed
    if (t > FAN_ON_ABOVE)       fanOn = true;
    else if (t < FAN_OFF_BELOW) fanOn = false;
  }

  bulbOn = dark;

  // what is sent is what the relays should do
  bool pump = pumpOn || forcePump;
  bool fan  = fanOn  || forceFan;
  bool bulb = bulbOn || forceBulb;
  sendFrame(t, h, moisture, dark, pump, fan, bulb);

  if (Blynk.connected()) {
    Blynk.virtualWrite(V4, moisture);
    if (!isnan(h)) Blynk.virtualWrite(V5, h);
    if (!isnan(t)) Blynk.virtualWrite(V6, t);
  }

  Serial.printf("T=%s C  H=%s %%  soil=%d %% (raw %d)  %s  pump=%d fan=%d bulb=%d  wifi=%s\n",
                isnan(t) ? "fail" : String(t, 1).c_str(),
                isnan(h) ? "fail" : String(h, 0).c_str(),
                moisture, raw, dark ? "dark" : "light", pump, fan, bulb,
                WiFi.status() == WL_CONNECTED ? "ok" : "down");
}

void setup()
{
  Serial.begin(115200);
  Serial1.begin(LINK_BAUD);         // TX only, on D4
  pinMode(LIGHT_PIN, INPUT);
  dht.begin();

  // Wi-Fi in the background: the greenhouse keeps running without it
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Blynk.config(BLYNK_AUTH_TOKEN);

  timer.setInterval(UPDATE_MS, update);
  Serial.println("\ngreenhouse ESP8266 started");
}

void loop()
{
  if (WiFi.status() == WL_CONNECTED)
    Blynk.run();
  timer.run();
}
