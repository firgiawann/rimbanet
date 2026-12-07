#include "../TKD_JSN_Sensor/EspNowProtocol.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

static std::string readAllBytes(const char* path) {
  std::ifstream in(path, std::ios::binary);
  assert(in.good());
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

int main() {
  // 1. Batas payload ESP-NOW <= 250 byte dan ukuran packed deterministik
  assert(sizeof(PairPacket) == 16);
  assert(sizeof(PingPongPacket) == 16);
  assert(sizeof(GatewayCommandPacket) == 14);
  assert(sizeof(SensorTelemetryPacket) == 67);
  assert(sizeof(SensorTelemetryPacket) <= 250);

  // 2. Uji seal & verify PairPacket + penolakan bit rusak / tipe salah / grup salah
  PairPacket pairReq = {};
  pairReq.wifi_channel = 1;
  pairReq.active_flame_level = 1;
  uint8_t mac[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x01};
  std::memcpy(pairReq.mac, mac, 6);
  sealPacket(pairReq, PKT_PAIR_REQ, 1);

  PairPacket pairOut = {};
  assert(verifyPacket(reinterpret_cast<const uint8_t*>(&pairReq), sizeof(pairReq), PKT_PAIR_REQ, pairOut));
  assert(pairOut.wifi_channel == 1);
  assert(std::memcmp(pairOut.mac, mac, 6) == 0);
  assert(!verifyPacket(reinterpret_cast<const uint8_t*>(&pairReq), sizeof(pairReq) - 1, PKT_PAIR_REQ, pairOut));
  assert(!verifyPacket(reinterpret_cast<const uint8_t*>(&pairReq), sizeof(pairReq), PKT_PAIR_ACK, pairOut));

  // Ubah 1 bit pada payload -> CRC wajib menolak
  uint8_t rawPair[sizeof(PairPacket)];
  std::memcpy(rawPair, &pairReq, sizeof(PairPacket));
  rawPair[7] ^= 0x01;
  assert(!verifyPacket(rawPair, sizeof(rawPair), PKT_PAIR_REQ, pairOut));

  // Grup lain wajib ditolak walau CRC valid
  PairPacket otherGroup = pairReq;
  otherGroup.group_id = 9;
  otherGroup.crc16 = espnowCrc16(&otherGroup, sizeof(PairPacket) - sizeof(uint16_t));
  assert(!verifyPacket(reinterpret_cast<const uint8_t*>(&otherGroup), sizeof(otherGroup), PKT_PAIR_REQ, pairOut));

  // 3. Uji SensorTelemetryPacket roundtrip
  SensorTelemetryPacket tel = {};
  tel.boot_id = 0x1234ABCDu;
  tel.seq = 42;
  tel.uptime_ms = 98765;
  tel.temp_x10 = 294;
  tel.rh_x10 = 675;
  tel.mq_raw = 512;
  tel.mq_filter = 508;
  tel.mq_mv = 910;
  tel.flame_raw_mask = 0b00100;
  tel.flame_active_mask = 0b00100;
  tel.flame_dom_zone = 3;
  for (int i = 0; i < 5; i++) tel.flame_a[i] = uint16_t(100 * (i + 1));
  tel.tx_ok_count = 40;
  tel.tx_fail_count = 1;
  tel.sensor_flags = SFLAG_DHT_OK | SFLAG_MQ_READY | SFLAG_FLAME_ACT_HIGH | SFLAG_FLAME_DETECTED;
  sealPacket(tel, PKT_TELEMETRY, 1);

  SensorTelemetryPacket telOut = {};
  assert(verifyPacket(reinterpret_cast<const uint8_t*>(&tel), sizeof(tel), PKT_TELEMETRY, telOut));
  assert(telOut.seq == 42);
  assert(telOut.temp_x10 == 294);
  assert(telOut.flame_dom_zone == 3);
  assert(telOut.flame_a[4] == 500);

  // 4. Uji GatewayCommandPacket & PingPongPacket
  GatewayCommandPacket cmd = {};
  cmd.cmd_code = GCMD_MQ_BASE_K;
  cmd.cmd_seq = 7;
  sealPacket(cmd, PKT_COMMAND, 1);
  GatewayCommandPacket cmdOut = {};
  assert(verifyPacket(reinterpret_cast<const uint8_t*>(&cmd), sizeof(cmd), PKT_COMMAND, cmdOut));
  assert(cmdOut.cmd_code == GCMD_MQ_BASE_K && cmdOut.cmd_seq == 7);

  PingPongPacket ping = {};
  ping.ping_seq = 9;
  ping.origin_us = 555123u;
  sealPacket(ping, PKT_PING, 1);
  PingPongPacket pingOut = {};
  assert(verifyPacket(reinterpret_cast<const uint8_t*>(&ping), sizeof(ping), PKT_PING, pingOut));
  assert(pingOut.origin_us == 555123u);

  // 5. Pastikan header bersama identik byte-per-byte di semua folder sketch
  assert(readAllBytes("FlameLogic.h") == readAllBytes("TKD_JSN_Sensor/FlameLogic.h"));
  assert(readAllBytes("FlameLogic.h") == readAllBytes("TKD_JSN_Gateway/FlameLogic.h"));
  assert(readAllBytes("TKD_JSN_Sensor/EspNowProtocol.h") == readAllBytes("TKD_JSN_Gateway/EspNowProtocol.h"));
  assert(readAllBytes("WebDashboard.h") == readAllBytes("TKD_JSN_Gateway/WebDashboard.h"));

  std::puts("PASS: EspNowProtocol sizes, CRC16 validation, roundtrips, and header sync verified");
  return 0;
}
