// Controller-Board Control Rev A — Wi-Fi telemetry for power testing
// Publishes board status at http://<ip>/status.json (and a web page at http://<ip>/).
// Samples Vbus (INA226), Isens (ACS725), and chip temperature at 10 Hz, tracks min/max,
// and counts boots and brownouts in NVS to detect resets during testing.
//
// Wi-Fi: by default creates its own AP "Controller-Board" / "ctrl1234", IP 192.168.4.1.
// To join an existing network, build with -DCTRL_WIFI_SSID="..." -DCTRL_WIFI_PASS="...";
// if it fails to connect within 15 s, it falls back to AP mode.

#include <Arduino.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <Wire.h>
#include <esp_system.h>

#ifndef CTRL_WIFI_SSID
#define CTRL_WIFI_SSID ""
#endif
#ifndef CTRL_WIFI_PASS
#define CTRL_WIFI_PASS ""
#endif

constexpr char AP_SSID[] = "Controller-Board";
constexpr char AP_PASS[] = "ctrl1234";
constexpr char HOSTNAME[] = "controller-board";

constexpr int OB_SDA = 18, OB_SCL = 17, ISENS_PIN = 9;
constexpr uint8_t ADDR_INA226 = 0x40, ADDR_PCA9685_ALT = 0x41;
constexpr float ISENS_NOMINAL_ZERO_MV = 330.0f, ISENS_MV_PER_A = 264.0f;
constexpr uint32_t SAMPLE_PERIOD_MS = 100, SERIAL_PERIOD_MS = 1000;

WebServer server(80);
Preferences prefs;

uint32_t bootCount = 0, brownoutCount = 0, samples = 0;
esp_reset_reason_t resetReason;
const char *wifiMode = "ap";
float isensZeroMv = ISENS_NOMINAL_ZERO_MV;
bool isensZeroCalibrated = false;
float isensMv = 0, isensA = 0, isensMaxA = 0;
float vbus = NAN, vbusMin = NAN, vbusMax = NAN;
bool inaOk = false, pcaAt41 = false;

const char *reasonName(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON: return "POWERON";
    case ESP_RST_EXT: return "EXT";
    case ESP_RST_SW: return "SW";
    case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT: return "INT_WDT";
    case ESP_RST_TASK_WDT: return "TASK_WDT";
    case ESP_RST_WDT: return "WDT";
    case ESP_RST_DEEPSLEEP: return "DEEPSLEEP";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    case ESP_RST_SDIO: return "SDIO";
    case ESP_RST_USB: return "USB";
    case ESP_RST_JTAG: return "JTAG";
    default: return "UNKNOWN";
  }
}

float readIsensMv(int n) {
  uint32_t sum = 0;
  for (int i = 0; i < n; i++) sum += analogReadMilliVolts(ISENS_PIN);
  return sum / (float)n;
}

bool present(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

// Read-only: while INA226 and PCA9685 share 0x40, a write would reach both devices
bool inaRead(uint8_t reg, uint16_t &value) {
  Wire.beginTransmission(ADDR_INA226);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(ADDR_INA226, (uint8_t)2) != 2) return false;
  value = (Wire.read() << 8) | Wire.read();
  return true;
}

void sample() {
  isensMv = readIsensMv(16);
  isensA = (isensMv - isensZeroMv) / ISENS_MV_PER_A;
  if (isensA > isensMaxA) isensMaxA = isensA;

  uint16_t id = 0, raw = 0;
  inaOk = inaRead(0xFE, id) && id == 0x5449;  // ID != 0x5449 = collision with PCA9685 or missing INA226
  if (inaOk && inaRead(0x02, raw)) {
    vbus = raw * 0.00125f;  // bus voltage register, 1.25 mV/LSB
    vbusMin = isnan(vbusMin) ? vbus : min(vbusMin, vbus);
    vbusMax = isnan(vbusMax) ? vbus : max(vbusMax, vbus);
  } else {
    vbus = NAN;
  }
  pcaAt41 = present(ADDR_PCA9685_ALT);
  samples++;
}

String num(float v, int decimals) { return isnan(v) ? String("null") : String(v, decimals); }

String statusJson() {
  char buf[768];
  snprintf(buf, sizeof buf,
           "{\"uptime_ms\":%lu,\"boot_count\":%lu,\"reset_reason\":\"%s\",\"brownouts\":%lu,"
           "\"vbus_v\":%s,\"vbus_min_v\":%s,\"vbus_max_v\":%s,\"ina226_ok\":%s,\"pca9685_at_0x41\":%s,"
           "\"isens_mv\":%.1f,\"isens_a\":%.3f,\"isens_max_a\":%.3f,\"isens_zero_mv\":%.1f,\"isens_zero_cal\":%s,"
           "\"chip_temp_c\":%.1f,\"free_heap\":%lu,\"min_free_heap\":%lu,"
           "\"wifi_mode\":\"%s\",\"ip\":\"%s\",\"rssi_dbm\":%d,\"ap_clients\":%d,\"samples\":%lu}",
           (unsigned long)millis(), (unsigned long)bootCount, reasonName(resetReason), (unsigned long)brownoutCount,
           num(vbus, 3).c_str(), num(vbusMin, 3).c_str(), num(vbusMax, 3).c_str(), inaOk ? "true" : "false",
           pcaAt41 ? "true" : "false", isensMv, isensA, isensMaxA, isensZeroMv, isensZeroCalibrated ? "true" : "false",
           temperatureRead(), (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getMinFreeHeap(), wifiMode,
           (strcmp(wifiMode, "sta") == 0 ? WiFi.localIP() : WiFi.softAPIP()).toString().c_str(),
           strcmp(wifiMode, "sta") == 0 ? WiFi.RSSI() : 0, WiFi.softAPgetStationNum(), (unsigned long)samples);
  return String(buf);
}

const char PAGE[] PROGMEM = R"html(<!doctype html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Controller-Board telemetry</title>
<style>body{font-family:monospace;margin:16px;background:#111;color:#eee}td{padding:2px 12px}
.bad{color:#f66}.ok{color:#6f6}</style></head><body><h3>Controller-Board — telemetry</h3>
<div id="st">waiting...</div><table id="t"></table><script>
async function tick(){try{const r=await fetch('/status.json',{cache:'no-store'});const j=await r.json();
document.getElementById('st').innerHTML='<span class="ok">ONLINE</span>';
document.getElementById('t').innerHTML=Object.entries(j).map(([k,v])=>`<tr><td>${k}</td><td>${v}</td></tr>`).join('');}
catch(e){document.getElementById('st').innerHTML='<span class="bad">NO RESPONSE</span>';}}
setInterval(tick,1000);tick();</script></body></html>)html";

void startWifi() {
  WiFi.setHostname(HOSTNAME);
  if (strlen(CTRL_WIFI_SSID) > 0) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(CTRL_WIFI_SSID, CTRL_WIFI_PASS);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(100);
    if (WiFi.status() == WL_CONNECTED) {
      wifiMode = "sta";
      WiFi.setAutoReconnect(true);
    }
  }
  if (strcmp(wifiMode, "sta") != 0) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    wifiMode = "ap";
  }
  WiFi.setSleep(false);
  MDNS.begin(HOSTNAME);
}

void setup() {
  Serial.begin(115200);
  resetReason = esp_reset_reason();

  prefs.begin("ctrl_board", false);
  bootCount = prefs.getUInt("boots", 0) + 1;
  prefs.putUInt("boots", bootCount);
  brownoutCount = prefs.getUInt("brownouts", 0);
  if (resetReason == ESP_RST_BROWNOUT) prefs.putUInt("brownouts", ++brownoutCount);

  Wire.begin(OB_SDA, OB_SCL, 100000);
  analogSetPinAttenuation(ISENS_PIN, ADC_11db);

  // ACS725 zero calibration at boot (motors idle). Outside 250-450 mV uses nominal.
  float zero = readIsensMv(256);
  if (zero > 250 && zero < 450) {
    isensZeroMv = zero;
    isensZeroCalibrated = true;
  }

  startWifi();
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/status.json", [] {
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", statusJson());
  });
  server.on("/reset_max", [] {
    isensMaxA = 0;
    vbusMin = vbusMax = NAN;
    server.send(200, "text/plain", "ok");
  });
  server.begin();
}

void loop() {
  static uint32_t lastSample = 0, lastSerial = 0;
  server.handleClient();
  uint32_t now = millis();
  if (now - lastSample >= SAMPLE_PERIOD_MS) {
    lastSample = now;
    sample();
  }
  if (now - lastSerial >= SERIAL_PERIOD_MS) {
    lastSerial = now;
    Serial.println(statusJson());
  }
}
