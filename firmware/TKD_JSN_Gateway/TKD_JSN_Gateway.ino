/*

 * TKD_JSN_Gateway.ino
 * Firmware Node Gateway (PCB 1) — RimbaNet Monitoring System
 * Board   : ESP32 DevKit V1 (30-Pin) — pilih "ESP32 Dev Module" di Arduino IDE
 * Serial  : 115200 baud
 *
 * Pemetaan Pin PCB Gateway (sesuai PERKABELAN_GATEWAY_SENSOR.md):
 *   - OLED SH110X (I2C) : SDA = GPIO21 (D21), SCL = GPIO22 (D22), VCC = 3V3, GND = GND
 *   - LED Hijau         : GPIO17 (D17 / TX2) -> R 330 ohm -> Anoda (+), Katoda (-) -> GND
 *   - LED Merah         : GPIO16 (D16 / RX2) -> R 330 ohm -> Anoda (+), Katoda (-) -> GND
 *   - Buzzer TMB12A05   : GPIO18 (D18)       -> R 330 ohm -> Buzzer (+), (-) -> GND (HIGH = ON)
 *
 * Fungsi Utama:
 *   1. Penerima ESP-NOW 2-Arah (Auto-Pairing ke Unicast, Ping-Pong RTT, PDR, RSSI).
 *   2. Kendali Digital Lokal (OLED, LED Hijau/Merah, Buzzer) + Deteksi Sensor Offline (>5 detik).
 *   3. Hotspot Wi-Fi AP ("TKD_JSN_Kelompok2") + Web Dashboard (http://192.168.4.1/)
 *      + Siaran JSON UDP port 4210 untuk pencatatan data artikel di laptop.
 */

#include <Wire.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WebServer.h>
#include <Preferences.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_system.h>
#include <esp_idf_version.h>
#include <esp_arduino_version.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <ctype.h>
#include <math.h>
#include <string.h>
#include <time.h>
#include "FlameLogic.h"
#include "EspNowProtocol.h"
#include "TelegramNotifier.h"
#include "FusionLogic.h"
#include "WebDashboard.h"


// ===================== KONFIGURASI PIN GATEWAY =====================
const uint8_t SDA_OLED   = 21;
const uint8_t SCL_OLED   = 22;
const uint8_t LED_HIJAU  = 17;
const uint8_t LED_MERAH  = 16;
const uint8_t PIN_BUZZER = 18;
const uint8_t BUZZER_ON  = HIGH;
const uint8_t BUZZER_OFF = LOW;
// Slot opsional integrasi tugas catu daya TKD (isi pin ADC1, mis. 34/35, jika pembagi tegangan suplai dipasang)
const int8_t  PIN_VSUPPLY_ADC = -1;
const float   VSUPPLY_DIVIDER_RATIO = 2.0f;

// ===================== KONFIGURASI JARINGAN & TELEGRAM DEFAULT =====================
const bool JSN_AKTIF = true;
const char* WIFI_SSID     = "RimbaNet_Gateway";
const char* WIFI_PASSWORD = "Rimba2026";
const uint8_t WIFI_AP_CH  = ESPNOW_DEFAULT_CHANNEL;
// Nilai default awal (dapat diubah langsung lewat Web Dashboard & disimpan permanen di NVS)
const char* DEFAULT_ROUTER_SSID     = "";
const char* DEFAULT_ROUTER_PASSWORD = "";
const char* DEFAULT_TG_BOT_TOKEN    = "";
const char* DEFAULT_TG_CHAT_ID      = "";
const uint16_t PORT_PENERIMA = 4210;
const char* NODE_ID = "RIMBANET_GW01";

// ===================== PARAMETER AMBANG, NVS & WAKTU =====================
// Parameter rancangan prototipe (dapat disetel ulang melalui Web Dashboard & NVS).
ThresholdConfig thr = defaultThresholds();
const uint32_t API_TAHAN_MS = 2000;
const uint32_t SENSOR_OFFLINE_MS = 5000;

char routerSsid[40] = "";
char routerPass[64] = "";
TelegramConfig tgCfg = {false, "", "", 15};
OperationalProfile opProfile = PROFILE_OPERATIONAL;
EnvTrendTracker envTrend;

// Diagnostik daya & reset reason ESP32
const char* gwResetReasonStr = "UNKNOWN";
bool gwWasBrownout = false;
float gwSupplyVolt = NAN;

// ===================== OBJEK PERANGKAT & JARINGAN =====================
Adafruit_SH1106G oled(128, 64, &Wire, -1);
WiFiUDP udp;
WebServer web(80);
Preferences gwPrefs;
bool oledSiap = false, wifiSiap = false, webSiap = false;

const char* namaResetReason(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON:  return "POWERON";
    case ESP_RST_EXT:      return "EXT_PIN";
    case ESP_RST_SW:       return "SW_RESET";
    case ESP_RST_PANIC:    return "PANIC";
    case ESP_RST_INT_WDT:  return "INT_WDT";
    case ESP_RST_TASK_WDT: return "TASK_WDT";
    case ESP_RST_WDT:      return "WDT";
    case ESP_RST_DEEPSLEEP:return "DEEPSLEEP";
    case ESP_RST_BROWNOUT: return "BROWNOUT (BOD)";
    case ESP_RST_SDIO:     return "SDIO";
    default:               return "UNKNOWN";
  }
}

void muatKonfigurasiNvs() {
  gwPrefs.begin("tkd-gw", true);
  String sSsid = gwPrefs.getString("r_ssid", DEFAULT_ROUTER_SSID);
  String sPass = gwPrefs.getString("r_pass", DEFAULT_ROUTER_PASSWORD);
  String sTok  = gwPrefs.getString("tg_tok", DEFAULT_TG_BOT_TOKEN);
  String sChat = gwPrefs.getString("tg_chat", DEFAULT_TG_CHAT_ID);
  tgCfg.enabled     = gwPrefs.getBool("tg_en", sTok.length() > 0 && sChat.length() > 0);
  tgCfg.cooldownSec = gwPrefs.getUShort("tg_cd", 15);
  if (tgCfg.cooldownSec < 5) tgCfg.cooldownSec = 5;

  ThresholdConfig loaded = defaultThresholds();
  loaded.tSiagaOn    = gwPrefs.getFloat("t_son",  loaded.tSiagaOn);
  loaded.tSiagaOff   = gwPrefs.getFloat("t_soff", loaded.tSiagaOff);
  loaded.tBahayaOn   = gwPrefs.getFloat("t_bon",  loaded.tBahayaOn);
  loaded.tBahayaOff  = gwPrefs.getFloat("t_boff", loaded.tBahayaOff);
  loaded.mqSiagaOn   = gwPrefs.getInt("m_son",    loaded.mqSiagaOn);
  loaded.mqSiagaOff  = gwPrefs.getInt("m_soff",   loaded.mqSiagaOff);
  loaded.mqBahayaOn  = gwPrefs.getInt("m_bon",    loaded.mqBahayaOn);
  loaded.mqBahayaOff = gwPrefs.getInt("m_boff",   loaded.mqBahayaOff);
  loaded.flameConfirmMs = gwPrefs.getUShort("fl_conf", loaded.flameConfirmMs);
  uint8_t profVal = gwPrefs.getUChar("op_prof", (uint8_t)PROFILE_OPERATIONAL);
  opProfile = (profVal == (uint8_t)PROFILE_DEMO) ? PROFILE_DEMO : PROFILE_OPERATIONAL;
  gwPrefs.end();

  strncpy(routerSsid, sSsid.c_str(), sizeof(routerSsid) - 1);
  routerSsid[sizeof(routerSsid) - 1] = '\0';
  strncpy(routerPass, sPass.c_str(), sizeof(routerPass) - 1);
  routerPass[sizeof(routerPass) - 1] = '\0';
  strncpy(tgCfg.botToken, sTok.c_str(), sizeof(tgCfg.botToken) - 1);
  tgCfg.botToken[sizeof(tgCfg.botToken) - 1] = '\0';
  strncpy(tgCfg.chatId, sChat.c_str(), sizeof(tgCfg.chatId) - 1);
  tgCfg.chatId[sizeof(tgCfg.chatId) - 1] = '\0';

  thr = validateThresholds(loaded) ? loaded : defaultThresholds();
}

void simpanKonfigurasiNvs() {
  gwPrefs.begin("tkd-gw", false);
  gwPrefs.putString("r_ssid", routerSsid);
  gwPrefs.putString("r_pass", routerPass);
  gwPrefs.putString("tg_tok", tgCfg.botToken);
  gwPrefs.putString("tg_chat", tgCfg.chatId);
  gwPrefs.putBool("tg_en", tgCfg.enabled);
  gwPrefs.putUShort("tg_cd", tgCfg.cooldownSec);
  gwPrefs.putFloat("t_son",  thr.tSiagaOn);
  gwPrefs.putFloat("t_soff", thr.tSiagaOff);
  gwPrefs.putFloat("t_bon",  thr.tBahayaOn);
  gwPrefs.putFloat("t_boff", thr.tBahayaOff);
  gwPrefs.putInt("m_son",    thr.mqSiagaOn);
  gwPrefs.putInt("m_soff",   thr.mqSiagaOff);
  gwPrefs.putInt("m_bon",    thr.mqBahayaOn);
  gwPrefs.putInt("m_boff",   thr.mqBahayaOff);
  gwPrefs.putUShort("fl_conf", thr.flameConfirmMs);
  gwPrefs.putUChar("op_prof", (uint8_t)opProfile);
  gwPrefs.end();
}

void bacaTeganganSuplai() {
  if (PIN_VSUPPLY_ADC < 0) {
    gwSupplyVolt = NAN;
    return;
  }
  uint32_t mv = analogReadMilliVolts(PIN_VSUPPLY_ADC);
  gwSupplyVolt = (mv / 1000.0f) * VSUPPLY_DIVIDER_RATIO;
}

// ===================== STATE ESP-NOW =====================
portMUX_TYPE espMux = portMUX_INITIALIZER_UNLOCKED;
volatile bool hasPendingPair = false;
PairPacket pendingPair = {};
uint8_t pendingPairSrcMac[6] = {0};

volatile bool hasPendingTel = false;
SensorTelemetryPacket pendingTel = {};
uint8_t pendingTelSrcMac[6] = {0};
int8_t pendingTelRssi = 0;

volatile bool hasPendingPong = false;
PingPongPacket pendingPong = {};
uint32_t pendingPongRxUs = 0;

bool sensorMacKnown = false;
uint8_t sensorMac[6] = {0};
bool espnowEverConnected = false;
bool sensorOnline = false;
bool prevSensorOnline = false;
uint32_t lastSensorRxMs = 0;
int8_t lastRssiDbm = 0;
float lastRttMs = -1.0f;
uint32_t pingSeq = 0, tPing = 0;

// Pelacakan PDR ESP-NOW berdasarkan nomor urut paket sensor
uint32_t prevSensorBootIdNum = 0;
char sensorBootIdStr[12] = "00000000";
uint32_t firstSensorSeq = 0, lastSensorSeq = 0, uniqueSensorRx = 0, expectedSensorRx = 0;
float espnowPdrPct = 0.0f;

// Retransmisi perintah 2-arah ke Sensor
uint32_t cmdSeq = 0;
GatewayCommandPacket lastCmdSent = {};
bool cmdRetryPending = false;
uint32_t cmdRetryAtMs = 0;

// Data telemetri terakhir dari Sensor
SensorTelemetryPacket tel = {};
bool prevBaseDone = false, prevCalOk = false;

// ===================== STATE KENDALI & UI =====================
char bootId[18];
char mode = 'A';
bool buzzerMute = false;
bool testLED = false, testBuzzer = false;
uint32_t mulaiLED = 0, mulaiBuzzer = 0;

// ===================== SIMULASI PWM LED (GPIO 17 HIJAU, GPIO 16 MERAH) =====================
enum LedPwmMode : uint8_t {
  LED_PWM_OFF       = 0,  // Otomatis mengikuti FSM
  LED_PWM_REDUP     = 1,  // Kedua LED redup (20% duty)
  LED_PWM_TERANG    = 2,  // Kedua LED terang penuh (100% duty)
  LED_PWM_HIJAU     = 3,  // Hanya LED Hijau (mengikuti duty manual / 100%)
  LED_PWM_MERAH     = 4,  // Hanya LED Merah (mengikuti duty manual / 100%)
  LED_PWM_FLIPFLOP  = 5,  // Flip-flop bergantian Hijau <-> Merah (400 ms)
  LED_PWM_BREATH    = 6,  // Breathing / fade halus kedua LED (0 -> 255 -> 0)
  LED_PWM_CROSSFADE = 7,  // Cross-fade berlawanan Hijau <-> Merah
  LED_PWM_STROBO    = 8,  // Strobo darurat (3x Merah, 3x Hijau)
  LED_PWM_MANUAL    = 9   // Duty cycle manual bebas (0..255) via Web/API
};
LedPwmMode ledPwmMode = LED_PWM_OFF;
uint8_t ledPwmManualG = 128;
uint8_t ledPwmManualR = 128;
uint8_t ledPwmOutG = 0;
uint8_t ledPwmOutR = 0;

const char* ledPwmModeName(uint8_t m) {
  switch (m) {
    case LED_PWM_REDUP:     return "REDUP";
    case LED_PWM_TERANG:    return "TERANG";
    case LED_PWM_HIJAU:     return "HIJAU";
    case LED_PWM_MERAH:     return "MERAH";
    case LED_PWM_FLIPFLOP:  return "FLIPFLOP";
    case LED_PWM_BREATH:    return "BREATH";
    case LED_PWM_CROSSFADE: return "CROSSFADE";
    case LED_PWM_STROBO:    return "STROBO";
    case LED_PWM_MANUAL:    return "MANUAL";
    default:                return "AUTO";
  }
}

void hitungSimulasiLedPwm(uint32_t now, uint8_t& outG, uint8_t& outR) {
  uint32_t phase2400 = now % 2400;
  uint8_t tri = (phase2400 < 1200)
      ? (uint8_t)((phase2400 * 255UL) / 1200UL)
      : (uint8_t)(((2400UL - phase2400) * 255UL) / 1200UL);

  switch (ledPwmMode) {
    case LED_PWM_REDUP:
      outG = 51;   // ~20% duty cycle
      outR = 51;
      break;
    case LED_PWM_TERANG:
      outG = 255;  // 100% duty cycle
      outR = 255;
      break;
    case LED_PWM_HIJAU:
      outG = (ledPwmManualG > 0) ? ledPwmManualG : 255;
      outR = 0;
      break;
    case LED_PWM_MERAH:
      outG = 0;
      outR = (ledPwmManualR > 0) ? ledPwmManualR : 255;
      break;
    case LED_PWM_FLIPFLOP: {
      bool tog = ((now / 400) % 2) == 0;
      outG = tog ? 255 : 0;
      outR = tog ? 0 : 255;
      break;
    }
    case LED_PWM_BREATH:
      outG = tri;
      outR = tri;
      break;
    case LED_PWM_CROSSFADE:
      outG = tri;
      outR = (uint8_t)(255 - tri);
      break;
    case LED_PWM_STROBO: {
      uint32_t step = (now / 90) % 12;
      bool onR = (step == 0 || step == 2 || step == 4);
      bool onG = (step == 6 || step == 8 || step == 10);
      outR = onR ? 255 : 0;
      outG = onG ? 255 : 0;
      break;
    }
    case LED_PWM_MANUAL:
      outG = ledPwmManualG;
      outR = ledPwmManualR;
      break;
    default:
      outG = 0;
      outR = 0;
      break;
  }
}

float suhuAsli = NAN, rhAsli = NAN;
float suhu = NAN, rh = NAN;
int mqRaw = 0, mqFilter = 0, mqMv = 0, mq = 0;
uint32_t mqWarmupRemMs = 60000;
bool dhtValidAsli = false, mqSiapAsli = false, mqSiap = false;
int levelApiAktif = HIGH;
uint8_t flameRawMaskAsli = 0, flameActiveMaskAsli = 0, flameDomZoneAsli = 0;
uint16_t flameAAsli[5] = {0};
uint32_t flameEdgesAsli = 0;

uint8_t ctrlFlameRawMask = 0, ctrlFlameActiveMask = 0, ctrlFlameDomZone = 0;
uint16_t ctrlFlameA[5] = {0};
bool api = false, flamePending = false, solarSuspect = false;
uint8_t flameCountCtrl = 0;
bool tSiaga = false, tBahaya = false, mSiaga = false, mBahaya = false;
bool buzzerNyala = false;
const char* status = "MENUNGGU";
const char* sebab  = "Menunggu ESP-NOW sensor";

uint32_t tLayar = 0, tLog = 0, tKirim = 0, urutanUdp = 0;

bool simulasi() { return mode >= '0' && mode <= '8'; }
bool testing()  { return mode == 'D' || mode == 'M' || mode == 'F' || mode == 'K'; }
const char* jenisMode() {
  if (simulasi()) return "SIMULASI";
  if (testing())  return "TESTING";
  return "ASLI";
}

// ===================== CALLBACK ESP-NOW =====================
#if defined(ESP_IDF_VERSION) && ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 5, 0)
void onEspNowSent(const wifi_tx_info_t* txInfo, esp_now_send_status_t statusSend) {
  (void)txInfo; (void)statusSend;
}
#else
void onEspNowSent(const uint8_t* macAddr, esp_now_send_status_t statusSend) {
  (void)macAddr; (void)statusSend;
}
#endif

#if defined(ESP_ARDUINO_VERSION) && ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
void onEspNowRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  if (!info || !data || len < 6) return;
  const uint8_t* srcMac = info->src_addr;
  int8_t rssi = info->rx_ctrl ? (int8_t)info->rx_ctrl->rssi : 0;
#else
void onEspNowRecv(const uint8_t* macAddr, const uint8_t* data, int len) {
  if (!macAddr || !data || len < 6) return;
  const uint8_t* srcMac = macAddr;
  int8_t rssi = 0;
#endif
  uint8_t pktType = data[3];
  if (pktType == PKT_PAIR_REQ) {
    PairPacket pkt;
    if (verifyPacket(data, (size_t)len, PKT_PAIR_REQ, pkt)) {
      portENTER_CRITICAL_ISR(&espMux);
      memcpy((void*)&pendingPair, &pkt, sizeof(pkt));
      memcpy((void*)pendingPairSrcMac, srcMac, 6);
      hasPendingPair = true;
      portEXIT_CRITICAL_ISR(&espMux);
    }
  } else if (pktType == PKT_TELEMETRY) {
    SensorTelemetryPacket pkt;
    if (verifyPacket(data, (size_t)len, PKT_TELEMETRY, pkt)) {
      portENTER_CRITICAL_ISR(&espMux);
      memcpy((void*)&pendingTel, &pkt, sizeof(pkt));
      memcpy((void*)pendingTelSrcMac, srcMac, 6);
      pendingTelRssi = rssi;
      hasPendingTel = true;
      portEXIT_CRITICAL_ISR(&espMux);
    }
  } else if (pktType == PKT_PONG) {
    PingPongPacket pong;
    if (verifyPacket(data, (size_t)len, PKT_PONG, pong)) {
      portENTER_CRITICAL_ISR(&espMux);
      memcpy((void*)&pendingPong, &pong, sizeof(pong));
      pendingPongRxUs = micros();
      hasPendingPong = true;
      portEXIT_CRITICAL_ISR(&espMux);
    }
  }
}

bool ensureSensorPeer(const uint8_t* mac) {
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, mac, 6);
  peer.channel = 0; // Gunakan channel radio saat ini (mengikuti AP/STA)
  peer.ifidx = WIFI_IF_STA;
  peer.encrypt = false;
  if (esp_now_is_peer_exist(mac)) return esp_now_mod_peer(&peer) == ESP_OK;
  return esp_now_add_peer(&peer) == ESP_OK;
}

void kirimPerintahSensor(uint8_t cmdCode) {
  if (!sensorMacKnown || !sensorOnline) {
    Serial.printf("[ESP-NOW] Tidak dapat mengirim perintah '%c': sensor belum terhubung.\n", (char)cmdCode);
    return;
  }
  GatewayCommandPacket cmd = {};
  cmd.cmd_code = cmdCode;
  cmd.reserved = 0;
  cmd.cmd_seq = ++cmdSeq;
  sealPacket(cmd, PKT_COMMAND, 1);

  ensureSensorPeer(sensorMac);
  esp_err_t err = esp_now_send(sensorMac, reinterpret_cast<const uint8_t*>(&cmd), sizeof(cmd));
  lastCmdSent = cmd;
  cmdRetryPending = true;
  cmdRetryAtMs = millis() + 80;
  Serial.printf("[ESP-NOW] Perintah '%c' (seq=%lu) dikirim ke Sensor: %s\n",
                (char)cmdCode, (unsigned long)cmd.cmd_seq, err == ESP_OK ? "OK" : "ERROR");
}

void prosesEspNow(uint32_t now) {
  // 1. Balas permintaan pairing dari Node Sensor
  if (hasPendingPair) {
    PairPacket req;
    uint8_t src[6];
    portENTER_CRITICAL(&espMux);
    memcpy(&req, (const void*)&pendingPair, sizeof(req));
    memcpy(src, (const void*)pendingPairSrcMac, 6);
    hasPendingPair = false;
    portEXIT_CRITICAL(&espMux);

    memcpy(sensorMac, src, 6);
    sensorMacKnown = true;
    ensureSensorPeer(sensorMac);

    PairPacket ack = {};
    uint8_t ch = WiFi.channel();
    ack.wifi_channel = (ch >= 1 && ch <= 13) ? ch : WIFI_AP_CH;
    ack.active_flame_level = (uint8_t)(levelApiAktif == HIGH ? 1 : 0);
    WiFi.macAddress(ack.mac);
    sealPacket(ack, PKT_PAIR_ACK, 1);
    esp_now_send(sensorMac, reinterpret_cast<const uint8_t*>(&ack), sizeof(ack));

    Serial.printf("[ESP-NOW] Pairing ACK dikirim ke Sensor %02X:%02X:%02X:%02X:%02X:%02X (Ch %u)\n",
                  sensorMac[0], sensorMac[1], sensorMac[2],
                  sensorMac[3], sensorMac[4], sensorMac[5], ack.wifi_channel);
  }

  // 2. Proses paket telemetri sensor
  if (hasPendingTel) {
    SensorTelemetryPacket pkt;
    int8_t rssi;
    uint8_t fallbackMac[6];
    portENTER_CRITICAL(&espMux);
    memcpy(&pkt, (const void*)&pendingTel, sizeof(pkt));
    memcpy(fallbackMac, (const void*)pendingTelSrcMac, 6);
    rssi = pendingTelRssi;
    hasPendingTel = false;
    portEXIT_CRITICAL(&espMux);

    if (!sensorMacKnown) {
      memcpy(sensorMac, fallbackMac, 6);
      sensorMacKnown = true;
      ensureSensorPeer(sensorMac);
    }

    tel = pkt;
    lastRssiDbm = rssi;
    lastSensorRxMs = now;
    espnowEverConnected = true;

    // Hitung PDR ESP-NOW per sesi boot sensor
    if (pkt.boot_id != prevSensorBootIdNum || pkt.seq < lastSensorSeq) {
      prevSensorBootIdNum = pkt.boot_id;
      snprintf(sensorBootIdStr, sizeof(sensorBootIdStr), "%08lx", (unsigned long)pkt.boot_id);
      firstSensorSeq = pkt.seq;
      lastSensorSeq = pkt.seq;
      uniqueSensorRx = 1;
    } else if (pkt.seq > lastSensorSeq) {
      lastSensorSeq = pkt.seq;
      uniqueSensorRx++;
    }
    expectedSensorRx = (lastSensorSeq >= firstSensorSeq) ? (lastSensorSeq - firstSensorSeq + 1) : 1;
    espnowPdrPct = (expectedSensorRx > 0) ? ((uniqueSensorRx * 100.0f) / expectedSensorRx) : 0.0f;
    if (espnowPdrPct > 100.0f) espnowPdrPct = 100.0f;

    // Salin nilai asli ke variabel Gateway
    suhuAsli = (pkt.temp_x10 == TEMP_RH_INVALID) ? NAN : (pkt.temp_x10 / 10.0f);
    rhAsli   = (pkt.rh_x10 == TEMP_RH_INVALID)   ? NAN : (pkt.rh_x10 / 10.0f);
    dhtValidAsli = (pkt.sensor_flags & SFLAG_DHT_OK) != 0 && isfinite(suhuAsli) && isfinite(rhAsli);
    mqRaw = pkt.mq_raw;
    mqFilter = pkt.mq_filter;
    mqMv = pkt.mq_mv;
    mqWarmupRemMs = pkt.mq_warmup_rem_ms;
    mqSiapAsli = (pkt.sensor_flags & SFLAG_MQ_READY) != 0;
    levelApiAktif = (pkt.sensor_flags & SFLAG_FLAME_ACT_HIGH) ? HIGH : LOW;
    flameRawMaskAsli = pkt.flame_raw_mask;
    flameActiveMaskAsli = pkt.flame_active_mask;
    for (int i = 0; i < 5; i++) flameAAsli[i] = pkt.flame_a[i];
    flameDomZoneAsli = pkt.flame_dom_zone;
    flameEdgesAsli = pkt.flame_edges_total;

    bool baseDone = (pkt.sensor_flags & SFLAG_MQ_BASE_DONE) != 0;
    if (baseDone && !prevBaseDone) {
      Serial.printf("[SENSOR] Baseline MQ selesai: min=%u max=%u avg=%u ADC\n",
                    pkt.baseline_mq_min, pkt.baseline_mq_max, pkt.baseline_mq_avg);
    }
    prevBaseDone = baseDone;

    bool calOk = (pkt.sensor_flags & SFLAG_FLAME_CAL_OK) != 0;
    if (calOk && !prevCalOk) {
      Serial.printf("[SENSOR] Uji B/C valid! Polaritas=%s. Ketik 'W' untuk menyimpan ke flash Sensor.\n",
                    levelApiAktif == HIGH ? "HIGH" : "LOW");
    }
    prevCalOk = calOk;
  }

  // 3. Proses balasan Pong untuk ukur RTT ESP-NOW
  if (hasPendingPong) {
    PingPongPacket pong;
    uint32_t rxUs;
    portENTER_CRITICAL(&espMux);
    memcpy(&pong, (const void*)&pendingPong, sizeof(pong));
    rxUs = pendingPongRxUs;
    hasPendingPong = false;
    portEXIT_CRITICAL(&espMux);

    if (pong.ping_seq == pingSeq) {
      uint32_t rttUs = rxUs - pong.origin_us;
      if (rttUs < 2000000UL) {
        lastRttMs = rttUs / 1000.0f;
      }
    }
  }

  // 4. Retransmisi perintah sekali agar andal (dideduplikasi Sensor via cmd_seq)
  if (cmdRetryPending && (int32_t)(now - cmdRetryAtMs) >= 0) {
    cmdRetryPending = false;
    if (sensorMacKnown && sensorOnline) {
      esp_now_send(sensorMac, reinterpret_cast<const uint8_t*>(&lastCmdSent), sizeof(lastCmdSent));
    }
  }

  // 5. Status online/offline & kirim Ping periodik
  sensorOnline = espnowEverConnected && (now - lastSensorRxMs <= SENSOR_OFFLINE_MS);
  if (sensorOnline != prevSensorOnline) {
    prevSensorOnline = sensorOnline;
    Serial.println(sensorOnline
      ? "[ESP-NOW] Status link: TERHUBUNG dengan Node Sensor."
      : "[ESP-NOW] PERINGATAN: Node Sensor OFFLINE (>5 detik tanpa paket)!");
  }

  if (sensorOnline && sensorMacKnown && now - tPing >= 2000) {
    tPing = now;
    PingPongPacket ping = {};
    ping.ping_seq = ++pingSeq;
    ping.origin_us = micros();
    sealPacket(ping, PKT_PING, 1);
    esp_now_send(sensorMac, reinterpret_cast<const uint8_t*>(&ping), sizeof(ping));
  }
}

// ===================== KENDALI DIGITAL GATEWAY =====================
void histeresis(float nilai, float on, float off, bool& aktif) {
  if (!isfinite(nilai)) return;
  if (nilai >= on) aktif = true;
  else if (nilai <= off) aktif = false;
}

void kendali(uint32_t now) {
  bool sim = simulasi();
  suhu = suhuAsli;
  rh = rhAsli;
  mq = mqFilter;
  mqSiap = mqSiapAsli;
  ctrlFlameRawMask = flameRawMaskAsli;
  ctrlFlameActiveMask = flameActiveMaskAsli;
  ctrlFlameDomZone = flameDomZoneAsli;
  for (int i = 0; i < 5; i++) ctrlFlameA[i] = flameAAsli[i];

  if (sim) {
    suhu = 28.0f; rh = 70.0f; mq = 600; mqSiap = true;
    ctrlFlameRawMask = 0; ctrlFlameActiveMask = 0; ctrlFlameDomZone = 0;
    const uint16_t simCalm[5] = {180, 195, 210, 190, 175};
    for (int i = 0; i < 5; i++) ctrlFlameA[i] = simCalm[i];

    switch (mode) {
      case '1': suhu = thr.tSiagaOn + 1.0f; break;
      case '2': suhu = thr.tBahayaOn + 3.0f; break;
      case '3': mq = thr.mqSiagaOn + 100; break;
      case '4': mq = thr.mqBahayaOn + 700; break;
      case '5':
        ctrlFlameRawMask = 0b00100; ctrlFlameActiveMask = 0b00100; ctrlFlameDomZone = 3;
        ctrlFlameA[1] = 620; ctrlFlameA[2] = 3450; ctrlFlameA[3] = 580;
        break;
      case '6':
        suhu = thr.tBahayaOn + 5.0f; rh = 40.0f; mq = thr.mqBahayaOn + 700;
        ctrlFlameRawMask = 0b00100; ctrlFlameActiveMask = 0b00100; ctrlFlameDomZone = 3;
        ctrlFlameA[1] = 740; ctrlFlameA[2] = 3820; ctrlFlameA[3] = 690;
        break;
      case '7': suhu = NAN; rh = NAN; break;
      case '8': mq = 0; break;
    }
  }

  static uint32_t flameConfirmMulai = 0;
  bool flameAktifSinyal = (ctrlFlameActiveMask != 0);
  if (sim || thr.flameConfirmMs == 0) {
    api = flameAktifSinyal;
    flamePending = false;
    flameConfirmMulai = 0;
  } else if (flameAktifSinyal) {
    if (flameConfirmMulai == 0) flameConfirmMulai = now;
    if (now - flameConfirmMulai >= thr.flameConfirmMs) {
      api = true;
      flamePending = false;
    } else {
      api = false;
      flamePending = true;
    }
  } else {
    flameConfirmMulai = 0;
    api = false;
    flamePending = false;
  }
  bool dhtValid = isfinite(suhu) && isfinite(rh) && rh >= 0.0f && rh <= 100.0f;
  static uint32_t mqAnomaliMulai = 0;
  bool mqAnomaliRaw = mqSiap && (mq >= 4090);
  if (!mqAnomaliRaw || sim) mqAnomaliMulai = 0;
  else if (mqAnomaliMulai == 0) mqAnomaliMulai = now;
  bool mqMeragukan = mqAnomaliRaw && (now - mqAnomaliMulai >= 3000);

  if (sim || sensorOnline) {
    histeresis(suhu, thr.tSiagaOn, thr.tSiagaOff, tSiaga);
    histeresis(suhu, thr.tBahayaOn, thr.tBahayaOff, tBahaya);
    if (mqSiap) {
      histeresis(mq, (float)thr.mqSiagaOn, (float)thr.mqSiagaOff, mSiaga);
      histeresis(mq, (float)thr.mqBahayaOn, (float)thr.mqBahayaOff, mBahaya);
    }
  }

  if (!sim && sensorOnline && dhtValidAsli) {
    envTrend.update(now, suhuAsli, rhAsli);
  }
  flameCountCtrl = countFlameChannels(ctrlFlameActiveMask);
  solarSuspect = false;

  bool bahaya = false;
  static char sebabApiBuf[40];
  status = "NORMAL";
  sebab  = "Di bawah ambang demo";

  if (!sim && !sensorOnline) {
    if (!espnowEverConnected && now < SENSOR_OFFLINE_MS) {
      status = "MENUNGGU";
      sebab  = "Menunggu ESP-NOW sensor";
    } else {
      status = "GANGGUAN";
      sebab  = "Sensor ESP-NOW offline";
    }
    bahaya = false;
  } else if (!sim && opProfile == PROFILE_OPERATIONAL) {
    FusionInput fi = {
      suhu, rh, envTrend.tempRiseC(), envTrend.rhDropPct(),
      dhtValid, mqSiap, mqMeragukan,
      tSiaga, tBahaya, mSiaga, mBahaya,
      api ? ctrlFlameActiveMask : (uint8_t)0
    };
    // Jika masih menunggu flameConfirmMs, tetap laporkan kanal aktif agar deteksi 5/5 & SIAGA bekerja
    if (flamePending && !api) fi.flameActiveMask = ctrlFlameActiveMask;
    FusionResult fr = evaluateOperationalFusion(fi);
    status = fr.status;
    sebab = fr.reason;
    bahaya = fr.bahaya;
    solarSuspect = fr.solarSuspect;
    flameCountCtrl = fr.flameCount;
    if (flamePending && bahaya) {
      // Tahan eskalasi ke BAHAYA jika api belum melewati waktu konfirmasi anti-kilat
      bahaya = false;
      status = "SIAGA";
      sebab = "Api sesaat (konfirmasi)";
    }
  } else {
    bahaya = (api || tBahaya || (mqSiap && mBahaya));
    if (bahaya) {
      status = "BAHAYA";
      if (api) {
        snprintf(sebabApiBuf, sizeof(sebabApiBuf), "API: %s", flameZoneName(ctrlFlameDomZone));
        sebab = sebabApiBuf;
      } else if (tBahaya) {
        sebab = (suhu >= thr.tBahayaOn) ? "Suhu di ambang bahaya" : "Histeresis bahaya suhu";
      } else {
        sebab = (mq >= thr.mqBahayaOn) ? "MQ di ambang bahaya" : "Histeresis bahaya MQ";
      }
    } else if (!dhtValid) {
      status = "GANGGUAN";
      sebab  = "Periksa DHT22 sensor";
    } else if (mqMeragukan) {
      status = "GANGGUAN";
      sebab  = "Periksa MQ/divider";
    } else if (tSiaga || (mqSiap && mSiaga) || flamePending) {
      status = "SIAGA";
      sebab  = flamePending ? "Api sesaat (konfirmasi)"
        : tSiaga
        ? ((suhu >= thr.tSiagaOn) ? "Suhu di ambang siaga" : "Histeresis siaga suhu")
        : ((mq >= thr.mqSiagaOn) ? "MQ di ambang siaga" : "Histeresis siaga MQ");
    } else if (!mqSiap) {
      status = "PEMANASAN";
      sebab  = "Jeda MQ demo";
    }
  }

  bool hijau = (strcmp(status, "NORMAL") == 0);
  bool merah = bahaya;
  if (strcmp(status, "SIAGA") == 0)    merah = ((now / 500) % 2) == 0;
  if (strcmp(status, "GANGGUAN") == 0) hijau = merah = ((now / 250) % 2) == 0;
  buzzerNyala = bahaya && !buzzerMute;

  if (testing()) {
    status = "TESTING";
    sebab = (mode == 'D') ? "DHT: cek pembacaan" :
            (mode == 'F') ? "API 5-Ch: cek D/A" :
            (mode == 'K') ? "Rekam baseline MQ" : "MQ: cek ADC";
    hijau = merah = false;
    buzzerNyala = false;
    if (testLED && now - mulaiLED >= 4000) testLED = false;
    if (testBuzzer && now - mulaiBuzzer >= 1000) testBuzzer = false;
    if (testLED) {
      hijau = ((now - mulaiLED) / 1000) % 2 == 0;
      merah = !hijau;
    }
    if (testBuzzer) buzzerNyala = true;
  }

  if (ledPwmMode != LED_PWM_OFF) {
    hitungSimulasiLedPwm(now, ledPwmOutG, ledPwmOutR);
  } else {
    ledPwmOutG = hijau ? 255 : 0;
    ledPwmOutR = merah ? 255 : 0;
  }
  analogWrite(LED_HIJAU, ledPwmOutG);
  analogWrite(LED_MERAH, ledPwmOutR);
  digitalWrite(PIN_BUZZER, buzzerNyala ? BUZZER_ON : BUZZER_OFF);
}

// ===================== TELEGRAM TRIGGER & MENU PERINTAH =====================
TelegramAlertItem buatItemTelegram(uint32_t now, bool isTest, bool isReply = false) {
  TelegramAlertItem it = {};
  strncpy(it.nodeId, NODE_ID, sizeof(it.nodeId) - 1);
  strncpy(it.opProfile, profileName(opProfile), sizeof(it.opProfile) - 1);
  strncpy(it.status, status, sizeof(it.status) - 1);
  strncpy(it.reason, isTest ? "Uji kirim manual dari Gateway/Web"
                   : isReply ? "Permintaan status dari Telegram" : sebab, sizeof(it.reason) - 1);
  strncpy(it.flameZone, flameZoneName(ctrlFlameDomZone), sizeof(it.flameZone) - 1);
  uint16_t peakA = 0;
  for (int i = 0; i < 5; i++) if (ctrlFlameA[i] > peakA) peakA = ctrlFlameA[i];
  it.flamePeakAdc = peakA;
  it.flameCount = flameCountCtrl;
  it.temp = suhu;
  it.rh = rh;
  it.mqFilter = mq;
  it.mqRaw = simulasi() ? mq : mqRaw;
  it.mqMv = mqMv;
  it.flame = api;
  it.solarSuspect = solarSuspect;
  it.buzzerMuted = buzzerMute;
  it.espnowOnline = sensorOnline;
  it.rssi = lastRssiDbm;
  it.rttMs = lastRttMs;
  it.pdrPct = espnowPdrPct;
  it.uptimeMs = now;
  it.isTest = isTest;
  it.isReply = isReply;
  it.testTrialNo = 0;
  return it;
}

bool kirimTesTelegram(uint32_t now) {
  return telegramEnqueue(buatItemTelegram(now, true, false));
}

uint8_t kirimBatch5Telegram(uint32_t now) {
  return telegramEnqueueBatch5(buatItemTelegram(now, true, false));
}

void evaluasiNotifTelegram(uint32_t now) {
  static char prevSt[16] = "MENUNGGU";
  if (testing()) return;
  if (strcmp(status, prevSt) == 0) return;

  bool masukAlert = (strcmp(status, "BAHAYA") == 0) ||
                    (strcmp(status, "SIAGA") == 0) ||
                    (strcmp(status, "GANGGUAN") == 0);
  bool pulihNormal = (strcmp(status, "NORMAL") == 0) &&
                     (strcmp(prevSt, "BAHAYA") == 0 ||
                      strcmp(prevSt, "SIAGA") == 0 ||
                      strcmp(prevSt, "GANGGUAN") == 0);

  if (masukAlert || pulihNormal) {
    telegramEnqueue(buatItemTelegram(now, false));
  }
  strncpy(prevSt, status, sizeof(prevSt) - 1);
  prevSt[sizeof(prevSt) - 1] = '\0';
}

void ubahMode(char baru) {
  mode = baru;
  testLED = false;
  testBuzzer = false;
  if (baru == 'A') ledPwmMode = LED_PWM_OFF;
  tSiaga = tBahaya = mSiaga = mBahaya = false;
  Serial.printf("\nMODE=%c (%s)\n", mode, jenisMode());
}

void menu() {
  Serial.println("\n=== RIMBANET GATEWAY (ESP-NOW 2-ARAH + TELEGRAM + WEB KONTROL) ===");
  Serial.printf("MAC Gateway STA: %s | Hotspot: %s (Ch %u) | Reset: %s\n",
                WiFi.macAddress().c_str(), WIFI_SSID, WiFi.channel(), gwResetReasonStr);
  Serial.println("A = ASLI otomatis (terima ESP-NOW dari PCB Sensor)");
  Serial.println("D = Testing DHT22 | M = Testing MQ-2 | F = Testing Api 5-Ch");
  Serial.println("K = Perintahkan Sensor rekam baseline MQ 30 detik (setelah jeda 60s)");
  Serial.println("L/H = Set polaritas api LOW/HIGH ke Sensor | B/C/W = (Mode F) kalibrasi 5-Ch");
  Serial.println("V = Tes LED Gateway 4s | X = Siklus Simulasi PWM LED | Z = Tes Buzzer 1s | U = Mute | T = Tes Telegram | Y = Broadcast 5x");
  Serial.println("0=normal | 1=suhu siaga | 2=suhu bahaya | 3=MQ siaga | 4=MQ bahaya");
  Serial.println("5=api 5-ch (D3 tengah) | 6=semua bahaya | 7=DHT error | 8=MQ nol | ?=menu");
}

bool eksekusiPerintah(char c, uint32_t now, bool dariWeb) {
  c = (char)toupper((unsigned char)c);
  if (c == '?') { menu(); return true; }
  if (c == 'X') {
    ledPwmMode = (LedPwmMode)(((uint8_t)ledPwmMode + 1) % 9); // Siklus AUTO -> REDUP..STROBO -> AUTO
    Serial.printf("[%s] Simulasi PWM LED: %s (mode=%u)\n",
                  dariWeb ? "WEB" : "SER", ledPwmModeName(ledPwmMode), (unsigned)ledPwmMode);
    return true;
  }
  if (c == 'U') {
    buzzerMute = !buzzerMute;
    Serial.printf("[%s] Buzzer Mute: %s\n", dariWeb ? "WEB" : "SER", buzzerMute ? "AKTIF (diam)" : "NONAKTIF (bunyi)");
    return true;
  }
  if (c == 'P') {
    opProfile = (opProfile == PROFILE_OPERATIONAL) ? PROFILE_DEMO : PROFILE_OPERATIONAL;
    simpanKonfigurasiNvs();
    Serial.printf("[%s] Profil Operasi: %s\n", dariWeb ? "WEB" : "SER", profileName(opProfile));
    return true;
  }
  if (c == 'T') {
    bool queued = kirimTesTelegram(now);
    Serial.printf("[%s] Tes Telegram %s\n", dariWeb ? "WEB" : "SER", queued ? "dimasukkan antrean" : "gagal masuk antrean");
    return queued;
  }
  if (c == 'Y') {
    uint8_t q = kirimBatch5Telegram(now);
    Serial.printf("[%s] Batch 5x Broadcast Telegram: %u/5 antrean masuk\n", dariWeb ? "WEB" : "SER", (unsigned)q);
    return q > 0;
  }
  if (c == 'L' || c == 'H') {
    kirimPerintahSensor((uint8_t)c);
    return true;
  }
  if (c == 'B' || c == 'C' || c == 'W') {
    if (mode != 'F') {
      if (dariWeb) ubahMode('F');
      else {
        Serial.println("Masuk mode F terlebih dahulu untuk kalibrasi Sensor Api.");
        return false;
      }
    }
    kirimPerintahSensor((uint8_t)c);
    return true;
  }
  if (c == 'K') {
    ubahMode('K');
    kirimPerintahSensor(GCMD_MQ_BASE_K);
    return true;
  }
  if (c == 'V' || c == 'Z') {
    ubahMode('M');
    if (c == 'V') { testLED = true; mulaiLED = now; }
    else { testBuzzer = true; mulaiBuzzer = now; }
    return true;
  }
  if (c == 'A' || c == 'D' || c == 'M' || c == 'F' || (c >= '0' && c <= '8')) {
    if (c == 'A') kirimPerintahSensor(GCMD_ABORT_A);
    ubahMode(c);
    return true;
  }
  return false;
}

void perintah(uint32_t now) {
  while (Serial.available()) {
    char c = (char)toupper((unsigned char)Serial.read());
    if (c == '\r' || c == '\n' || c == ' ' || c == '\t') continue;
    if (!eksekusiPerintah(c, now, false)) {
      Serial.println("Perintah tidak dikenal. Ketik '?'.");
    }
  }
}

// ===================== TAMPILAN OLED & LOG SERIAL =====================
void layar(uint32_t now) {
  if (!oledSiap || now - tLayar < 400) return;
  tLayar = now;

  // Cari channel analog tertinggi untuk info singkat
  uint8_t peakCh = 1;
  uint16_t peakVal = ctrlFlameA[0];
  for (int i = 1; i < 5; i++) {
    if (ctrlFlameA[i] > peakVal) { peakVal = ctrlFlameA[i]; peakCh = (uint8_t)(i + 1); }
  }

  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SH110X_WHITE);
  oled.setTextWrap(false);

  // Baris 1 (<=21 char): Mode & status link RSSI
  oled.setCursor(0, 0);
  if (simulasi()) {
    oled.printf("SIM-%c       %s", mode, sensorOnline ? "RX:OK" : "LOCAL");
  } else if (testing()) {
    oled.printf("TEST-%c     %s", mode, sensorOnline ? "RX:OK" : "NO-RX");
  } else if (sensorOnline) {
    oled.printf("ASLI    RSSI:%ddBm", (int)lastRssiDbm);
  } else {
    oled.print("ASLI      NO-RX (OFF)");
  }
  oled.drawFastHLine(0, 9, 128, SH110X_WHITE);

  // Baris 2: Suhu & RH
  oled.setCursor(0, 12);
  if (isfinite(suhu) && isfinite(rh)) {
    oled.printf("T:%4.1fC    RH:%3.0f%%", suhu, rh);
  } else {
    oled.print("T:ERR      RH:ERR");
  }

  // Baris 3: MQ-2
  oled.setCursor(0, 22);
  if (!simulasi() && !sensorOnline) {
    oled.print("MQ:----  Sensor Off");
  } else if (!mqSiap) {
    oled.printf("MQ:%4d  Warm:%2lus", mq, (unsigned long)((mqWarmupRemMs + 999) / 1000));
  } else {
    oled.printf("MQ:%4d ADC   SIAP", mq);
  }

  // Baris 4: Digital 5-Ch + Zona
  oled.setCursor(0, 32);
  oled.printf("D:%d%d%d%d%d  Z:%s",
              (ctrlFlameActiveMask & 1) ? 1 : 0,
              (ctrlFlameActiveMask & 2) ? 1 : 0,
              (ctrlFlameActiveMask & 4) ? 1 : 0,
              (ctrlFlameActiveMask & 8) ? 1 : 0,
              (ctrlFlameActiveMask & 16) ? 1 : 0,
              flameZoneShort(ctrlFlameDomZone));

  // Baris 5: Puncak Analog + PDR / countdown kalibrasi
  oled.setCursor(0, 42);
  if ((tel.sensor_flags & (SFLAG_MQ_BASE_RUN | SFLAG_FLAME_CAL_RUN)) && sensorOnline && !simulasi()) {
    oled.printf("Kalibrasi sisa: %2us", (unsigned)tel.cal_countdown_s);
  } else {
    oled.printf("Pk:A%u=%4u PDR:%3.0f%%", (unsigned)peakCh, (unsigned)peakVal, espnowPdrPct);
  }

  // Baris 6: Status & Buzzer (atau info Simulasi PWM LED bila aktif)
  oled.setCursor(0, 54);
  if (ledPwmMode != LED_PWM_OFF) {
    unsigned pctG = (unsigned)((ledPwmOutG * 100UL + 127UL) / 255UL);
    unsigned pctR = (unsigned)((ledPwmOutR * 100UL + 127UL) / 255UL);
    oled.printf("PWM:%-5.5s H%3u%% M%3u%%", ledPwmModeName(ledPwmMode), pctG, pctR);
  } else {
    const char* bzStr = buzzerNyala ? "ON" : (buzzerMute ? "MUTE" : "OFF");
    oled.printf("%-8s  Bz:%s", status, bzStr);
  }

  oled.display();
}

void formatTimestampSerial(uint32_t nowMs, char* out, size_t cap) {
  time_t ep = time(nullptr);
  if (ep > 1700000000L) {
    struct tm tmNow;
    localtime_r(&ep, &tmNow);
    snprintf(out, cap, "[%02d:%02d:%02d.%03lu]",
             tmNow.tm_hour, tmNow.tm_min, tmNow.tm_sec, (unsigned long)(nowMs % 1000u));
  } else {
    uint32_t s = nowMs / 1000u;
    snprintf(out, cap, "[+%02lu:%02lu:%02lu.%03lu]",
             (unsigned long)(s / 3600u), (unsigned long)((s / 60u) % 60u),
             (unsigned long)(s % 60u), (unsigned long)(nowMs % 1000u));
  }
}

void laporan(uint32_t now) {
  if (now - tLog < 1000) return;
  tLog = now;
  char ts[20];
  formatTimestampSerial(now, ts, sizeof(ts));
  Serial.printf("%s [%s m=%c p=%s] STATUS=%-8s Bz=%s | T=%.1fC RH=%.1f%% MQ=%d(raw=%d,%dmV) | D=[%d%d%d%d%d] A=[%u,%u,%u,%u,%u] Zona=%s\n",
                ts, jenisMode(), mode, (opProfile == PROFILE_OPERATIONAL) ? "OPS" : "DEMO",
                status, buzzerMute ? "MUTE" : (buzzerNyala ? "ON" : "OFF"),
                suhu, rh, mq, mqRaw, mqMv,
                (ctrlFlameActiveMask & 1) ? 1 : 0, (ctrlFlameActiveMask & 2) ? 1 : 0,
                (ctrlFlameActiveMask & 4) ? 1 : 0, (ctrlFlameActiveMask & 8) ? 1 : 0,
                (ctrlFlameActiveMask & 16) ? 1 : 0,
                ctrlFlameA[0], ctrlFlameA[1], ctrlFlameA[2], ctrlFlameA[3], ctrlFlameA[4],
                flameZoneName(ctrlFlameDomZone));
  Serial.printf("  ESP-NOW: %s | RSSI=%ddBm | RTT=%.2fms | PDR=%.1f%% (%lu/%lu) | SensorACK=%lu/%lu | Sebab=%s\n",
                sensorOnline ? "TERHUBUNG" : "OFFLINE", (int)lastRssiDbm, lastRttMs,
                espnowPdrPct, (unsigned long)uniqueSensorRx, (unsigned long)expectedSensorRx,
                (unsigned long)tel.tx_ok_count, (unsigned long)tel.tx_fail_count, sebab);
}

// ===================== JSON PAYLOAD, WEB SERVER & UDP =====================
String angkaJSON(float x, int dec = 1) {
  return isfinite(x) ? String(x, dec) : String("null");
}

String escJSON(const char* s) {
  String out;
  if (!s) return out;
  out.reserve(strlen(s) + 8);
  for (; *s; ++s) {
    if (*s == '\"') out += "\\\"";
    else if (*s == '\\') out += "\\\\";
    else if (*s == '\n') out += "\\n";
    else if (*s == '\r') continue;
    else out += *s;
  }
  return out;
}

String dataJSON(uint32_t now, uint32_t seq) {
  uint32_t ageMs = espnowEverConnected ? (now - lastSensorRxMs) : now;
  TelegramStats tgs = telegramGetStats();
  String p;
  p.reserve(2800);
  p = "{\"node\":\"" + String(NODE_ID) + "\",\"seq\":" + String(seq);
  p += ",\"schema\":4,\"boot_id\":\"" + String(bootId) + "\"";
  p += ",\"uptime_ms\":" + String(now) + ",\"mode\":\"" + String(mode) + "\"";
  p += ",\"jenis_data\":\"" + String(jenisMode()) + "\"";
  p += ",\"simulation\":" + String(simulasi() ? "true" : "false");
  p += ",\"testing\":" + String(testing() ? "true" : "false");
  p += ",\"temperature\":" + angkaJSON(suhu) + ",\"humidity\":" + angkaJSON(rh);
  p += ",\"mq_adc\":" + String(mq) + ",\"mq_filter\":" + String(mq);
  p += ",\"mq_raw\":" + String(simulasi() ? mq : mqRaw) + ",\"mq_mv\":" + String(mqMv);
  p += ",\"mq_ready\":" + String(mqSiap ? "true" : "false");
  p += ",\"flame\":" + String(api ? "true" : "false");
  p += ",\"flame_zone\":" + String(ctrlFlameDomZone);
  p += ",\"flame_zone_label\":\"" + String(flameZoneName(ctrlFlameDomZone)) + "\"";
  p += ",\"flame_d_raw_mask\":" + String(ctrlFlameRawMask);
  p += ",\"flame_d_active_mask\":" + String(ctrlFlameActiveMask);
  p += ",\"flame_a\":[" + String(ctrlFlameA[0]) + "," + String(ctrlFlameA[1]) + "," +
       String(ctrlFlameA[2]) + "," + String(ctrlFlameA[3]) + "," + String(ctrlFlameA[4]) + "]";
  p += ",\"actual_temperature\":" + angkaJSON(suhuAsli) + ",\"actual_humidity\":" + angkaJSON(rhAsli);
  p += ",\"actual_mq_raw\":" + String(mqRaw) + ",\"actual_flame_do\":" + String(flameRawMaskAsli);
  p += ",\"actual_flame_stable\":" + String(flameActiveMaskAsli);
  p += ",\"flame_active_level\":\"" + String(levelApiAktif == HIGH ? "HIGH" : "LOW") + "\"";
  p += ",\"flame_gpio\":23,\"flame_edges\":" + String(flameEdgesAsli);
  p += ",\"flame_hold_ms\":" + String(API_TAHAN_MS);
  p += ",\"flame_confirm_ms\":" + String(thr.flameConfirmMs);
  p += ",\"flame_pending\":" + String(flamePending ? "true" : "false");
  p += ",\"flame_count\":" + String(flameCountCtrl);
  p += ",\"op_profile\":\"" + String(profileName(opProfile)) + "\"";
  p += ",\"solar_suspect\":" + String(solarSuspect ? "true" : "false");
  p += ",\"temp_rise_c\":" + angkaJSON(envTrend.tempRiseC(), 2);
  p += ",\"rh_drop_pct\":" + angkaJSON(envTrend.rhDropPct(), 2);
  p += ",\"reason\":\"" + escJSON(sebab) + "\"";
  p += ",\"temperature_warning\":" + String(tSiaga ? "true" : "false");
  p += ",\"temperature_danger\":" + String(tBahaya ? "true" : "false");
  p += ",\"temperature_warning_on\":" + angkaJSON(thr.tSiagaOn);
  p += ",\"temperature_warning_off\":" + angkaJSON(thr.tSiagaOff);
  p += ",\"temperature_danger_on\":" + angkaJSON(thr.tBahayaOn);
  p += ",\"temperature_danger_off\":" + angkaJSON(thr.tBahayaOff);
  p += ",\"mq_warning\":" + String(mqSiap && mSiaga ? "true" : "false");
  p += ",\"mq_danger\":" + String(mqSiap && mBahaya ? "true" : "false");
  p += ",\"mq_warning_on\":" + String(thr.mqSiagaOn);
  p += ",\"mq_warning_off\":" + String(thr.mqSiagaOff);
  p += ",\"mq_danger_on\":" + String(thr.mqBahayaOn);
  p += ",\"mq_danger_off\":" + String(thr.mqBahayaOff);
  p += ",\"dht_ok\":" + String(dhtValidAsli ? "true" : "false");
  p += ",\"mq_warmup_remaining_ms\":" + String(mqWarmupRemMs);
  p += ",\"espnow_connected\":" + String(sensorOnline ? "true" : "false");
  p += ",\"espnow_channel\":" + String(WiFi.channel());
  p += ",\"espnow_age_ms\":" + String(ageMs);
  p += ",\"espnow_rssi\":" + String((int)lastRssiDbm);
  p += ",\"espnow_rtt_ms\":" + String(lastRttMs, 2);
  p += ",\"espnow_pdr_pct\":" + String(espnowPdrPct, 1);
  p += ",\"espnow_rx_unique\":" + String(uniqueSensorRx);
  p += ",\"espnow_rx_expected\":" + String(expectedSensorRx);
  p += ",\"sensor_boot_id\":\"" + String(sensorBootIdStr) + "\"";
  p += ",\"sensor_seq\":" + String(tel.seq);
  p += ",\"sensor_uptime_ms\":" + String(tel.uptime_ms);
  p += ",\"sensor_tx_ok\":" + String(tel.tx_ok_count);
  p += ",\"sensor_tx_fail\":" + String(tel.tx_fail_count);
  p += ",\"ap_ip\":\"" + WiFi.softAPIP().toString() + "\"";
  p += ",\"router_ssid\":\"" + escJSON(routerSsid) + "\"";
  p += ",\"router_connected\":" + String(WiFi.status() == WL_CONNECTED ? "true" : "false");
  p += ",\"router_ip\":\"" + WiFi.localIP().toString() + "\"";
  p += ",\"gw_reset_reason\":\"" + escJSON(gwResetReasonStr) + "\"";
  p += ",\"gw_was_brownout\":" + String(gwWasBrownout ? "true" : "false");
  p += ",\"supply_v\":" + angkaJSON(gwSupplyVolt, 2);
  p += ",\"tg_enabled\":" + String(tgs.enabled ? "true" : "false");
  p += ",\"tg_configured\":" + String(tgs.configured ? "true" : "false");
  p += ",\"tg_chat_ids\":\"" + escJSON(tgCfg.chatId) + "\"";
  p += ",\"tg_reg_count\":" + String((unsigned)tgs.registeredCount);
  p += ",\"tg_cooldown_s\":" + String(tgCfg.cooldownSec);
  p += ",\"tg_sent_ok\":" + String(tgs.sentOk);
  p += ",\"tg_sent_fail\":" + String(tgs.sentFail);
  p += ",\"tg_last_ok\":" + String(tgs.lastOk ? "true" : "false");
  p += ",\"tg_last_http\":" + String(tgs.lastHttpCode);
  p += ",\"tg_last_latency_ms\":" + String(tgs.lastLatencyMs);
  p += ",\"tg_last_e2e_ms\":" + String(tgs.lastE2eMs);
  p += ",\"tg_trial_seq\":" + String((unsigned long)tgs.broadcastTrialSeq);
  p += ",\"tg_last_total_ms\":" + String((unsigned long)tgs.lastBroadcastTotalMs);
  p += ",\"tg_last_error\":\"" + escJSON(tgs.lastError) + "\"";
  p += ",\"tg_recipients\":[";
  for (uint8_t i = 0; i < tgs.lastBroadcastCount && i < TG_MAX_USERS; i++) {
    if (i > 0) p += ",";
    const TelegramRecipientResult& rr = tgs.lastRecipients[i];
    p += "{\"idx\":" + String((unsigned)rr.accountIndex) +
         ",\"chat_id\":\"" + escJSON(rr.chatId) +
         "\",\"ok\":" + String(rr.ok ? "true" : "false") +
         ",\"http\":" + String(rr.httpCode) +
         ",\"sent_at_ms\":" + String((unsigned long)rr.sentAtMs) +
         ",\"latency_ms\":" + String((unsigned long)rr.latencyMs) +
         ",\"delta_ms\":" + String((unsigned long)rr.deltaFromFirstMs) + "}";
  }
  p += "]";
  p += ",\"tg_logs\":[";
  for (uint8_t i = 0; i < tgs.logCount; i++) {
    if (i > 0) p += ",";
    const TelegramLogEntry& lg = tgs.logs[i];
    p += "{\"uptime_ms\":" + String(lg.uptimeMs) + ",\"status\":\"" + escJSON(lg.status) +
         "\",\"ok\":" + String(lg.ok ? "true" : "false") + ",\"http\":" + String(lg.httpCode) +
         ",\"latency_ms\":" + String(lg.latencyMs) + ",\"note\":\"" + escJSON(lg.note) + "\"}";
  }
  p += "]";
  p += ",\"status\":\"" + String(status) + "\",\"buzzer\":" + String(buzzerNyala ? "true" : "false");
  p += ",\"buzzer_muted\":" + String(buzzerMute ? "true" : "false");
  p += ",\"led_pwm_mode\":" + String((unsigned)ledPwmMode);
  p += ",\"led_pwm_name\":\"" + String(ledPwmModeName(ledPwmMode)) + "\"";
  p += ",\"led_pwm_green\":" + String((unsigned)ledPwmOutG);
  p += ",\"led_pwm_red\":" + String((unsigned)ledPwmOutR) + "}";
  return p;
}

void mulaiWeb() {
  web.on("/", HTTP_GET, []() {
    web.sendHeader("Cache-Control", "no-store");
    web.send_P(200, "text/html; charset=utf-8", WEB_DASHBOARD);
  });
  web.on("/api/sensors", HTTP_GET, []() {
    web.sendHeader("Cache-Control", "no-store");
    web.send(200, "application/json", dataJSON(millis(), urutanUdp));
  });
  web.on("/api/command", HTTP_POST, []() {
    web.sendHeader("Cache-Control", "no-store");
    String cmd = web.arg("cmd");
    if (cmd.length() != 1) {
      web.send(400, "application/json", "{\"ok\":false,\"message\":\"Parameter cmd harus 1 karakter\"}");
      return;
    }
    uint32_t now = millis();
    bool ok = eksekusiPerintah(cmd[0], now, true);
    if (ok) {
      kendali(now);
      web.send(200, "application/json",
               "{\"ok\":true,\"cmd\":\"" + cmd + "\",\"mode\":\"" + String(mode) +
               "\",\"status\":\"" + String(status) + "\",\"buzzer_muted\":" +
               String(buzzerMute ? "true" : "false") + "}");
    } else {
      web.send(400, "application/json", "{\"ok\":false,\"message\":\"Perintah tidak dikenal atau gagal\"}");
    }
  });
  web.on("/api/led_pwm", HTTP_POST, []() {
    web.sendHeader("Cache-Control", "no-store");
    if (web.hasArg("green")) {
      int g = web.arg("green").toInt();
      ledPwmManualG = (uint8_t)(g < 0 ? 0 : (g > 255 ? 255 : g));
    }
    if (web.hasArg("red")) {
      int r = web.arg("red").toInt();
      ledPwmManualR = (uint8_t)(r < 0 ? 0 : (r > 255 ? 255 : r));
    }
    if (web.hasArg("mode")) {
      int m = web.arg("mode").toInt();
      if (m < 0 || m > 9) {
        web.send(400, "application/json", "{\"ok\":false,\"message\":\"Mode PWM LED harus 0..9\"}");
        return;
      }
      ledPwmMode = (LedPwmMode)m;
    }
    uint32_t now = millis();
    kendali(now);
    Serial.printf("[WEB] Simulasi PWM LED: %s (mode=%u, H=%u, M=%u)\n",
                  ledPwmModeName(ledPwmMode), (unsigned)ledPwmMode, (unsigned)ledPwmOutG, (unsigned)ledPwmOutR);
    web.send(200, "application/json",
             "{\"ok\":true,\"mode\":" + String((unsigned)ledPwmMode) +
             ",\"name\":\"" + String(ledPwmModeName(ledPwmMode)) +
             "\",\"green\":" + String((unsigned)ledPwmOutG) +
             ",\"red\":" + String((unsigned)ledPwmOutR) + "}");
  });
  web.on("/api/telegram/test", HTTP_POST, []() {
    web.sendHeader("Cache-Control", "no-store");
    bool ok = kirimTesTelegram(millis());
    web.send(ok ? 200 : 503, "application/json",
             ok ? "{\"ok\":true,\"message\":\"Pesan uji Telegram dimasukkan ke antrean kirim\"}"
                : "{\"ok\":false,\"message\":\"Antrean Telegram penuh atau worker belum siap\"}");
  });
  web.on("/api/telegram/test5", HTTP_POST, []() {
    web.sendHeader("Cache-Control", "no-store");
    uint8_t q = kirimBatch5Telegram(millis());
    web.send(q > 0 ? 200 : 503, "application/json",
             q > 0 ? ("{\"ok\":true,\"queued\":" + String((unsigned)q) +
                      ",\"message\":\"Uji broadcast 5x ke semua akun terdaftar dimasukkan ke antrean\"}")
                   : "{\"ok\":false,\"message\":\"Gagal memasukkan batch uji 5x ke antrean\"}");
  });
  web.on("/api/config", HTTP_POST, []() {
    web.sendHeader("Cache-Control", "no-store");
    bool wifiChanged = false;

    if (web.hasArg("reset_thresholds") && web.arg("reset_thresholds") == "1") {
      thr = defaultThresholds();
    } else if (web.hasArg("t_siaga_on")) {
      ThresholdConfig cand = thr;
      cand.tSiagaOn    = web.arg("t_siaga_on").toFloat();
      cand.tSiagaOff   = web.arg("t_siaga_off").toFloat();
      cand.tBahayaOn   = web.arg("t_bahaya_on").toFloat();
      cand.tBahayaOff  = web.arg("t_bahaya_off").toFloat();
      cand.mqSiagaOn   = web.arg("mq_siaga_on").toInt();
      cand.mqSiagaOff  = web.arg("mq_siaga_off").toInt();
      cand.mqBahayaOn  = web.arg("mq_bahaya_on").toInt();
      cand.mqBahayaOff = web.arg("mq_bahaya_off").toInt();
      if (web.hasArg("flame_confirm_ms")) {
        int fc = web.arg("flame_confirm_ms").toInt();
        cand.flameConfirmMs = (uint16_t)(fc < 0 ? 0 : (fc > 5000 ? 5000 : fc));
      }
      if (!validateThresholds(cand)) {
        web.send(400, "application/json",
                 "{\"ok\":false,\"message\":\"Ambang tidak valid: pastikan OFF < ON dan SIAGA < BAHAYA\"}");
        return;
      }
      thr = cand;
      tSiaga = tBahaya = mSiaga = mBahaya = false;
    }

    if (web.hasArg("clear_router") && web.arg("clear_router") == "1") {
      routerSsid[0] = '\0';
      routerPass[0] = '\0';
      wifiChanged = true;
    } else if (web.hasArg("router_ssid")) {
      String ns = web.arg("router_ssid");
      ns.trim();
      if (strcmp(ns.c_str(), routerSsid) != 0) wifiChanged = true;
      strncpy(routerSsid, ns.c_str(), sizeof(routerSsid) - 1);
      routerSsid[sizeof(routerSsid) - 1] = '\0';
      if (web.hasArg("router_pass") && web.arg("router_pass").length() > 0) {
        String np = web.arg("router_pass");
        strncpy(routerPass, np.c_str(), sizeof(routerPass) - 1);
        routerPass[sizeof(routerPass) - 1] = '\0';
        wifiChanged = true;
      }
    }

    if (web.hasArg("tg_enabled")) {
      tgCfg.enabled = (web.arg("tg_enabled") == "1" || web.arg("tg_enabled") == "true");
    }
    if (web.hasArg("tg_token") && web.arg("tg_token").length() > 0) {
      String nt = web.arg("tg_token");
      nt.trim();
      strncpy(tgCfg.botToken, nt.c_str(), sizeof(tgCfg.botToken) - 1);
      tgCfg.botToken[sizeof(tgCfg.botToken) - 1] = '\0';
    }
    if (web.hasArg("tg_chat_id") && web.arg("tg_chat_id").length() > 0) {
      String nc = web.arg("tg_chat_id");
      nc.trim();
      strncpy(tgCfg.chatId, nc.c_str(), sizeof(tgCfg.chatId) - 1);
      tgCfg.chatId[sizeof(tgCfg.chatId) - 1] = '\0';
    }
    if (web.hasArg("tg_cooldown_s")) {
      int cd = web.arg("tg_cooldown_s").toInt();
      if (cd < 5) cd = 5;
      if (cd > 600) cd = 600;
      tgCfg.cooldownSec = (uint16_t)cd;
    }

    if (web.hasArg("op_profile")) {
      int pv = web.arg("op_profile").toInt();
      opProfile = (pv == (int)PROFILE_DEMO) ? PROFILE_DEMO : PROFILE_OPERATIONAL;
    }

    simpanKonfigurasiNvs();
    telegramUpdateConfig(tgCfg);

    if (wifiChanged) {
      if (routerSsid[0]) {
        WiFi.setAutoReconnect(true);
        WiFi.begin(routerSsid, routerPass);
        Serial.printf("[WIFI-STA] Menyambungkan ke '%s'...\n", routerSsid);
      } else {
        WiFi.disconnect(false);
        Serial.println("[WIFI-STA] Koneksi router dibersihkan (mode Hotspot AP saja).");
      }
    }

    web.send(200, "application/json", "{\"ok\":true,\"message\":\"Konfigurasi tersimpan permanen ke NVS ESP32\"}");
  });
  web.onNotFound([]() { web.send(404, "text/plain", "Tidak ditemukan"); });
  web.begin();
  webSiap = true;
  Serial.println("Web monitoring: http://" + WiFi.softAPIP().toString() + "/");
}

void jaringan(uint32_t now) {
  static const char* statusTerkirim = "";
  static char modeTerkirim = 0;
  static bool routerSebelumnya = false;
  if (!JSN_AKTIF) return;

  bool router = (WiFi.status() == WL_CONNECTED);
  if (router && !routerSebelumnya) {
    configTime(8 * 3600, 0, "pool.ntp.org", "time.nist.gov"); // Sinkron waktu WITA (UTC+8)
    Serial.printf("Web melalui router: http://%s/ (Channel Wi-Fi aktif: %u | NTP WITA aktif)\n",
                  WiFi.localIP().toString().c_str(), WiFi.channel());
  }
  routerSebelumnya = router;
  if (!wifiSiap) return;

  bool berubah = (strcmp(status, statusTerkirim) != 0) || (mode != modeTerkirim);
  if (now - tKirim < (berubah ? 250u : 2000u)) return;
  tKirim = now;

  uint8_t pelanggan = WiFi.softAPgetStationNum();
  if (pelanggan == 0 && !router) return;

  String p = dataJSON(now, ++urutanUdp);
  bool ok = false;
  if (pelanggan > 0 && udp.beginPacket(WiFi.softAPBroadcastIP(), PORT_PENERIMA)) {
    udp.print(p);
    ok = (udp.endPacket() == 1);
  }
  if (router && udp.beginPacket(WiFi.broadcastIP(), PORT_PENERIMA)) {
    udp.print(p);
    ok = (udp.endPacket() == 1) || ok;
  }
  if (ok) {
    statusTerkirim = status;
    modeTerkirim = mode;
  }
}

// ===================== SETUP & LOOP =====================
void setup() {
  Serial.begin(115200);
  delay(300);
  snprintf(bootId, sizeof(bootId), "%08lx%08lx", (unsigned long)esp_random(), (unsigned long)esp_random());

  esp_reset_reason_t rr = esp_reset_reason();
  gwResetReasonStr = namaResetReason(rr);
  gwWasBrownout = (rr == ESP_RST_BROWNOUT);
  if (PIN_VSUPPLY_ADC >= 0) {
    analogReadResolution(12);
    analogSetPinAttenuation(PIN_VSUPPLY_ADC, ADC_11db);
  }

  muatKonfigurasiNvs();

  digitalWrite(PIN_BUZZER, BUZZER_OFF);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(LED_HIJAU, LOW);
  pinMode(LED_HIJAU, OUTPUT);
  digitalWrite(LED_MERAH, LOW);
  pinMode(LED_MERAH, OUTPUT);

  Wire.begin(SDA_OLED, SCL_OLED);
  Wire.setClock(100000);
  delay(300);
  for (uint8_t addr = 0x3C; addr <= 0x3D; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.printf("I2C menjawab pada 0x%02X; mencoba driver SH1106G.\n", addr);
      oledSiap = oled.begin(addr, true);
      if (oledSiap) {
        oled.setTextWrap(false);
        break;
      }
    }
  }
  if (!oledSiap) Serial.println("OLED tidak siap; Serial dan kendali tetap berjalan.");

  if (JSN_AKTIF) {
    WiFi.mode(WIFI_AP_STA);
    wifiSiap = WiFi.softAP(WIFI_SSID, WIFI_PASSWORD, WIFI_AP_CH);
    if (wifiSiap) {
      Serial.printf("Hotspot Gateway: %s (Ch %u) | IP: ", WIFI_SSID, WiFi.channel());
      Serial.println(WiFi.softAPIP());
    } else {
      Serial.println("Hotspot gagal dibuat; mencoba ESP-NOW tetap berjalan.");
    }
    if (routerSsid[0]) {
      WiFi.setAutoReconnect(true);
      WiFi.begin(routerSsid, routerPass);
      Serial.printf("[WIFI-STA] Menghubungkan ke router tersimpan: %s\n", routerSsid);
    }
    if (wifiSiap || routerSsid[0]) mulaiWeb();
  } else {
    WiFi.mode(WIFI_STA);
  }

  if (esp_now_init() != ESP_OK) {
    Serial.println("[ESP-NOW] GAGAL inisialisasi!");
  } else {
    esp_now_register_send_cb(onEspNowSent);
    esp_now_register_recv_cb(onEspNowRecv);
    Serial.println("[ESP-NOW] Gateway siap menerima Auto-Pairing dari PCB Sensor...");
  }

  telegramInit(tgCfg);
  menu();
}

void prosesPerintahTelegram(uint32_t now) {
  TelegramRemoteCmd cmd = telegramPollIncomingCmd();
  if (cmd == TG_CMD_NONE) return;
  bool sendStatusReply = false;
  switch (cmd) {
    case TG_CMD_STATUS:
      sendStatusReply = true;
      break;
    case TG_CMD_MUTE:
      buzzerMute = true;
      Serial.println("[TG-CMD] Buzzer MUTE via Telegram");
      sendStatusReply = true;
      break;
    case TG_CMD_UNMUTE:
      buzzerMute = false;
      Serial.println("[TG-CMD] Buzzer UNMUTE via Telegram");
      sendStatusReply = true;
      break;
    case TG_CMD_MODE_A:
      eksekusiPerintah('A', now, true);
      kendali(now);
      sendStatusReply = true;
      break;
    case TG_CMD_PROFILE:
      eksekusiPerintah('P', now, true);
      kendali(now);
      sendStatusReply = true;
      break;
    case TG_CMD_HELP:
      telegramSendRawHelp();
      return;
    default:
      if (cmd >= TG_CMD_SIM_0 && cmd <= TG_CMD_SIM_8) {
        char sc = (char)('0' + (cmd - TG_CMD_SIM_0));
        eksekusiPerintah(sc, now, true);
        kendali(now);
        sendStatusReply = true;
      }
      break;
  }
  if (sendStatusReply) {
    telegramEnqueue(buatItemTelegram(now, false, true));
  }
}

void loop() {
  uint32_t now = millis();
  static uint32_t tSuplai = 0;
  if (now - tSuplai >= 1000) {
    tSuplai = now;
    bacaTeganganSuplai();
  }
  prosesEspNow(now);
  perintah(now);
  prosesPerintahTelegram(now);
  kendali(now);
  evaluasiNotifTelegram(now);
  layar(now);
  laporan(now);
  jaringan(now);
  if (webSiap) web.handleClient();
}
