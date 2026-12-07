#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

// ============================================================================
// TelegramNotifier.h — Bot Telegram 2-Arah Non-Blocking (FreeRTOS Core 0)
// Mendukung notifikasi dorong + inline keyboard + perintah /status /mute /unmute /mode_a /sim
// Bagian murni C++ di atas dapat diuji langsung di PC via g++.
// ============================================================================

struct ThresholdConfig {
  float tSiagaOn;
  float tSiagaOff;
  float tBahayaOn;
  float tBahayaOff;
  int   mqSiagaOn;
  int   mqSiagaOff;
  int   mqBahayaOn;
  int   mqBahayaOff;
  uint16_t flameConfirmMs; // 0 = instan, >0 = tunda konfirmasi anti-kilat (ms)
};

inline ThresholdConfig defaultThresholds() {
  return {45.0f, 43.0f, 50.0f, 48.0f, 1200, 1000, 1800, 1600, 1500};
}

inline bool validateThresholds(const ThresholdConfig& c) {
  if (!isfinite(c.tSiagaOn) || !isfinite(c.tSiagaOff) ||
      !isfinite(c.tBahayaOn) || !isfinite(c.tBahayaOff)) return false;
  if (c.tSiagaOff < 0.0f || c.tBahayaOn > 120.0f) return false;
  if (!(c.tSiagaOff < c.tSiagaOn && c.tSiagaOn < c.tBahayaOn && c.tBahayaOff < c.tBahayaOn)) return false;
  if (c.mqSiagaOff < 0 || c.mqBahayaOn > 4095) return false;
  if (!(c.mqSiagaOff < c.mqSiagaOn && c.mqSiagaOn < c.mqBahayaOn && c.mqBahayaOff < c.mqBahayaOn)) return false;
  if (c.flameConfirmMs > 5000) return false;
  return true;
}

inline size_t telegramUrlEncode(const char* src, char* dst, size_t dstCap) {
  if (!src || !dst || dstCap == 0) return 0;
  static const char kHexDigits[] = "0123456789ABCDEF";
  size_t out = 0;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(src); *p; ++p) {
    unsigned char c = *p;
    bool safe = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
    if (safe) {
      if (out + 1 >= dstCap) break;
      dst[out++] = static_cast<char>(c);
    } else if (c == ' ') {
      if (out + 1 >= dstCap) break;
      dst[out++] = '+';
    } else {
      if (out + 3 >= dstCap) break;
      dst[out++] = '%';
      dst[out++] = kHexDigits[(c >> 4) & 0x0F];
      dst[out++] = kHexDigits[c & 0x0F];
    }
  }
  dst[out] = '\0';
  return out;
}

inline size_t telegramEscapeHtml(const char* src, char* dst, size_t dstCap) {
  if (!src || !dst || dstCap == 0) return 0;
  size_t out = 0;
  for (const char* p = src; *p; ++p) {
    const char* rep = nullptr;
    if (*p == '&') rep = "&amp;";
    else if (*p == '<') rep = "&lt;";
    else if (*p == '>') rep = "&gt;";
    if (rep) {
      size_t rlen = strlen(rep);
      if (out + rlen >= dstCap) break;
      memcpy(dst + out, rep, rlen);
      out += rlen;
    } else {
      if (out + 1 >= dstCap) break;
      dst[out++] = *p;
    }
  }
  dst[out] = '\0';
  return out;
}

inline bool telegramCooldownAllows(const char* nextStatus,
                                   const char* prevSentStatus,
                                   uint32_t nowMs,
                                   uint32_t lastSentMs,
                                   uint16_t cooldownSec,
                                   bool isTest,
                                   bool hasEverSent) {
  if (isTest) return true;
  if (!hasEverSent) return true;
  bool nextDanger = (nextStatus && strcmp(nextStatus, "BAHAYA") == 0);
  bool prevDanger = (prevSentStatus && strcmp(prevSentStatus, "BAHAYA") == 0);
  if (nextDanger && !prevDanger) return true;
  uint32_t elapsed = nowMs - lastSentMs;
  if (nextStatus && prevSentStatus && strcmp(nextStatus, prevSentStatus) != 0) {
    return elapsed >= 3000u;
  }
  uint32_t cdMs = static_cast<uint32_t>(cooldownSec < 5 ? 5 : cooldownSec) * 1000u;
  return elapsed >= cdMs;
}

static constexpr uint8_t TG_MAX_USERS = 5;

inline uint8_t telegramParseChatIds(const char* raw, char outIds[][24], uint8_t maxIds) {
  if (!raw || !outIds || maxIds == 0) return 0;
  uint8_t count = 0;
  const char* p = raw;
  while (*p && count < maxIds) {
    while (*p == ' ' || *p == '\t' || *p == ',' || *p == ';' || *p == '\n' || *p == '\r') p++;
    if (!*p) break;
    char buf[24];
    size_t len = 0;
    while (*p && *p != ',' && *p != ';' && *p != '\n' && *p != '\r' && *p != ' ' && *p != '\t') {
      if (len + 1 < sizeof(buf)) buf[len++] = *p;
      p++;
    }
    buf[len] = '\0';
    if (len > 0) {
      bool dup = false;
      for (uint8_t i = 0; i < count; i++) {
        if (strcmp(outIds[i], buf) == 0) { dup = true; break; }
      }
      if (!dup) {
        strncpy(outIds[count], buf, 23);
        outIds[count][23] = '\0';
        count++;
      }
    }
  }
  return count;
}

inline bool telegramChatIdMatches(const char* rawCfg, const char* candidateId) {
  if (!rawCfg || !candidateId || !candidateId[0]) return false;
  char ids[TG_MAX_USERS][24];
  uint8_t n = telegramParseChatIds(rawCfg, ids, TG_MAX_USERS);
  for (uint8_t i = 0; i < n; i++) {
    if (strcmp(ids[i], candidateId) == 0) return true;
  }
  return false;
}

enum TelegramRemoteCmd : uint8_t {
  TG_CMD_NONE = 0,
  TG_CMD_STATUS,
  TG_CMD_MUTE,
  TG_CMD_UNMUTE,
  TG_CMD_MODE_A,
  TG_CMD_SIM_0,
  TG_CMD_SIM_1,
  TG_CMD_SIM_2,
  TG_CMD_SIM_3,
  TG_CMD_SIM_4,
  TG_CMD_SIM_5,
  TG_CMD_SIM_6,
  TG_CMD_SIM_7,
  TG_CMD_SIM_8,
  TG_CMD_PROFILE,
  TG_CMD_HELP
};

inline TelegramRemoteCmd telegramParseCommandText(const char* txt) {
  if (!txt) return TG_CMD_NONE;
  while (*txt == ' ' || *txt == '\t') txt++;
  if (strncmp(txt, "/status", 7) == 0 || strcmp(txt, "cb:status") == 0) return TG_CMD_STATUS;
  if (strncmp(txt, "/mute", 5) == 0   || strcmp(txt, "cb:mute") == 0)   return TG_CMD_MUTE;
  if (strncmp(txt, "/unmute", 7) == 0 || strcmp(txt, "cb:unmute") == 0) return TG_CMD_UNMUTE;
  if (strncmp(txt, "/mode_a", 7) == 0 || strcmp(txt, "cb:mode_a") == 0) return TG_CMD_MODE_A;
  if (strncmp(txt, "/profile", 8) == 0 || strcmp(txt, "cb:profile") == 0) return TG_CMD_PROFILE;
  if (strncmp(txt, "/help", 5) == 0   || strncmp(txt, "/start", 6) == 0) return TG_CMD_HELP;
  if (strncmp(txt, "/sim ", 5) == 0 && txt[5] >= '0' && txt[5] <= '8') {
    return static_cast<TelegramRemoteCmd>(TG_CMD_SIM_0 + (txt[5] - '0'));
  }
  return TG_CMD_NONE;
}

struct TelegramConfig {
  bool enabled;
  char botToken[88];
  char chatId[112];
  uint16_t cooldownSec;
};

struct TelegramAlertItem {
  char nodeId[24];
  char opProfile[14];
  char status[16];
  char reason[48];
  char flameZone[20];
  uint16_t flamePeakAdc;
  uint8_t flameCount;
  float temp;
  float rh;
  int mqFilter;
  int mqRaw;
  int mqMv;
  bool flame;
  bool solarSuspect;
  bool buzzerMuted;
  bool espnowOnline;
  int8_t rssi;
  float rttMs;
  float pdrPct;
  uint32_t uptimeMs;
  uint32_t enqueuedMs;
  bool isTest;
  bool isReply;
  uint8_t testTrialNo;
};

struct TelegramLogEntry {
  uint32_t uptimeMs;
  char status[16];
  bool ok;
  int httpCode;
  uint32_t latencyMs;
  char note[36];
};

struct TelegramRecipientResult {
  uint8_t accountIndex;
  char chatId[24];
  bool ok;
  int httpCode;
  uint32_t sentAtMs;
  uint32_t latencyMs;
  uint32_t deltaFromFirstMs;
};

struct TelegramStats {
  bool configured;
  bool enabled;
  bool workerRunning;
  uint8_t registeredCount;
  uint32_t sentOk;
  uint32_t sentFail;
  bool lastOk;
  int lastHttpCode;
  uint32_t lastLatencyMs;
  uint32_t lastE2eMs;
  uint32_t lastSentUptimeMs;
  char lastError[48];
  uint8_t logCount;
  TelegramLogEntry logs[8];
  uint32_t broadcastTrialSeq;
  uint32_t lastBroadcastTotalMs;
  uint8_t lastBroadcastCount;
  TelegramRecipientResult lastRecipients[TG_MAX_USERS];
};

#ifdef ARDUINO
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>

namespace tg_internal {

static portMUX_TYPE tgMux = portMUX_INITIALIZER_UNLOCKED;
static QueueHandle_t tgQueue = nullptr;
static QueueHandle_t tgCmdQueue = nullptr;
static TaskHandle_t tgTask = nullptr;
static TelegramConfig gCfg = {false, "", "", 15};
static TelegramStats gStats = {};
static bool gHasEverQueued = false;
static uint32_t gLastQueuedMs = 0;
static char gLastQueuedStatus[16] = "";
static long gLastUpdateId = 0;

inline bool isConfigReady(const TelegramConfig& c) {
  char ids[TG_MAX_USERS][24];
  return c.botToken[0] != '\0' && telegramParseChatIds(c.chatId, ids, TG_MAX_USERS) > 0;
}

inline void pushLogLocked(uint32_t upMs, const char* st, bool ok, int code, uint32_t latMs, const char* note) {
  for (int i = 7; i > 0; --i) {
    gStats.logs[i] = gStats.logs[i - 1];
  }
  TelegramLogEntry& e = gStats.logs[0];
  e.uptimeMs = upMs;
  strncpy(e.status, st ? st : "-", sizeof(e.status) - 1);
  e.status[sizeof(e.status) - 1] = '\0';
  e.ok = ok;
  e.httpCode = code;
  e.latencyMs = latMs;
  strncpy(e.note, note ? note : "", sizeof(e.note) - 1);
  e.note[sizeof(e.note) - 1] = '\0';
  if (gStats.logCount < 8) gStats.logCount++;
}

inline void formatTelegramMessage(const TelegramAlertItem& it, char* out, size_t outCap) {
  char escNode[40], escReason[80], escZone[32];
  telegramEscapeHtml(it.nodeId, escNode, sizeof(escNode));
  telegramEscapeHtml(it.reason, escReason, sizeof(escReason));
  telegramEscapeHtml(it.flameZone, escZone, sizeof(escZone));

  char tStr[16], rhStr[16], rttStr[16];
  if (isfinite(it.temp)) snprintf(tStr, sizeof(tStr), "%.1f C", it.temp);
  else snprintf(tStr, sizeof(tStr), "ERR");
  if (isfinite(it.rh)) snprintf(rhStr, sizeof(rhStr), "%.1f%%", it.rh);
  else snprintf(rhStr, sizeof(rhStr), "ERR");
  if (it.rttMs >= 0.0f) snprintf(rttStr, sizeof(rttStr), "%.2f ms", it.rttMs);
  else snprintf(rttStr, sizeof(rttStr), "-");

  uint32_t sec = it.uptimeMs / 1000u;
  uint32_t h = sec / 3600u;
  uint32_t m = (sec / 60u) % 60u;
  uint32_t s = sec % 60u;

  const char* tag = "INFO";
  char testTag[24];
  if (it.isTest) {
    if (it.testTrialNo > 0) {
      snprintf(testTag, sizeof(testTag), "UJI KIRIM #%u", (unsigned)it.testTrialNo);
      tag = testTag;
    } else {
      tag = "TES KONEKSI";
    }
  }
  else if (it.isReply) tag = "STATUS TERKINI";
  else if (it.solarSuspect) tag = "ANOMALI IR MATAHARI";
  else if (strcmp(it.status, "BAHAYA") == 0) tag = "DARURAT BAHAYA";
  else if (strcmp(it.status, "SIAGA") == 0) tag = "PERINGATAN SIAGA";
  else if (strcmp(it.status, "GANGGUAN") == 0) tag = "GANGGUAN NODE";
  else if (strcmp(it.status, "NORMAL") == 0) tag = "PULIH NORMAL";

  snprintf(out, outCap,
           "<b>[%s] RimbaNet Monitoring</b>\n"
           "Perangkat: <code>%s</code> | Profil: <b>%s</b>\n"
           "Status: <b>%s</b> (%s) | Buzzer: <b>%s</b>\n"
           "--------------------------------\n"
           "Suhu / RH : <b>%s</b> | <b>%s</b>\n"
           "Asap MQ-2 : <b>%d</b> ADC (Raw %d, %d mV)\n"
           "Api 5-Ch  : <b>%s</b> (%u/5 kanal, Zona: %s, Puncak %u ADC)\n"
           "Tautan WSN: %s | RSSI %d dBm | RTT %s | PDR %.1f%%\n"
           "Uptime GW : %luj %lum %lud",
           tag, escNode, it.opProfile[0] ? it.opProfile : "OPERASIONAL",
           it.status, escReason, it.buzzerMuted ? "MUTE" : "AKTIF",
           tStr, rhStr,
           it.mqFilter, it.mqRaw, it.mqMv,
           it.flame ? "TERKONFIRMASI" : (it.flameCount > 0 ? "TERPICU" : "AMAN"),
           (unsigned)it.flameCount, escZone, (unsigned)it.flamePeakAdc,
           it.espnowOnline ? "TERHUBUNG" : "OFFLINE",
           (int)it.rssi, rttStr, it.pdrPct,
           (unsigned long)h, (unsigned long)m, (unsigned long)s);
}

inline bool sendTelegramToChat(const TelegramConfig& cfg,
                               const char* targetChatId,
                               const char* msgHtml,
                               bool withKeyboard,
                               bool buzzerMuted,
                               int& outCode,
                               uint32_t& outLatMs,
                               char* outErr,
                               size_t outErrCap) {
  if (!targetChatId || !targetChatId[0]) {
    snprintf(outErr, outErrCap, "Chat ID kosong");
    return false;
  }
  char encText[1350];
  telegramUrlEncode(msgHtml, encText, sizeof(encText));

  char url[160];
  snprintf(url, sizeof(url), "https://api.telegram.org/bot%s/sendMessage", cfg.botToken);

  String body;
  body.reserve(strlen(encText) + 380);
  body = "chat_id=";
  body += targetChatId;
  body += "&parse_mode=HTML&text=";
  body += encText;
  if (withKeyboard) {
    char kb[320];
    snprintf(kb, sizeof(kb),
             "{\"inline_keyboard\":[[{\"text\":\"%s\",\"callback_data\":\"%s\"},"
             "{\"text\":\"Cek Status\",\"callback_data\":\"cb:status\"}],"
             "[{\"text\":\"Ganti Profil (Demo/Ops)\",\"callback_data\":\"cb:profile\"},"
             "{\"text\":\"Mode Asli (A)\",\"callback_data\":\"cb:mode_a\"}]]}",
             buzzerMuted ? "Unmute Buzzer" : "Mute Buzzer",
             buzzerMuted ? "cb:unmute" : "cb:mute");
    char encKb[700];
    telegramUrlEncode(kb, encKb, sizeof(encKb));
    body += "&reply_markup=";
    body += encKb;
  }

  WiFiClientSecure client;
  client.setInsecure();
  client.setTimeout(8000);
  HTTPClient http;
  http.setTimeout(8000);

  uint32_t t0 = millis();
  outCode = -1;
  bool ok = false;
  if (http.begin(client, url)) {
    http.addHeader("Content-Type", "application/x-www-form-urlencoded");
    outCode = http.POST(body);
    if (outCode >= 200 && outCode < 300) ok = true;
    else if (outCode > 0) snprintf(outErr, outErrCap, "HTTP %d dari API Telegram", outCode);
    else snprintf(outErr, outErrCap, "TLS/Socket err (%d)", outCode);
    http.end();
  } else {
    snprintf(outErr, outErrCap, "Gagal buka koneksi HTTPS");
  }
  outLatMs = millis() - t0;
  return ok;
}

inline void pollTelegramUpdates(const TelegramConfig& cfg) {
  if (!cfg.botToken[0] || WiFi.status() != WL_CONNECTED) return;

  char url[220];
  snprintf(url, sizeof(url),
           "https://api.telegram.org/bot%s/getUpdates?offset=%ld&limit=3&timeout=0",
           cfg.botToken, gLastUpdateId + 1);

  WiFiClientSecure client;
  client.setInsecure();
  client.setTimeout(4000);
  HTTPClient http;
  http.setTimeout(4000);
  if (!http.begin(client, url)) return;
  int code = http.GET();
  if (code != 200) {
    http.end();
    return;
  }
  String resp = http.getString();
  http.end();

  int searchPos = 0;
  while (true) {
    int upIdx = resp.indexOf("\"update_id\":", searchPos);
    if (upIdx < 0) break;
    long uid = resp.substring(upIdx + 12).toInt();
    if (uid > gLastUpdateId) gLastUpdateId = uid;

    int nextUp = resp.indexOf("\"update_id\":", upIdx + 12);
    String chunk = (nextUp > 0) ? resp.substring(upIdx, nextUp) : resp.substring(upIdx);
    searchPos = (nextUp > 0) ? nextUp : resp.length();

    // Ekstrak sender chat id ("chat":{"id":<angka>)
    String senderChatId = "";
    int chatPos = chunk.indexOf("\"chat\":{\"id\":");
    if (chatPos >= 0) {
      int idStart = chatPos + 13;
      int idEnd = idStart;
      while (idEnd < (int)chunk.length() && (chunk[idEnd] == '-' || isDigit((unsigned char)chunk[idEnd]))) {
        idEnd++;
      }
      senderChatId = chunk.substring(idStart, idEnd);
    }

    TelegramRemoteCmd parsed = TG_CMD_NONE;
    bool wantsIdReply = false;
    // Cek callback_query ("data":"cb:...")
    int cbIdx = chunk.indexOf("\"data\":\"");
    if (cbIdx >= 0) {
      int cbEnd = chunk.indexOf("\"", cbIdx + 8);
      if (cbEnd > cbIdx + 8) {
        String cbVal = chunk.substring(cbIdx + 8, cbEnd);
        parsed = telegramParseCommandText(cbVal.c_str());
      }
      // Jawab callback_query supaya loading ikon di tombol Telegram hilang
      int qidIdx = chunk.indexOf("\"callback_query\":{\"id\":\"");
      if (qidIdx >= 0) {
        int qidEnd = chunk.indexOf("\"", qidIdx + 24);
        if (qidEnd > qidIdx + 24) {
          String qid = chunk.substring(qidIdx + 24, qidEnd);
          char ackUrl[220];
          snprintf(ackUrl, sizeof(ackUrl),
                   "https://api.telegram.org/bot%s/answerCallbackQuery?callback_query_id=%s",
                   cfg.botToken, qid.c_str());
          HTTPClient ackHttp;
          ackHttp.setTimeout(2500);
          if (ackHttp.begin(client, ackUrl)) {
            ackHttp.GET();
            ackHttp.end();
          }
        }
      }
    } else {
      int txIdx = chunk.indexOf("\"text\":\"");
      if (txIdx >= 0) {
        int txEnd = chunk.indexOf("\"", txIdx + 8);
        if (txEnd > txIdx + 8) {
          String txtVal = chunk.substring(txIdx + 8, txEnd);
          if (txtVal.startsWith("/id") || txtVal.startsWith("/start")) {
            wantsIdReply = true;
          }
          parsed = telegramParseCommandText(txtVal.c_str());
        }
      }
    }

    if (wantsIdReply && senderChatId.length() > 0) {
      Serial.printf("[TG-ID] Chat ID pengirim terdeteksi: %s\n", senderChatId.c_str());
      char idMsg[220];
      snprintf(idMsg, sizeof(idMsg),
               "<b>[RimbaNet ID]</b> Chat ID Telegram Anda: <code>%s</code>\n"
               "Salin angka di atas ke menu Pengaturan Web (pisah koma untuk maksimal 5 akun).",
               senderChatId.c_str());
      int dummyCode = 0; uint32_t dummyLat = 0; char dummyErr[32] = "";
      sendTelegramToChat(cfg, senderChatId.c_str(), idMsg, false, false, dummyCode, dummyLat, dummyErr, sizeof(dummyErr));
    }

    if (!cfg.enabled) continue;
    if (!telegramChatIdMatches(cfg.chatId, senderChatId.c_str())) continue;

    if (parsed != TG_CMD_NONE && tgCmdQueue) {
      uint8_t cByte = static_cast<uint8_t>(parsed);
      xQueueSend(tgCmdQueue, &cByte, 0);
    }
  }
}

inline void telegramWorkerTask(void* param) {
  (void)param;
  TelegramAlertItem item;
  uint32_t lastPollMs = 0;
  for (;;) {
    if (xQueueReceive(tgQueue, &item, pdMS_TO_TICKS(300)) == pdTRUE) {
      TelegramConfig cfgCopy;
      portENTER_CRITICAL(&tgMux);
      cfgCopy = gCfg;
      portEXIT_CRITICAL(&tgMux);

      char targetIds[TG_MAX_USERS][24];
      uint8_t targetCount = telegramParseChatIds(cfgCopy.chatId, targetIds, TG_MAX_USERS);
      if (cfgCopy.botToken[0] == '\0' || targetCount == 0) {
        portENTER_CRITICAL(&tgMux);
        gStats.sentFail++;
        gStats.lastOk = false;
        gStats.lastHttpCode = 0;
        strncpy(gStats.lastError, "Token/ChatID belum diisi", sizeof(gStats.lastError) - 1);
        pushLogLocked(millis(), item.status, false, 0, 0, "Token/ChatID kosong");
        portEXIT_CRITICAL(&tgMux);
        continue;
      }
      if (!cfgCopy.enabled && !item.isTest && !item.isReply) continue;
      if (WiFi.status() != WL_CONNECTED) {
        portENTER_CRITICAL(&tgMux);
        gStats.sentFail++;
        gStats.lastOk = false;
        gStats.lastHttpCode = 0;
        strncpy(gStats.lastError, "Wi-Fi STA belum terhubung internet", sizeof(gStats.lastError) - 1);
        pushLogLocked(millis(), item.status, false, 0, 0, "Wi-Fi STA offline");
        portEXIT_CRITICAL(&tgMux);
        continue;
      }

      char msgBuf[700];
      formatTelegramMessage(item, msgBuf, sizeof(msgBuf));

      const char* lbl = item.isTest ? "TES" : (item.isReply ? "CMD" : item.status);
      uint32_t batchStartMs = millis();
      uint32_t firstDoneMs = 0;
      uint8_t okCount = 0;
      uint8_t failCount = 0;
      int lastCode = -1;
      uint32_t lastLatMs = 0;
      char lastErr[48] = "";
      TelegramRecipientResult results[TG_MAX_USERS] = {};

      uint32_t seqNo = 0;
      portENTER_CRITICAL(&tgMux);
      seqNo = ++gStats.broadcastTrialSeq;
      portEXIT_CRITICAL(&tgMux);

      for (uint8_t i = 0; i < targetCount; i++) {
        int cCode = -1;
        uint32_t cLat = 0;
        char cErr[48] = "";
        bool cOk = sendTelegramToChat(cfgCopy, targetIds[i], msgBuf, true, item.buzzerMuted,
                                      cCode, cLat, cErr, sizeof(cErr));
        uint32_t doneMs = millis();
        if (i == 0) firstDoneMs = doneMs;
        uint32_t deltaMs = (i == 0) ? 0u : (doneMs - firstDoneMs);

        results[i].accountIndex = (uint8_t)(i + 1);
        strncpy(results[i].chatId, targetIds[i], sizeof(results[i].chatId) - 1);
        results[i].ok = cOk;
        results[i].httpCode = cCode;
        results[i].sentAtMs = doneMs;
        results[i].latencyMs = cLat;
        results[i].deltaFromFirstMs = deltaMs;

        if (cOk) okCount++;
        else {
          failCount++;
          strncpy(lastErr, cErr, sizeof(lastErr) - 1);
          lastErr[sizeof(lastErr) - 1] = '\0';
        }
        lastCode = cCode;
        lastLatMs = cLat;

        Serial.printf("[TG-MULTI] Uji=#%lu | Akun=%u/%u | ChatID=%s | OK=%d | HTTP=%d | Lat=%lums | JedaVsAkun1=+%lums\n",
                      (unsigned long)seqNo, (unsigned)(i + 1), (unsigned)targetCount,
                      targetIds[i], cOk ? 1 : 0, cCode,
                      (unsigned long)cLat, (unsigned long)deltaMs);
      }

      uint32_t nowDone = millis();
      uint32_t totalBatchMs = nowDone - batchStartMs;
      uint32_t e2eMs = nowDone - item.enqueuedMs;
      bool batchAllOk = (okCount == targetCount && targetCount > 0);
      char noteBuf[36];
      snprintf(noteBuf, sizeof(noteBuf), "%u/%u akun (%lums)", (unsigned)okCount, (unsigned)targetCount, (unsigned long)totalBatchMs);

      portENTER_CRITICAL(&tgMux);
      gStats.sentOk += okCount;
      gStats.sentFail += failCount;
      gStats.lastOk = (okCount > 0 && failCount == 0);
      gStats.lastHttpCode = lastCode;
      gStats.lastLatencyMs = lastLatMs;
      gStats.lastE2eMs = e2eMs;
      gStats.lastSentUptimeMs = nowDone;
      gStats.lastBroadcastTotalMs = totalBatchMs;
      gStats.lastBroadcastCount = targetCount;
      for (uint8_t i = 0; i < TG_MAX_USERS; i++) {
        gStats.lastRecipients[i] = results[i];
      }
      if (batchAllOk) {
        gStats.lastError[0] = '\0';
        pushLogLocked(nowDone, lbl, true, lastCode, totalBatchMs, noteBuf);
      } else {
        strncpy(gStats.lastError, lastErr[0] ? lastErr : "Sebagian akun gagal", sizeof(gStats.lastError) - 1);
        gStats.lastError[sizeof(gStats.lastError) - 1] = '\0';
        pushLogLocked(nowDone, lbl, false, lastCode, totalBatchMs, noteBuf);
      }
      portEXIT_CRITICAL(&tgMux);

      char ts[20];
      time_t ep = time(nullptr);
      if (ep > 1700000000L) {
        struct tm tmNow;
        localtime_r(&ep, &tmNow);
        snprintf(ts, sizeof(ts), "[%02d:%02d:%02d.%03lu]",
                 tmNow.tm_hour, tmNow.tm_min, tmNow.tm_sec, (unsigned long)(nowDone % 1000u));
      } else {
        uint32_t s = nowDone / 1000u;
        snprintf(ts, sizeof(ts), "[+%02lu:%02lu:%02lu.%03lu]",
                 (unsigned long)(s / 3600u), (unsigned long)((s / 60u) % 60u),
                 (unsigned long)(s % 60u), (unsigned long)(nowDone % 1000u));
      }
      Serial.printf("%s [TG-RINGKAS] Uji=#%lu (%s) | Sukses=%u/%u | TotalBatch=%lums | E2E=%lums\n",
                    ts, (unsigned long)seqNo, lbl, (unsigned)okCount, (unsigned)targetCount,
                    (unsigned long)totalBatchMs, (unsigned long)e2eMs);
      vTaskDelay(pdMS_TO_TICKS(80));
      continue;
    }

    // Jika antrean kirim kosong, cek perintah masuk Telegram tiap 2,5 detik
    uint32_t now = millis();
    if (now - lastPollMs >= 2500) {
      lastPollMs = now;
      TelegramConfig cfgCopy;
      portENTER_CRITICAL(&tgMux);
      cfgCopy = gCfg;
      portEXIT_CRITICAL(&tgMux);
      pollTelegramUpdates(cfgCopy);
    }
  }
}

} // namespace tg_internal

inline void telegramUpdateConfig(const TelegramConfig& cfg) {
  char ids[TG_MAX_USERS][24];
  uint8_t n = telegramParseChatIds(cfg.chatId, ids, TG_MAX_USERS);
  portENTER_CRITICAL(&tg_internal::tgMux);
  tg_internal::gCfg = cfg;
  tg_internal::gStats.configured = (cfg.botToken[0] != '\0' && n > 0);
  tg_internal::gStats.registeredCount = n;
  tg_internal::gStats.enabled = cfg.enabled;
  portEXIT_CRITICAL(&tg_internal::tgMux);
}

inline void telegramInit(const TelegramConfig& cfg) {
  telegramUpdateConfig(cfg);
  if (!tg_internal::tgQueue) {
    tg_internal::tgQueue = xQueueCreate(10, sizeof(TelegramAlertItem));
  }
  if (!tg_internal::tgCmdQueue) {
    tg_internal::tgCmdQueue = xQueueCreate(6, sizeof(uint8_t));
  }
  if (!tg_internal::tgTask && tg_internal::tgQueue) {
    BaseType_t ok = xTaskCreatePinnedToCore(
      tg_internal::telegramWorkerTask, "tg_worker", 10240, nullptr, 1, &tg_internal::tgTask, 0
    );
    portENTER_CRITICAL(&tg_internal::tgMux);
    tg_internal::gStats.workerRunning = (ok == pdPASS);
    portEXIT_CRITICAL(&tg_internal::tgMux);
  }
}

inline bool telegramEnqueue(const TelegramAlertItem& item) {
  if (!tg_internal::tgQueue) return false;
  TelegramConfig cfgCopy;
  bool hasEver;
  uint32_t lastMs;
  char prevSt[16];
  portENTER_CRITICAL(&tg_internal::tgMux);
  cfgCopy = tg_internal::gCfg;
  hasEver = tg_internal::gHasEverQueued;
  lastMs = tg_internal::gLastQueuedMs;
  strncpy(prevSt, tg_internal::gLastQueuedStatus, sizeof(prevSt) - 1);
  prevSt[sizeof(prevSt) - 1] = '\0';
  portEXIT_CRITICAL(&tg_internal::tgMux);

  if (!item.isTest && !item.isReply && (!cfgCopy.enabled || !tg_internal::isConfigReady(cfgCopy))) {
    return false;
  }
  uint32_t now = millis();
  if (!item.isReply && !telegramCooldownAllows(item.status, prevSt, now, lastMs, cfgCopy.cooldownSec, item.isTest, hasEver)) {
    return false;
  }
  TelegramAlertItem copy = item;
  copy.enqueuedMs = now;
  if (xQueueSend(tg_internal::tgQueue, &copy, 0) != pdTRUE) {
    if (item.isTest || item.isReply || strcmp(item.status, "BAHAYA") == 0) {
      TelegramAlertItem dropped;
      xQueueReceive(tg_internal::tgQueue, &dropped, 0);
      if (xQueueSend(tg_internal::tgQueue, &copy, 0) != pdTRUE) return false;
    } else {
      return false;
    }
  }
  if (!item.isTest && !item.isReply) {
    portENTER_CRITICAL(&tg_internal::tgMux);
    tg_internal::gHasEverQueued = true;
    tg_internal::gLastQueuedMs = now;
    strncpy(tg_internal::gLastQueuedStatus, item.status, sizeof(tg_internal::gLastQueuedStatus) - 1);
    tg_internal::gLastQueuedStatus[sizeof(tg_internal::gLastQueuedStatus) - 1] = '\0';
    portEXIT_CRITICAL(&tg_internal::tgMux);
  }
  return true;
}

inline uint8_t telegramEnqueueBatch5(const TelegramAlertItem& baseItem) {
  uint8_t queued = 0;
  for (uint8_t t = 1; t <= 5; t++) {
    TelegramAlertItem item = baseItem;
    item.isTest = true;
    item.isReply = false;
    item.testTrialNo = t;
    snprintf(item.reason, sizeof(item.reason), "Uji broadcast 5 akun (pengulangan #%u/5)", (unsigned)t);
    if (telegramEnqueue(item)) queued++;
  }
  return queued;
}

inline bool telegramSendRawHelp() {
  TelegramConfig cfgCopy;
  portENTER_CRITICAL(&tg_internal::tgMux);
  cfgCopy = tg_internal::gCfg;
  portEXIT_CRITICAL(&tg_internal::tgMux);
  char ids[TG_MAX_USERS][24];
  uint8_t n = telegramParseChatIds(cfgCopy.chatId, ids, TG_MAX_USERS);
  if (cfgCopy.botToken[0] == '\0' || n == 0 || WiFi.status() != WL_CONNECTED) return false;
  const char* helpMsg =
    "<b>[BANTUAN] RimbaNet Bot</b>\n"
    "Perintah tersedia:\n"
    "/id - Tampilkan Chat ID Anda\n"
    "/status - Cek kondisi sensor &amp; tautan\n"
    "/mute - Matikan suara buzzer\n"
    "/unmute - Aktifkan suara buzzer\n"
    "/mode_a - Kembali ke Mode ASLI\n"
    "/profile - Ganti Profil DEMO / OPERASIONAL\n"
    "/sim 0..8 - Uji simulasi status\n"
    "Atau tekan tombol langsung di bawah pesan.";
  bool anyOk = false;
  for (uint8_t i = 0; i < n; i++) {
    int code = -1; uint32_t lat = 0; char err[48] = "";
    if (tg_internal::sendTelegramToChat(cfgCopy, ids[i], helpMsg, true, false, code, lat, err, sizeof(err))) {
      anyOk = true;
    }
  }
  return anyOk;
}

inline TelegramRemoteCmd telegramPollIncomingCmd() {
  if (!tg_internal::tgCmdQueue) return TG_CMD_NONE;
  uint8_t cByte = 0;
  if (xQueueReceive(tg_internal::tgCmdQueue, &cByte, 0) == pdTRUE) {
    return static_cast<TelegramRemoteCmd>(cByte);
  }
  return TG_CMD_NONE;
}

inline TelegramStats telegramGetStats() {
  TelegramStats snap;
  portENTER_CRITICAL(&tg_internal::tgMux);
  snap = tg_internal::gStats;
  portEXIT_CRITICAL(&tg_internal::tgMux);
  return snap;
}

#endif // ARDUINO
