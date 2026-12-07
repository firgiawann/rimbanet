/*
 * TKD_JSN_Sensor.ino
 * Firmware Node Sensor (PCB 2) — TKD + JSN Kelompok 2
 * Board   : ESP32 DevKit V1 (30-Pin) — pilih "ESP32 Dev Module" di Arduino IDE
 * Serial  : 115200 baud
 *
 * Pemetaan Pin PCB Sensor (sesuai PERKABELAN_GATEWAY_SENSOR.md):
 *   Sisi Kiri (Analog — 100% ADC1, aman saat Wi-Fi / ESP-NOW aktif):
 *     - Sensor Api 5-Ch A1 : VP  (GPIO36)
 *     - Sensor Api 5-Ch A2 : VN  (GPIO39)
 *     - MQ-2 AO (Divider)  : D34 (GPIO34)  [AO -> 10k -> D34 -> 15k -> GND]
 *     - Sensor Api 5-Ch A3 : D35 (GPIO35)
 *     - Sensor Api 5-Ch A4 : D32 (GPIO32)
 *     - Sensor Api 5-Ch A5 : D33 (GPIO33)
 *     - MQ-2 VCC           : VIN (5V USB)
 *
 *   Sisi Kanan (Digital & Suplai 3.3V):
 *     - Sensor Api 5-Ch D1 : D23 (GPIO23)
 *     - Sensor Api 5-Ch D2 : D22 (GPIO22)
 *     - Sensor Api 5-Ch D3 : D21 (GPIO21)
 *     - Sensor Api 5-Ch D4 : D19 (GPIO19)
 *     - Sensor Api 5-Ch D5 : D18 (GPIO18)
 *     - DHT22 OUT          : D4  (GPIO4)   [+ pull-up 4.7k-10k ke 3V3 jika belum ada]
 *     - Api 5-Ch & DHT VCC : 3V3 (WAJIB 3.3V!)
 */

#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_idf_version.h>
#include <esp_arduino_version.h>
#include <Preferences.h>
#include <DHT.h>
#include <ctype.h>
#include <math.h>
#include <string.h>
#include "FlameLogic.h"
#include "EspNowProtocol.h"

// ===================== KONFIGURASI PERANGKAT & PAIRING =====================
const uint8_t NODE_NUMERIC_ID = 1;
const bool USE_MANUAL_GATEWAY_MAC = false;
const uint8_t MANUAL_GATEWAY_MAC[6] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
const uint8_t BROADCAST_MAC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

// Pin sesuai perkabelan PCB Sensor
const uint8_t PIN_DHT = 4;
const uint8_t PIN_MQ  = 34;
const uint8_t PIN_FLAME_A[5] = {36, 39, 35, 32, 33}; // A1..A5 (ADC1)
const uint8_t PIN_FLAME_D[5] = {23, 22, 21, 19, 18}; // D1..D5

// Parameter waktu & offset kalibrasi referensi (isi offset jika sudah dibandingkan)
const uint32_t API_PULSA_MIN_US = 500;
const uint32_t API_TAHAN_MS     = 2000;
const uint32_t JEDA_MQ_MS       = 60000;
const uint32_t ESPNOW_HEARTBEAT_MS = 1000;
const uint32_t ESPNOW_FAST_MS      = 200;
const float OFFSET_SUHU = 0.0f;
const float OFFSET_RH   = 0.0f;

// ===================== OBJEK & STATE SENSOR =====================
DHT dht(PIN_DHT, DHT22);
Preferences konfigurasi;

// Default modul 5-channel pengguna: tenang = LOW (0), ada api = HIGH (1)
int levelApiAktif = HIGH;
FlameHold flameHold[5];

portMUX_TYPE apiMux = portMUX_INITIALIZER_UNLOCKED;
volatile uint32_t apiEdges[5] = {0};
volatile uint32_t apiLowPulses[5] = {0};
volatile uint32_t apiHighPulses[5] = {0};
volatile uint32_t apiEdgeUs[5] = {0};
volatile int apiLevelIsr[5] = {LOW, LOW, LOW, LOW, LOW};

uint32_t apiLowSeen[5] = {0};
uint32_t apiHighSeen[5] = {0};
uint32_t apiEdgesTotal = 0;

uint16_t flameA[5] = {0, 0, 0, 0, 0};
uint8_t flameRawMask = 0;
uint8_t flameActiveMask = 0;
uint8_t flamePrevActiveMask = 0;
uint8_t flamePrevRawMask = 0;
uint8_t flameDomZone = 0;

float suhuMentah = NAN, rhMentah = NAN;
float suhuAsli = NAN, rhAsli = NAN;
bool dhtAda = false, dhtValid = false;

uint16_t mqRaw = 0, mqMv = 0;
float mqFilter = 0.0f;
bool mqAda = false, mqSiap = false;
bool mqPrevSiap = false;

// Kalibrasi baseline MQ-2 (K)
bool baselineAktif = false, baselineSelesai = false;
uint32_t mulaiBaseline = 0, jumlahBaseline = 0;
uint64_t totalBaseline = 0;
uint16_t minBaseline = 4095, maxBaseline = 0, avgBaseline = 0;

// Kalibrasi polaritas sensor api 5-ch (B / C / W)
bool apiUji = false, apiPasanganValid = false;
char apiUjiJenis = 'B';
int apiTanpaPemicu = -1;
uint32_t apiUjiMulai = 0, apiUjiSample = 0;
uint32_t apiUjiLow = 0, apiUjiHigh = 0, apiUjiMixed = 0;
uint32_t apiUjiLowPulsesAwal = 0, apiUjiHighPulsesAwal = 0;

// ===================== STATE ESP-NOW =====================
uint32_t bootId = 0;
uint32_t seqTelemetry = 0;
uint32_t mulai = 0, tAnalog = 0, tDHT = 0, tLog = 0;

bool paired = false;
uint8_t gatewayMac[6] = {0};
uint8_t currentChannel = ESPNOW_DEFAULT_CHANNEL;
uint8_t ch1Attempts = 0;
uint8_t scanIdx = 0;
uint32_t tPairSend = 0;
uint32_t tKirim = 0;
bool perluKirimCepat = false;

portMUX_TYPE txMux = portMUX_INITIALIZER_UNLOCKED;
volatile uint32_t txOkCount = 0;
volatile uint32_t txFailCount = 0;
volatile uint8_t consecutiveFail = 0;

portMUX_TYPE rxMux = portMUX_INITIALIZER_UNLOCKED;
volatile bool hasPendingAck = false;
PairPacket pendingAck = {};
volatile bool hasPendingCmd = false;
GatewayCommandPacket pendingCmd = {};
volatile bool hasPendingPing = false;
PingPongPacket pendingPing = {};
uint32_t lastCmdSeq = 0;

// ===================== ISR 5-CHANNEL FLAME =====================
void ARDUINO_ISR_ATTR handleFlameIsr(uint8_t ch) {
  uint32_t us = micros();
  int level = digitalRead(PIN_FLAME_D[ch]);
  portENTER_CRITICAL_ISR(&apiMux);
  if (level != apiLevelIsr[ch]) {
    uint32_t width = us - apiEdgeUs[ch];
    if (width >= API_PULSA_MIN_US) {
      if (apiLevelIsr[ch] == LOW) apiLowPulses[ch]++;
      else apiHighPulses[ch]++;
    }
    apiLevelIsr[ch] = level;
    apiEdgeUs[ch] = us;
    apiEdges[ch]++;
  }
  portEXIT_CRITICAL_ISR(&apiMux);
}

void ARDUINO_ISR_ATTR isrFlame0() { handleFlameIsr(0); }
void ARDUINO_ISR_ATTR isrFlame1() { handleFlameIsr(1); }
void ARDUINO_ISR_ATTR isrFlame2() { handleFlameIsr(2); }
void ARDUINO_ISR_ATTR isrFlame3() { handleFlameIsr(3); }
void ARDUINO_ISR_ATTR isrFlame4() { handleFlameIsr(4); }
typedef void (*FlameIsrFn)(void);
const FlameIsrFn FLAME_ISRS[5] = {isrFlame0, isrFlame1, isrFlame2, isrFlame3, isrFlame4};

// ===================== CALLBACK ESP-NOW (MULTI-VERSI CORE) =====================
bool isBroadcastMac(const uint8_t* mac) {
  for (int i = 0; i < 6; i++) {
    if (mac[i] != 0xFF) return false;
  }
  return true;
}

#if defined(ESP_IDF_VERSION) && ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 5, 0)
void onEspNowSent(const wifi_tx_info_t* txInfo, esp_now_send_status_t status) {
  if (txInfo && txInfo->des_addr && isBroadcastMac(txInfo->des_addr)) return;
#else
void onEspNowSent(const uint8_t* macAddr, esp_now_send_status_t status) {
  if (macAddr && isBroadcastMac(macAddr)) return;
#endif
  portENTER_CRITICAL_ISR(&txMux);
  if (paired) {
    if (status == ESP_NOW_SEND_SUCCESS) {
      txOkCount++;
      consecutiveFail = 0;
    } else {
      txFailCount++;
      if (consecutiveFail < 250) consecutiveFail++;
    }
  }
  portEXIT_CRITICAL_ISR(&txMux);
}

#if defined(ESP_ARDUINO_VERSION) && ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
void onEspNowRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  if (!info || !data || len < 6) return;
#else
void onEspNowRecv(const uint8_t* macAddr, const uint8_t* data, int len) {
  if (!macAddr || !data || len < 6) return;
#endif
  uint8_t pktType = data[3];
  if (pktType == PKT_PAIR_ACK) {
    PairPacket pkt;
    if (verifyPacket(data, (size_t)len, PKT_PAIR_ACK, pkt)) {
      portENTER_CRITICAL_ISR(&rxMux);
      memcpy((void*)&pendingAck, &pkt, sizeof(pkt));
      hasPendingAck = true;
      portEXIT_CRITICAL_ISR(&rxMux);
    }
  } else if (pktType == PKT_COMMAND) {
    GatewayCommandPacket cmd;
    if (verifyPacket(data, (size_t)len, PKT_COMMAND, cmd)) {
      portENTER_CRITICAL_ISR(&rxMux);
      memcpy((void*)&pendingCmd, &cmd, sizeof(cmd));
      hasPendingCmd = true;
      portEXIT_CRITICAL_ISR(&rxMux);
    }
  } else if (pktType == PKT_PING) {
    PingPongPacket ping;
    if (verifyPacket(data, (size_t)len, PKT_PING, ping)) {
      portENTER_CRITICAL_ISR(&rxMux);
      memcpy((void*)&pendingPing, &ping, sizeof(ping));
      hasPendingPing = true;
      portEXIT_CRITICAL_ISR(&rxMux);
    }
  }
}

// ===================== MANAJEMEN RADIO & PEER ESP-NOW =====================
void setWifiChannel(uint8_t ch) {
  if (ch < 1 || ch > 13) ch = ESPNOW_DEFAULT_CHANNEL;
  currentChannel = ch;
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(false);
}

bool ensurePeer(const uint8_t* mac, uint8_t ch) {
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, mac, 6);
  peer.channel = ch; // 0 = ikuti channel radio saat ini
  peer.ifidx = WIFI_IF_STA;
  peer.encrypt = false;
  if (esp_now_is_peer_exist(mac)) {
    return esp_now_mod_peer(&peer) == ESP_OK;
  }
  return esp_now_add_peer(&peer) == ESP_OK;
}

void mulaiUlangPairing(const char* alasan) {
  if (USE_MANUAL_GATEWAY_MAC) return;
  if (paired) {
    esp_now_del_peer(gatewayMac);
  }
  paired = false;
  ch1Attempts = 0;
  scanIdx = 0;
  portENTER_CRITICAL(&txMux);
  consecutiveFail = 0;
  portEXIT_CRITICAL(&txMux);
  Serial.printf("[ESP-NOW] Mode Auto-Pairing (%s)...\n", alasan);
}

void selesaikanPairing(const PairPacket& ack) {
  setWifiChannel(ack.wifi_channel);
  if (memcmp(gatewayMac, ack.mac, 6) != 0) {
    if (paired) esp_now_del_peer(gatewayMac);
    memcpy(gatewayMac, ack.mac, 6);
  }
  if (ensurePeer(gatewayMac, 0)) {
    paired = true;
    portENTER_CRITICAL(&txMux);
    consecutiveFail = 0;
    portEXIT_CRITICAL(&txMux);
    perluKirimCepat = true;
    Serial.printf("[ESP-NOW] TERHUBUNG ke Gateway %02X:%02X:%02X:%02X:%02X:%02X pada Channel %u!\n",
                  gatewayMac[0], gatewayMac[1], gatewayMac[2],
                  gatewayMac[3], gatewayMac[4], gatewayMac[5], currentChannel);
  }
}

void prosesPairingDanRx(uint32_t now) {
  // 1. Cek ACK Pairing
  if (hasPendingAck) {
    PairPacket ack;
    portENTER_CRITICAL(&rxMux);
    memcpy(&ack, (const void*)&pendingAck, sizeof(ack));
    hasPendingAck = false;
    portEXIT_CRITICAL(&rxMux);
    selesaikanPairing(ack);
  }

  // 2. Cek Ping RTT -> langsung balas Pong Unicast
  if (hasPendingPing) {
    PingPongPacket ping;
    portENTER_CRITICAL(&rxMux);
    memcpy(&ping, (const void*)&pendingPing, sizeof(ping));
    hasPendingPing = false;
    portEXIT_CRITICAL(&rxMux);
    if (paired) {
      PingPongPacket pong = {};
      pong.ping_seq = ping.ping_seq;
      pong.origin_us = ping.origin_us;
      sealPacket(pong, PKT_PONG, NODE_NUMERIC_ID);
      esp_now_send(gatewayMac, reinterpret_cast<const uint8_t*>(&pong), sizeof(pong));
    }
  }

  // 3. Cek putus link Unicast (gagal ACK >= 6 kali)
  uint8_t failNow = 0;
  portENTER_CRITICAL(&txMux);
  failNow = consecutiveFail;
  portEXIT_CRITICAL(&txMux);
  if (paired && failNow >= 6) {
    if (USE_MANUAL_GATEWAY_MAC) {
      // Coba cari channel Gateway jika Gateway berpindah channel router
      uint8_t nextCh = (currentChannel % 13) + 1;
      setWifiChannel(nextCh);
      portENTER_CRITICAL(&txMux);
      consecutiveFail = 0;
      portEXIT_CRITICAL(&txMux);
    } else {
      mulaiUlangPairing("ACK gagal berturut-turut");
    }
  }

  // 4. Kirim PKT_PAIR_REQ berkala jika belum paired
  if (!paired && !USE_MANUAL_GATEWAY_MAC && now - tPairSend >= 200) {
    tPairSend = now;
    uint8_t targetCh = ESPNOW_DEFAULT_CHANNEL;
    if (ch1Attempts < 3) {
      targetCh = ESPNOW_DEFAULT_CHANNEL;
      ch1Attempts++;
    } else {
      targetCh = (scanIdx % 13) + 1;
      scanIdx++;
    }
    setWifiChannel(targetCh);
    ensurePeer(BROADCAST_MAC, 0);

    PairPacket req = {};
    req.wifi_channel = targetCh;
    req.active_flame_level = (uint8_t)(levelApiAktif == HIGH ? 1 : 0);
    WiFi.macAddress(req.mac);
    sealPacket(req, PKT_PAIR_REQ, NODE_NUMERIC_ID);
    esp_now_send(BROADCAST_MAC, reinterpret_cast<const uint8_t*>(&req), sizeof(req));
  }
}

// ===================== PEMBACAAN SENSOR & KALIBRASI =====================
uint16_t bacaAdcRata4(uint8_t pin) {
  uint32_t sum = 0;
  for (int i = 0; i < 4; i++) {
    sum += analogRead(pin);
  }
  return (uint16_t)(sum / 4);
}

void bacaApi(uint32_t now) {
  uint32_t low[5], high[5], edges[5];
  int rawLevel[5];

  for (int i = 0; i < 5; i++) rawLevel[i] = digitalRead(PIN_FLAME_D[i]);
  portENTER_CRITICAL(&apiMux);
  for (int i = 0; i < 5; i++) {
    low[i] = apiLowPulses[i];
    high[i] = apiHighPulses[i];
    edges[i] = apiEdges[i];
  }
  portEXIT_CRITICAL(&apiMux);

  uint8_t rMask = 0, aMask = 0;
  uint32_t totalE = 0, totalLowPulses = 0, totalHighPulses = 0;
  bool anyLow = false, anyHigh = false;

  for (int i = 0; i < 5; i++) {
    bool pulse = (levelApiAktif == LOW) ? (low[i] != apiLowSeen[i]) : (high[i] != apiHighSeen[i]);
    apiLowSeen[i] = low[i];
    apiHighSeen[i] = high[i];

    bool levelMatch = (rawLevel[i] == levelApiAktif);
    if (levelMatch) rMask |= (1u << i);
    if (flameHold[i].update(now, levelMatch, pulse, API_TAHAN_MS)) {
      aMask |= (1u << i);
    }

    if (rawLevel[i] == LOW) anyLow = true;
    else anyHigh = true;

    totalE += edges[i];
    totalLowPulses += low[i];
    totalHighPulses += high[i];
  }

  flameRawMask = rMask;
  flameActiveMask = aMask;
  apiEdgesTotal = totalE;
  flameDomZone = dominantFlameZone(flameActiveMask, flameA, levelApiAktif);

  if (flameActiveMask != flamePrevActiveMask || flameRawMask != flamePrevRawMask) {
    flamePrevActiveMask = flameActiveMask;
    flamePrevRawMask = flameRawMask;
    perluKirimCepat = true;
  }

  // Evaluasi uji B / C 5 detik jika sedang aktif
  if (!apiUji || now - apiUjiSample < 10) return;
  apiUjiSample = now;
  if (apiUjiJenis == 'B') {
    if (!anyHigh) apiUjiLow++;
    else if (!anyLow) apiUjiHigh++;
    else apiUjiMixed++;
  } else {
    if (apiTanpaPemicu == 0) {
      if (anyHigh) apiUjiHigh++; else apiUjiLow++;
    } else {
      if (anyLow) apiUjiLow++; else apiUjiHigh++;
    }
  }

  if (now - apiUjiMulai < 5000) return;
  apiUji = false;
  uint32_t dLowPulses = totalLowPulses - apiUjiLowPulsesAwal;
  uint32_t dHighPulses = totalHighPulses - apiUjiHighPulsesAwal;

  if (apiUjiJenis == 'B') {
    int dominant = (apiUjiMixed > 20) ? -1 : dominantFlameLevel(apiUjiLow, apiUjiHigh);
    uint32_t pulsaGangguan = (dominant == 0) ? dHighPulses :
                             (dominant == 1) ? dLowPulses : (dLowPulses + dHighPulses);
    if (dominant >= 0 && pulsaGangguan == 0) {
      apiTanpaPemicu = dominant;
      Serial.printf("[CAL-B] Baseline 5-Ch stabil pada level %s. Siapkan pemicu lalu kirim 'C'.\n",
                    dominant == LOW ? "LOW" : "HIGH");
    } else {
      apiTanpaPemicu = -1;
      Serial.println("[CAL-B] GAGAL/tidak stabil; pastikan semua channel tenang & atur potensiometer.");
    }
  } else {
    int hasilC = triggeredFlameLevel(apiTanpaPemicu, apiUjiLow, apiUjiHigh, dLowPulses, dHighPulses);
    if (hasilC >= 0) {
      levelApiAktif = hasilC;
      for (int i = 0; i < 5; i++) flameHold[i].reset();
      apiPasanganValid = true;
      Serial.printf("[CAL-C] Respons 5-Ch terbukti! Polaritas aktif=%s. Kirim 'W' untuk simpan ke flash.\n",
                    levelApiAktif == LOW ? "LOW" : "HIGH");
    } else {
      apiPasanganValid = false;
      Serial.println("[CAL-C] GAGAL: belum ada channel yang merespons pemicu.");
    }
  }
  perluKirimCepat = true;
}

void bacaSensorPeriodik(uint32_t now) {
  if (now - tAnalog >= 100) {
    tAnalog = now;
    uint16_t oldMq = (uint16_t)lroundf(mqFilter);
    mqRaw = bacaAdcRata4(PIN_MQ);
    mqMv  = (uint16_t)analogReadMilliVolts(PIN_MQ);
    mqFilter = mqAda ? (0.75f * mqFilter + 0.25f * mqRaw) : (float)mqRaw;
    mqAda = true;

    for (int i = 0; i < 5; i++) {
      flameA[i] = bacaAdcRata4(PIN_FLAME_A[i]);
    }
    flameDomZone = dominantFlameZone(flameActiveMask, flameA, levelApiAktif);

    uint16_t newMq = (uint16_t)lroundf(mqFilter);
    if ((oldMq < 1200 && newMq >= 1200) || (oldMq < 1800 && newMq >= 1800) ||
        (oldMq >= 1000 && newMq < 1000)) {
      perluKirimCepat = true;
    }

    if (baselineAktif) {
      totalBaseline += mqRaw;
      jumlahBaseline++;
      if (mqRaw < minBaseline) minBaseline = mqRaw;
      if (mqRaw > maxBaseline) maxBaseline = mqRaw;
    }
  }

  mqSiap = mqAda && (now - mulai >= JEDA_MQ_MS);
  if (mqSiap && !mqPrevSiap) {
    mqPrevSiap = true;
    perluKirimCepat = true;
  }

  if (now - tDHT >= 2500) {
    tDHT = now;
    suhuMentah = dht.readTemperature();
    rhMentah = dht.readHumidity();
    suhuAsli = suhuMentah + OFFSET_SUHU;
    rhAsli = rhMentah + OFFSET_RH;
    dhtAda = true;
    dhtValid = isfinite(suhuAsli) && isfinite(rhAsli) && rhAsli >= 0.0f && rhAsli <= 100.0f;
  }

  if (baselineAktif && now - mulaiBaseline >= 30000) {
    baselineAktif = false;
    baselineSelesai = (jumlahBaseline > 0);
    avgBaseline = baselineSelesai ? (uint16_t)(totalBaseline / jumlahBaseline) : 0;
    if (baselineSelesai) {
      Serial.printf("\n[BASELINE MQ] n=%lu min=%u max=%u avg=%u ADC\n",
                    (unsigned long)jumlahBaseline, minBaseline, maxBaseline, avgBaseline);
    } else {
      Serial.println("[BASELINE MQ] GAGAL: belum ada sampel.");
    }
    perluKirimCepat = true;
  }
}

// ===================== EKSEKUSI PERINTAH (SERIAL & GATEWAY) =====================
void terapkanPerintah(char c, uint32_t now, const char* sumber) {
  c = (char)toupper((unsigned char)c);
  if (c == 'A') {
    apiUji = false;
    baselineAktif = false;
    Serial.printf("[%s] Perintah A: reset kalibrasi aktif.\n", sumber);
    perluKirimCepat = true;
  } else if (c == 'L' || c == 'H') {
    apiUji = false;
    apiPasanganValid = false;
    for (int i = 0; i < 5; i++) flameHold[i].reset();
    levelApiAktif = (c == 'L') ? LOW : HIGH;
    Serial.printf("[%s] Polaritas api sementara = %s\n", sumber, levelApiAktif == LOW ? "LOW" : "HIGH");
    perluKirimCepat = true;
  } else if (c == 'B' || c == 'C') {
    if (apiUji) {
      Serial.printf("[%s] Uji B/C masih berjalan.\n", sumber);
      return;
    }
    if (c == 'C' && apiTanpaPemicu < 0) {
      Serial.printf("[%s] Jalankan B tanpa pemicu yang stabil dahulu.\n", sumber);
      return;
    }
    apiPasanganValid = false;
    if (c == 'B') apiTanpaPemicu = -1;
    apiUji = true;
    apiUjiJenis = c;
    apiUjiMulai = now;
    apiUjiSample = now;
    apiUjiLow = apiUjiHigh = apiUjiMixed = 0;
    uint32_t sumL = 0, sumH = 0;
    for (int i = 0; i < 5; i++) { sumL += apiLowSeen[i]; sumH += apiHighSeen[i]; }
    apiUjiLowPulsesAwal = sumL;
    apiUjiHighPulsesAwal = sumH;
    Serial.printf("[%s] Mulai rekam 5 detik %s...\n", sumber, c == 'B' ? "TANPA pemicu" : "DENGAN pemicu");
    perluKirimCepat = true;
  } else if (c == 'W') {
    if (!apiPasanganValid || apiUji) {
      Serial.printf("[%s] Selesaikan B dan C yang valid sebelum W.\n", sumber);
      return;
    }
    konfigurasi.begin("tkd-sensor", false);
    bool ok = konfigurasi.putUChar("flame5-lvl", (uint8_t)levelApiAktif) == 1;
    konfigurasi.end();
    Serial.printf("[%s] Simpan polaritas (%s) ke flash: %s\n",
                  sumber, levelApiAktif == LOW ? "LOW" : "HIGH", ok ? "BERHASIL" : "GAGAL");
    perluKirimCepat = true;
  } else if (c == 'K') {
    if (!mqSiap) {
      Serial.printf("[%s] Tunggu jeda awal MQ 60 detik selesai.\n", sumber);
      return;
    }
    baselineAktif = true;
    baselineSelesai = false;
    mulaiBaseline = now;
    totalBaseline = 0;
    jumlahBaseline = 0;
    minBaseline = 4095;
    maxBaseline = 0;
    avgBaseline = 0;
    Serial.printf("[%s] Rekam baseline MQ-2 selama 30 detik dimulai...\n", sumber);
    perluKirimCepat = true;
  } else if (c == 'P') {
    mulaiUlangPairing("Permintaan manual P");
  }
}

void prosesPerintahMasuk(uint32_t now) {
  if (hasPendingCmd) {
    GatewayCommandPacket cmd;
    portENTER_CRITICAL(&rxMux);
    memcpy(&cmd, (const void*)&pendingCmd, sizeof(cmd));
    hasPendingCmd = false;
    portEXIT_CRITICAL(&rxMux);
    if (cmd.cmd_seq != lastCmdSeq) {
      lastCmdSeq = cmd.cmd_seq;
      terapkanPerintah((char)cmd.cmd_code, now, "ESP-NOW GW");
    }
  }

  while (Serial.available()) {
    char c = (char)toupper((unsigned char)Serial.read());
    if (c == '\r' || c == '\n' || c == ' ' || c == '\t') continue;
    if (c == '?') {
      Serial.println("\n=== MENU SERIAL NODE SENSOR ===");
      Serial.println("L/H = Ubah polaritas sementara LOW/HIGH | B/C/W = Uji & simpan polaritas");
      Serial.println("K   = Rekam baseline MQ 30 detik | A = Batal kalibrasi | P = Pairing ulang ESP-NOW");
      continue;
    }
    terapkanPerintah(c, now, "SERIAL");
  }
}

// ===================== KIRIM TELEMETRI ESP-NOW =====================
void kirimTelemetri(uint32_t now) {
  if (!paired) return;
  uint32_t interval = perluKirimCepat ? ESPNOW_FAST_MS : ESPNOW_HEARTBEAT_MS;
  if (now - tKirim < interval) return;
  tKirim = now;
  perluKirimCepat = false;

  SensorTelemetryPacket pkt = {};
  pkt.boot_id = bootId;
  pkt.seq = ++seqTelemetry;
  pkt.uptime_ms = now;
  pkt.temp_x10 = (dhtValid && isfinite(suhuAsli)) ? (int16_t)lroundf(suhuAsli * 10.0f) : TEMP_RH_INVALID;
  pkt.rh_x10   = (dhtValid && isfinite(rhAsli)) ? (int16_t)lroundf(rhAsli * 10.0f) : TEMP_RH_INVALID;
  pkt.mq_raw = mqRaw;
  pkt.mq_filter = mqAda ? (uint16_t)lroundf(mqFilter) : 0;
  pkt.mq_mv = mqMv;
  pkt.mq_warmup_rem_ms = (now - mulai < JEDA_MQ_MS) ? (JEDA_MQ_MS - (now - mulai)) : 0;
  pkt.flame_raw_mask = flameRawMask;
  pkt.flame_active_mask = flameActiveMask;
  pkt.flame_dom_zone = flameDomZone;
  for (int i = 0; i < 5; i++) pkt.flame_a[i] = flameA[i];
  pkt.flame_edges_total = apiEdgesTotal;

  portENTER_CRITICAL(&txMux);
  pkt.tx_ok_count = txOkCount;
  pkt.tx_fail_count = txFailCount;
  portEXIT_CRITICAL(&txMux);

  pkt.baseline_mq_min = baselineSelesai ? minBaseline : 0;
  pkt.baseline_mq_max = baselineSelesai ? maxBaseline : 0;
  pkt.baseline_mq_avg = baselineSelesai ? avgBaseline : 0;

  if (baselineAktif) {
    uint32_t rem = (now - mulaiBaseline < 30000) ? (30000 - (now - mulaiBaseline)) : 0;
    pkt.cal_countdown_s = (uint8_t)((rem + 999) / 1000);
  } else if (apiUji) {
    uint32_t rem = (now - apiUjiMulai < 5000) ? (5000 - (now - apiUjiMulai)) : 0;
    pkt.cal_countdown_s = (uint8_t)((rem + 999) / 1000);
  } else {
    pkt.cal_countdown_s = 0;
  }

  uint8_t flags = 0;
  if (dhtValid) flags |= SFLAG_DHT_OK;
  if (mqSiap) flags |= SFLAG_MQ_READY;
  if (levelApiAktif == HIGH) flags |= SFLAG_FLAME_ACT_HIGH;
  if (flameActiveMask != 0) flags |= SFLAG_FLAME_DETECTED;
  if (baselineAktif) flags |= SFLAG_MQ_BASE_RUN;
  if (baselineSelesai) flags |= SFLAG_MQ_BASE_DONE;
  if (apiUji) flags |= SFLAG_FLAME_CAL_RUN;
  if (apiPasanganValid) flags |= SFLAG_FLAME_CAL_OK;
  pkt.sensor_flags = flags;

  sealPacket(pkt, PKT_TELEMETRY, NODE_NUMERIC_ID);
  esp_now_send(gatewayMac, reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt));
}

void cetakLogSensor(uint32_t now) {
  if (now - tLog < 2000) return;
  tLog = now;
  uint32_t ok, fail;
  portENTER_CRITICAL(&txMux);
  ok = txOkCount; fail = txFailCount;
  portEXIT_CRITICAL(&txMux);

  const char* mqDiag = (mqRaw >= 4090 || mqMv >= 3100) ? "CEK_15k_GND" : "OK";
  Serial.printf("[SENSOR] Link=%s(Ch%u) seq=%lu ack=%lu/%lu | T=%.1fC RH=%.1f%% | MQ=%u(raw=%u,%umV:%s) | D=[%d%d%d%d%d] Zona=%s\n",
                paired ? "TERHUBUNG" : "PAIRING...", currentChannel,
                (unsigned long)seqTelemetry, (unsigned long)ok, (unsigned long)fail,
                suhuAsli, rhAsli, (unsigned)lroundf(mqFilter), mqRaw, mqMv, mqDiag,
                (flameActiveMask & 1) ? 1 : 0, (flameActiveMask & 2) ? 1 : 0,
                (flameActiveMask & 4) ? 1 : 0, (flameActiveMask & 8) ? 1 : 0,
                (flameActiveMask & 16) ? 1 : 0, flameZoneShort(flameDomZone));
}

// ===================== SETUP & LOOP =====================
void setup() {
  Serial.begin(115200);
  delay(300);
  bootId = esp_random();

  konfigurasi.begin("tkd-sensor", true);
  uint8_t tersimpan = konfigurasi.getUChar("flame5-lvl", HIGH);
  konfigurasi.end();
  levelApiAktif = (tersimpan == LOW) ? LOW : HIGH;

  analogReadResolution(12);
  pinMode(PIN_MQ, INPUT);
  analogSetPinAttenuation(PIN_MQ, ADC_11db);
  for (int i = 0; i < 5; i++) {
    pinMode(PIN_FLAME_A[i], INPUT);
    analogSetPinAttenuation(PIN_FLAME_A[i], ADC_11db);
    pinMode(PIN_FLAME_D[i], INPUT);
    apiLevelIsr[i] = digitalRead(PIN_FLAME_D[i]);
    apiEdgeUs[i] = micros();
    attachInterrupt(digitalPinToInterrupt(PIN_FLAME_D[i]), FLAME_ISRS[i], CHANGE);
  }

  dht.begin();
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false, true);
  setWifiChannel(ESPNOW_DEFAULT_CHANNEL);

  Serial.println("\n=== TKD + JSN NODE SENSOR (ESP-NOW) ===");
  Serial.printf("MAC Sensor STA: %s | Polaritas Api: %s\n",
                WiFi.macAddress().c_str(), levelApiAktif == HIGH ? "HIGH" : "LOW");

  if (esp_now_init() != ESP_OK) {
    Serial.println("[ESP-NOW] GAGAL inisialisasi!");
  } else {
    esp_now_register_send_cb(onEspNowSent);
    esp_now_register_recv_cb(onEspNowRecv);
    if (USE_MANUAL_GATEWAY_MAC) {
      memcpy(gatewayMac, MANUAL_GATEWAY_MAC, 6);
      paired = ensurePeer(gatewayMac, 0);
      Serial.println(paired ? "[ESP-NOW] Peer MAC manual terdaftar." : "[ESP-NOW] Gagal daftar MAC manual.");
    } else {
      ensurePeer(BROADCAST_MAC, 0);
      Serial.println("[ESP-NOW] Auto-Pairing aktif (mencari Gateway)...");
    }
  }

  mulai = millis();
  tDHT = mulai;
  tAnalog = mulai;
}

void loop() {
  uint32_t now = millis();
  prosesPairingDanRx(now);
  bacaApi(now);
  bacaSensorPeriodik(now);
  now = millis();
  bacaApi(now);
  prosesPerintahMasuk(now);
  kirimTelemetri(now);
  cetakLogSensor(now);
}
