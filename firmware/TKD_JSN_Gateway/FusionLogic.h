#pragma once
#include <stdint.h>
#include <math.h>

// ============================================================================
// FusionLogic.h — Profil 2-Mode (DEMO vs OPERASIONAL) & Fusi Multi-Sensor
// Disusun murni C++ tanpa header Arduino agar dapat diuji langsung di PC.
// Rujukan utama:
//   - Khan et al., Sensors 2022, 22(9), 3310, doi:10.3390/s22093310
//   - Wu et al., Information 2021, 12(2), 59, doi:10.3390/info12020059
// ============================================================================

enum OperationalProfile : uint8_t {
  PROFILE_DEMO        = 0, // Sensitif 1-sensor untuk demo korek / uji laboratorium
  PROFILE_OPERATIONAL = 1  // Fusi multi-sensor + deteksi interferensi IR matahari
};

inline const char* profileName(OperationalProfile p) {
  return (p == PROFILE_OPERATIONAL) ? "OPERASIONAL" : "DEMO";
}

inline uint8_t countFlameChannels(uint8_t mask) {
  uint8_t c = 0;
  for (uint8_t i = 0; i < 5; ++i) {
    if ((mask >> i) & 1u) c++;
  }
  return c;
}

class EnvTrendTracker {
 public:
  static constexpr uint8_t kCap = 12;
  static constexpr uint32_t kSampleStepMs = 1000;
  static constexpr uint32_t kWindowMs = 12000;

  void reset() {
    count_ = 0;
    head_ = 0;
    lastPushMs_ = 0;
    tempRiseC_ = 0.0f;
    rhDropPct_ = 0.0f;
  }

  void update(uint32_t nowMs, float temp, float rh) {
    if (!isfinite(temp) || !isfinite(rh)) return;
    if (count_ > 0 && (nowMs - lastPushMs_) < kSampleStepMs) return;
    lastPushMs_ = nowMs;

    pts_[head_] = {nowMs, temp, rh};
    head_ = (uint8_t)((head_ + 1) % kCap);
    if (count_ < kCap) count_++;

    // Cari sampel tertua yang masih berada di dalam jendela kWindowMs
    uint8_t oldest = (count_ == kCap) ? head_ : 0;
    bool found = false;
    float refT = temp, refRh = rh;
    for (uint8_t k = 0; k < count_; ++k) {
      uint8_t idx = (uint8_t)((oldest + k) % kCap);
      if ((nowMs - pts_[idx].tMs) <= kWindowMs) {
        refT = pts_[idx].temp;
        refRh = pts_[idx].rh;
        found = true;
        break;
      }
    }
    if (found) {
      tempRiseC_ = temp - refT;
      rhDropPct_ = refRh - rh;
    } else {
      tempRiseC_ = 0.0f;
      rhDropPct_ = 0.0f;
    }
  }

  float tempRiseC() const { return tempRiseC_; }
  float rhDropPct() const { return rhDropPct_; }

 private:
  struct Pt { uint32_t tMs; float temp; float rh; };
  Pt pts_[kCap] = {};
  uint8_t count_ = 0;
  uint8_t head_ = 0;
  uint32_t lastPushMs_ = 0;
  float tempRiseC_ = 0.0f;
  float rhDropPct_ = 0.0f;
};

struct FusionInput {
  float temp;
  float rh;
  float tempRiseC;
  float rhDropPct;
  bool dhtValid;
  bool mqReady;
  bool mqFault;
  bool tSiaga;
  bool tBahaya;
  bool mSiaga;
  bool mBahaya;
  uint8_t flameActiveMask;
};

struct FusionResult {
  const char* status;
  const char* reason;
  bool bahaya;
  bool solarSuspect;
  bool corroborated;
  uint8_t flameCount;
};

inline FusionResult evaluateOperationalFusion(const FusionInput& in) {
  FusionResult r = {"NORMAL", "Di bawah ambang operasional", false, false, false, 0};
  r.flameCount = countFlameChannels(in.flameActiveMask);

  const bool flameAny   = (r.flameCount > 0);
  const bool flameAll5  = (r.flameCount == 5);
  const bool smokeWarn  = in.mqReady && in.mSiaga;
  const bool smokeDang  = in.mqReady && in.mBahaya;
  const bool rhDry      = in.dhtValid && isfinite(in.rh) && (in.rh <= 55.0f);
  const bool tempExtrem = in.dhtValid && isfinite(in.temp) && (in.temp >= 60.0f);
  const bool thermalCmb = in.dhtValid && (
      (in.tBahaya && rhDry) ||
      (in.tSiaga && rhDry && in.tempRiseC >= 1.5f) ||
      (in.tempRiseC >= 2.0f && in.rhDropPct >= 3.0f)
  );

  // 1. Evaluasi BAHAYA Terkonfirmasi Multi-Sensor (atau Suhu Ekstrem >= 60 C)
  if (flameAll5 && (smokeWarn || thermalCmb || tempExtrem)) {
    r.status = "BAHAYA";
    r.reason = "API SANGAT DEKAT (5/5) + Fusi";
    r.bahaya = true;
    r.corroborated = true;
    return r;
  }
  if (flameAny && (smokeWarn || thermalCmb)) {
    r.status = "BAHAYA";
    r.reason = smokeWarn ? "Fusi: Api + Asap MQ-2" : "Fusi: Api + Panas/RH";
    r.bahaya = true;
    r.corroborated = true;
    return r;
  }
  if (smokeDang && (in.tSiaga || rhDry || flameAny || in.tempRiseC >= 1.5f)) {
    r.status = "BAHAYA";
    r.reason = "Fusi: Asap Bahaya + Panas/RH";
    r.bahaya = true;
    r.corroborated = true;
    return r;
  }
  if (tempExtrem) {
    r.status = "BAHAYA";
    r.reason = "Suhu ekstrem >=60 C";
    r.bahaya = true;
    r.corroborated = true;
    return r;
  }

  // 2. Gangguan Sensor
  if (!in.dhtValid) {
    r.status = "GANGGUAN";
    r.reason = "Periksa DHT22 sensor";
    return r;
  }
  if (in.mqFault) {
    r.status = "GANGGUAN";
    r.reason = "Periksa MQ/divider";
    return r;
  }

  // 3. Penolakan Interferensi IR Matahari (5/5 kanal api tanpa asap & panas pembakaran)
  if (flameAll5 && !smokeWarn && !thermalCmb) {
    r.status = "SIAGA";
    r.reason = "Indikasi interferensi IR matahari";
    r.solarSuspect = true;
    return r;
  }

  // 4. Peringatan SIAGA 1-Indikator (tahan buzzer BAHAYA sampai ada konfirmasi)
  if (flameAny) {
    r.status = "SIAGA";
    r.reason = "Api tunggal (tunggu asap/panas)";
    return r;
  }
  if (smokeDang || smokeWarn) {
    r.status = "SIAGA";
    r.reason = "Asap tunggal (tunggu konfirmasi)";
    return r;
  }
  if (in.tBahaya || in.tSiaga) {
    r.status = "SIAGA";
    r.reason = "Panas lingkungan (tanpa asap/api)";
    return r;
  }

  // 5. Pemanasan MQ-2
  if (!in.mqReady) {
    r.status = "PEMANASAN";
    r.reason = "Jeda pemanasan MQ-2";
    return r;
  }

  return r;
}
