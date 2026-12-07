#pragma once
#include <stdint.h>
#include <stddef.h>
#include <limits.h>

// Protokol biner bersama ESP-NOW antara TKD_JSN_Sensor dan TKD_JSN_Gateway.
// Disusun murni C++ tanpa ketergantungan header Arduino agar dapat diuji langsung di PC.

constexpr uint8_t ESPNOW_MAGIC_0 = 0x54; // 'T'
constexpr uint8_t ESPNOW_MAGIC_1 = 0x4B; // 'K'
constexpr uint8_t ESPNOW_PROTO_VERSION = 1;
constexpr uint8_t ESPNOW_GROUP_ID = 2;   // Kelompok 2 (menolak paket grup lain)
constexpr uint8_t ESPNOW_DEFAULT_CHANNEL = 1;
constexpr int16_t TEMP_RH_INVALID = INT16_MIN;

enum EspNowPacketType : uint8_t {
  PKT_PAIR_REQ  = 1,
  PKT_PAIR_ACK  = 2,
  PKT_TELEMETRY = 3,
  PKT_COMMAND   = 4,
  PKT_PING      = 5,
  PKT_PONG      = 6
};

enum SensorFlagBits : uint8_t {
  SFLAG_DHT_OK         = 0x01,
  SFLAG_MQ_READY       = 0x02,
  SFLAG_FLAME_ACT_HIGH = 0x04,
  SFLAG_FLAME_DETECTED = 0x08,
  SFLAG_MQ_BASE_RUN    = 0x10,
  SFLAG_MQ_BASE_DONE   = 0x20,
  SFLAG_FLAME_CAL_RUN  = 0x40,
  SFLAG_FLAME_CAL_OK   = 0x80
};

enum GatewayCmdCode : uint8_t {
  GCMD_NONE       = 0,
  GCMD_FLAME_LOW  = 'L',
  GCMD_FLAME_HIGH = 'H',
  GCMD_CAL_B      = 'B',
  GCMD_CAL_C      = 'C',
  GCMD_SAVE_W     = 'W',
  GCMD_MQ_BASE_K  = 'K',
  GCMD_ABORT_A    = 'A'
};

inline uint16_t espnowCrc16(const void* buf, size_t len) {
  const uint8_t* p = static_cast<const uint8_t*>(buf);
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= static_cast<uint16_t>(p[i]) << 8;
    for (int b = 0; b < 8; b++) {
      if (crc & 0x8000) crc = static_cast<uint16_t>((crc << 1) ^ 0x1021);
      else crc = static_cast<uint16_t>(crc << 1);
    }
  }
  return crc;
}

#pragma pack(push, 1)

struct PairPacket {
  uint8_t magic[2];
  uint8_t version;
  uint8_t pkt_type;
  uint8_t group_id;
  uint8_t node_id;
  uint8_t wifi_channel;
  uint8_t active_flame_level;
  uint8_t mac[6];
  uint16_t crc16;
};

struct PingPongPacket {
  uint8_t magic[2];
  uint8_t version;
  uint8_t pkt_type;
  uint8_t group_id;
  uint8_t node_id;
  uint32_t ping_seq;
  uint32_t origin_us;
  uint16_t crc16;
};

struct GatewayCommandPacket {
  uint8_t magic[2];
  uint8_t version;
  uint8_t pkt_type;
  uint8_t group_id;
  uint8_t node_id;
  uint8_t cmd_code;
  uint8_t reserved;
  uint32_t cmd_seq;
  uint16_t crc16;
};

struct SensorTelemetryPacket {
  uint8_t  magic[2];
  uint8_t  version;
  uint8_t  pkt_type;
  uint8_t  group_id;
  uint8_t  node_id;
  uint32_t boot_id;
  uint32_t seq;
  uint32_t uptime_ms;
  int16_t  temp_x10;
  int16_t  rh_x10;
  uint16_t mq_raw;
  uint16_t mq_filter;
  uint16_t mq_mv;
  uint32_t mq_warmup_rem_ms;
  uint8_t  flame_raw_mask;
  uint8_t  flame_active_mask;
  uint8_t  flame_dom_zone;
  uint16_t flame_a[5];
  uint32_t flame_edges_total;
  uint32_t tx_ok_count;
  uint32_t tx_fail_count;
  uint16_t baseline_mq_min;
  uint16_t baseline_mq_max;
  uint16_t baseline_mq_avg;
  uint8_t  cal_countdown_s;
  uint8_t  sensor_flags;
  uint16_t crc16;
};

#pragma pack(pop)

static_assert(sizeof(PairPacket) <= 250, "PairPacket melebihi batas 250 byte ESP-NOW");
static_assert(sizeof(PingPongPacket) <= 250, "PingPongPacket melebihi batas 250 byte ESP-NOW");
static_assert(sizeof(GatewayCommandPacket) <= 250, "GatewayCommandPacket melebihi batas 250 byte ESP-NOW");
static_assert(sizeof(SensorTelemetryPacket) <= 250, "SensorTelemetryPacket melebihi batas 250 byte ESP-NOW");

template <typename T>
inline void sealPacket(T& pkt, uint8_t pktType, uint8_t nodeId = 1) {
  pkt.magic[0] = ESPNOW_MAGIC_0;
  pkt.magic[1] = ESPNOW_MAGIC_1;
  pkt.version = ESPNOW_PROTO_VERSION;
  pkt.pkt_type = pktType;
  pkt.group_id = ESPNOW_GROUP_ID;
  pkt.node_id = nodeId;
  pkt.crc16 = espnowCrc16(&pkt, sizeof(T) - sizeof(uint16_t));
}

template <typename T>
inline bool verifyPacket(const uint8_t* raw, size_t len, uint8_t expectedType, T& out) {
  if (!raw || len != sizeof(T)) return false;
  const uint8_t* src = raw;
  uint8_t* dst = reinterpret_cast<uint8_t*>(&out);
  for (size_t i = 0; i < sizeof(T); i++) dst[i] = src[i];
  if (out.magic[0] != ESPNOW_MAGIC_0 || out.magic[1] != ESPNOW_MAGIC_1) return false;
  if (out.version != ESPNOW_PROTO_VERSION || out.group_id != ESPNOW_GROUP_ID) return false;
  if (out.pkt_type != expectedType) return false;
  uint16_t calc = espnowCrc16(&out, sizeof(T) - sizeof(uint16_t));
  return calc == out.crc16;
}
