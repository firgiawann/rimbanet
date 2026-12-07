#pragma once
#include <pgmspace.h>

const char WEB_DASHBOARD[] PROGMEM = R"HTML(<!doctype html>
<html lang="id" data-theme="light"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>RimbaNet — Panel Pemantauan & Kendali</title>
<style>
:root{
  --bg:#f3f5f7;--surf:#ffffff;--surf2:#f8fafc;--line:#e2e8f0;--line2:#cbd5e1;
  --txt:#0f172a;--muted:#64748b;--accent:#0f766e;--accent-bg:#f0fdfa;
  --ok:#15803d;--ok-bg:#f0fdf4;--ok-bd:#bbf7d0;
  --warn:#b45309;--warn-bg:#fffbeb;--warn-bd:#fde68a;
  --err:#b91c1c;--err-bg:#fef2f2;--err-bd:#fecaca;
  --info:#0369a1;--info-bg:#f0f9ff;--info-bd:#bae6fd;
  --grid:#e2e8f0;--chart-bg:#ffffff;--shadow:0 1px 2px rgba(15,23,42,.04)
}
[data-theme=dark]{
  --bg:#0d1117;--surf:#161b22;--surf2:#1c232d;--line:#2a333f;--line2:#384454;
  --txt:#e6edf3;--muted:#8b949e;--accent:#2dd4bf;--accent-bg:#112928;
  --ok:#3fb950;--ok-bg:#112418;--ok-bd:#23512e;
  --warn:#d29922;--warn-bg:#271e0d;--warn-bd:#5a4113;
  --err:#f85149;--err-bg:#2a1414;--err-bd:#692222;
  --info:#58a6ff;--info-bg:#122238;--info-bd:#22456e;
  --grid:#242d38;--chart-bg:#11161d;--shadow:none
}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--txt);font:14px/1.5 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;-webkit-font-smoothing:antialiased}
.shell{display:flex;min-height:100vh}
.side{width:236px;flex-shrink:0;background:var(--surf);border-right:1px solid var(--line);display:flex;flex-direction:column;justify-content:space-between;position:sticky;top:0;height:100vh;padding:18px 12px}
.brand{padding:4px 10px 16px;border-bottom:1px solid var(--line);margin-bottom:12px}
.brand-name{font-weight:700;font-size:15px;letter-spacing:-.01em;display:flex;align-items:center;gap:8px}
.brand-sub{font-size:11.5px;color:var(--muted);margin-top:2px}
.dot{width:8px;height:8px;border-radius:50%;background:var(--warn);display:inline-block;flex-shrink:0}
.nav{display:flex;flex-direction:column;gap:4px}
.nav-btn{display:flex;align-items:center;gap:10px;width:100%;text-align:left;background:transparent;border:1px solid transparent;color:var(--muted);padding:9px 11px;border-radius:8px;font:500 13.5px inherit;cursor:pointer}
.nav-btn:hover{background:var(--surf2);color:var(--txt)}
.nav-btn.active{background:var(--accent-bg);color:var(--accent);border-color:var(--line);font-weight:600}
.nav-ic{width:16px;text-align:center;font-size:13px;opacity:.85}
.side-foot{border-top:1px solid var(--line);padding-top:12px;display:flex;flex-direction:column;gap:8px;font-size:12px;color:var(--muted)}
.content{flex:1;min-width:0;display:flex;flex-direction:column}
.topbar{background:var(--surf);border-bottom:1px solid var(--line);padding:11px 22px;display:flex;justify-content:space-between;align-items:center;gap:10px;flex-wrap:wrap;position:sticky;top:0;z-index:10}
.top-left{display:flex;align-items:center;gap:10px;flex-wrap:wrap}
.mob-brand{display:none;font-weight:700;font-size:14px;align-items:center;gap:7px}
.top-right{display:flex;align-items:center;gap:8px;flex-wrap:wrap}
.badge{display:inline-flex;align-items:center;gap:5px;padding:4px 10px;border-radius:6px;font-size:12px;font-weight:500;border:1px solid var(--line);background:var(--surf2);color:var(--muted)}
.badge.ok{background:var(--ok-bg);border-color:var(--ok-bd);color:var(--ok)}
.badge.warn{background:var(--warn-bg);border-color:var(--warn-bd);color:var(--warn)}
.badge.err{background:var(--err-bg);border-color:var(--err-bd);color:var(--err)}
.badge.info{background:var(--info-bg);border-color:var(--info-bd);color:var(--info)}
.btn{background:var(--surf);color:var(--txt);border:1px solid var(--line2);padding:7px 12px;border-radius:7px;font:500 12.5px inherit;cursor:pointer;display:inline-flex;align-items:center;gap:6px}
.btn:hover{background:var(--surf2)}
.btn.pri{background:var(--accent);color:#fff;border-color:var(--accent)}
.btn.pri:hover{opacity:.92}
.btn.warn{background:var(--warn-bg);border-color:var(--warn-bd);color:var(--warn)}
.btn.err{background:var(--err-bg);border-color:var(--err-bd);color:var(--err)}
.btn.act{outline:2px solid var(--accent);outline-offset:1px;font-weight:600}
.btn:disabled{opacity:.45;cursor:default}
[data-theme=dark] .btn.pri{color:#08201e}
.wrap{padding:20px 22px 40px;max-width:1200px;width:100%}
.pane{display:none}.pane.active{display:block}
.page-hdr{display:flex;justify-content:space-between;align-items:flex-end;gap:12px;margin-bottom:16px;flex-wrap:wrap}
.page-hdr h1{font-size:19px;font-weight:700;margin:0;letter-spacing:-.01em}
.page-hdr p{margin:2px 0 0;font-size:12.5px;color:var(--muted)}
.status-bar{background:var(--surf);border:1px solid var(--line);border-left:4px solid var(--ok);border-radius:10px;padding:14px 18px;margin-bottom:16px;display:flex;justify-content:space-between;align-items:center;gap:14px;flex-wrap:wrap;box-shadow:var(--shadow)}
.status-bar[data-state=BAHAYA]{border-left-color:var(--err);background:var(--err-bg)}
.status-bar[data-state=SIAGA]{border-left-color:var(--warn);background:var(--warn-bg)}
.status-bar[data-state=GANGGUAN]{border-left-color:var(--err)}
.status-bar[data-state=PEMANASAN]{border-left-color:var(--info)}
.st-main{font-size:22px;font-weight:750;letter-spacing:-.02em;line-height:1.2}
.st-sub{font-size:13px;color:var(--muted);margin-top:2px}
.chips{display:flex;gap:6px;flex-wrap:wrap;margin-top:8px}
.chip{font-size:11px;padding:2px 8px;border-radius:5px;border:1px solid var(--line);background:var(--surf);color:var(--muted)}
.chip.warn{background:var(--warn-bg);border-color:var(--warn-bd);color:var(--warn);font-weight:600}
.chip.err{background:var(--err-bg);border-color:var(--err-bd);color:var(--err);font-weight:600}
.notice{padding:10px 14px;border-radius:8px;margin-bottom:14px;font-size:12.5px;border:1px solid var(--warn-bd);background:var(--warn-bg);color:var(--warn)}
.notice.err{border-color:var(--err-bd);background:var(--err-bg);color:var(--err)}
.notice.ok{border-color:var(--ok-bd);background:var(--ok-bg);color:var(--ok)}
.grid4{display:grid;grid-template-columns:repeat(4,1fr);gap:12px;margin-bottom:14px}
.grid2{display:grid;grid-template-columns:1fr 1fr;gap:14px;margin-bottom:14px}
.card{background:var(--surf);border:1px solid var(--line);border-radius:10px;padding:15px 16px;box-shadow:var(--shadow)}
.card-h{display:flex;justify-content:space-between;align-items:center;font-size:12px;color:var(--muted);font-weight:500}
.kpi{font-size:28px;font-weight:700;letter-spacing:-.02em;margin:8px 0 6px;font-variant-numeric:tabular-nums}
.kpi small{font-size:13px;font-weight:500;color:var(--muted)}
.meter{position:relative;height:6px;background:var(--bg);border-radius:4px;overflow:hidden;margin:8px 0 6px;border:1px solid var(--line)}
.meter-fill{height:100%;width:0%;background:var(--ok);transition:width .2s}
.meter-mk{position:absolute;top:0;bottom:0;width:2px;background:var(--txt);opacity:.55}
.hint{font-size:11.5px;color:var(--muted);margin:3px 0 0}
.fgrid{display:grid;grid-template-columns:repeat(5,1fr);gap:10px;margin-top:10px}
.fbox{background:var(--surf2);border:1px solid var(--line);border-radius:8px;padding:10px}
.fbox.on{background:var(--err-bg);border-color:var(--err-bd)}
.fbox-top{display:flex;justify-content:space-between;align-items:center;font-size:11.5px;margin-bottom:6px}
.fbar{height:6px;background:var(--bg);border-radius:4px;overflow:hidden;margin:5px 0;border:1px solid var(--line)}
.fbar-fill{height:100%;width:0%;background:var(--accent)}
.fbox.on .fbar-fill{background:var(--err)}
.chart-hdr{display:flex;justify-content:space-between;align-items:center;gap:8px;flex-wrap:wrap;margin-bottom:8px}
.chart-hdr h2{font-size:14px;font-weight:650;margin:0}
.legend{display:flex;gap:12px;font-size:11.5px;color:var(--muted);flex-wrap:wrap}
.lg{display:inline-block;width:10px;height:3px;vertical-align:middle;margin-right:4px}
svg.chart{width:100%;height:185px;display:block;background:var(--chart-bg);border:1px solid var(--line);border-radius:7px}
.btn-row{display:flex;gap:8px;flex-wrap:wrap;margin-top:10px}
.sim-grid{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;margin-top:10px}
.tbl-wrap{overflow-x:auto}
.scroll{max-height:260px;overflow:auto;border:1px solid var(--line);border-radius:7px}
table{border-collapse:collapse;width:100%;font-size:12.5px}
th,td{padding:8px 10px;border-bottom:1px solid var(--line);text-align:left;vertical-align:top}
th{background:var(--surf2);color:var(--muted);font-weight:600;font-size:11.5px;position:sticky;top:0}
tr:last-child td{border-bottom:0}
.fgrid-form{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin-top:10px}
.field{display:flex;flex-direction:column;gap:4px}
.field label{font-size:11.5px;color:var(--muted);font-weight:500}
.field input{background:var(--surf2);border:1px solid var(--line2);color:var(--txt);border-radius:6px;padding:8px 10px;font:13px inherit}
.field input:focus{outline:2px solid var(--accent);border-color:transparent}
.chk{display:flex;align-items:center;gap:8px;font-size:13px;padding-top:6px}
.offline{opacity:.55}
.mob-nav{display:none}
@media(max-width:920px){
  .side{display:none}
  .mob-brand{display:inline-flex}
  .topbar{padding:10px 14px}
  .wrap{padding:14px 14px 82px}
  .grid4{grid-template-columns:1fr 1fr}
  .grid2,.fgrid-form{grid-template-columns:1fr}
  .fgrid{grid-template-columns:repeat(2,1fr)}
  .mob-nav{display:grid;grid-template-columns:repeat(5,1fr);position:fixed;bottom:0;left:0;right:0;background:var(--surf);border-top:1px solid var(--line);z-index:20;padding:4px 2px}
  .mob-btn{background:transparent;border:0;color:var(--muted);padding:7px 2px;font:500 10.5px inherit;display:flex;flex-direction:column;align-items:center;gap:2px;cursor:pointer}
  .mob-btn.active{color:var(--accent);font-weight:700}
}
@media(max-width:520px){
  .grid4,.sim-grid{grid-template-columns:1fr 1fr}
  .kpi{font-size:24px}
  .st-main{font-size:19px}
}
</style></head><body>
<div class="shell">
  <aside class="side">
    <div>
      <div class="brand">
        <div class="brand-name"><span class="dot" id="sideDot"></span>RimbaNet</div>
        <div class="brand-sub">Gateway Pemantauan Kebakaran</div>
      </div>
      <nav class="nav" aria-label="Menu Utama">
        <button class="nav-btn active" data-tab="dash" onclick="openTab('dash')"><span class="nav-ic">▪</span>Dashboard</button>
        <button class="nav-btn" data-tab="charts" onclick="openTab('charts')"><span class="nav-ic">▪</span>Sensor & Grafik</button>
        <button class="nav-btn" data-tab="ctrl" onclick="openTab('ctrl')"><span class="nav-ic">▪</span>Kendali & Uji</button>
        <button class="nav-btn" data-tab="logs" onclick="openTab('logs')"><span class="nav-ic">▪</span>Riwayat & Diagnostik</button>
        <button class="nav-btn" data-tab="cfg" onclick="openTab('cfg')"><span class="nav-ic">▪</span>Pengaturan</button>
      </nav>
    </div>
    <div class="side-foot">
      <button class="btn" id="themeBtnSide" onclick="toggleTheme()">Mode Gelap</button>
      <div id="sideInfo">Menghubungkan ke Gateway...</div>
    </div>
  </aside>

  <div class="content">
    <header class="topbar">
      <div class="top-left">
        <span class="mob-brand"><span class="dot" id="mobDot"></span>RimbaNet</span>
        <span class="badge" id="pillConn">Menghubungkan...</span>
        <span class="badge" id="pillNet">AP: —</span>
        <span class="badge" id="pillTg">Telegram: —</span>
      </div>
      <div class="top-right">
        <button class="btn" id="btnProfile" onclick="sendCmd('P')">Profil: —</button>
        <span class="badge" id="pillMode">Mode: —</span>
        <button class="btn warn" id="btnQuickMute" onclick="sendCmd('U')">Mute Buzzer</button>
        <button class="btn" id="themeBtnTop" onclick="toggleTheme()">Gelap</button>
      </div>
    </header>

    <div class="wrap">
      <section class="status-bar" id="hero" data-state="MENUNGGU">
        <div>
          <div class="hint" id="identity">Menunggu identitas node...</div>
          <div class="st-main" id="status">MENUNGGU DATA</div>
          <div class="st-sub" id="reason">Pastikan perangkat terhubung ke jaringan Gateway.</div>
          <div class="chips">
            <span class="chip" id="hcTS">Hyst Suhu Siaga</span>
            <span class="chip" id="hcTB">Hyst Suhu Bahaya</span>
            <span class="chip" id="hcMS">Hyst MQ Siaga</span>
            <span class="chip" id="hcMB">Hyst MQ Bahaya</span>
            <span class="chip" id="hcFL">Api 5-Ch</span>
          </div>
        </div>
        <div style="text-align:right">
          <div class="badge" id="updated">Usia data: —</div>
          <div class="hint" id="heroMeta" style="margin-top:6px">Uptime: —</div>
        </div>
      </section>

      <div class="notice" id="warnBanner" hidden></div>
      <div class="notice" id="solarBanner" hidden><b>Indikasi Interferensi IR Matahari:</b> 5/5 kanal sensor api aktif tanpa kenaikan asap MQ-2 atau suhu pembakaran. Status ditahan di SIAGA (Profil OPERASIONAL).</div>
      <div class="notice err" id="bodBanner" hidden>Gateway baru mengalami reset <b>BROWNOUT (BOD)</b>. Periksa kestabilan catu daya 5 V / kapasitor penyangga.</div>
      <div class="notice ok" id="toast" hidden></div>

      <!-- TAB 1: DASHBOARD -->
      <section class="pane active" id="pane-dash">
        <div class="page-hdr"><div><h1>Ringkasan Kondisi</h1><p>Pembacaan waktu nyata dari Node Sensor (PCB 2) melalui ESP-NOW</p></div></div>
        <div class="grid4" id="readings">
          <article class="card">
            <div class="card-h"><span>Suhu Udara</span><span id="tLvl">—</span></div>
            <div class="kpi"><b id="temperature">—</b> <small>°C</small></div>
            <div class="meter"><div class="meter-fill" id="tBar"></div><div class="meter-mk" id="tMarkS"></div><div class="meter-mk" id="tMarkB"></div></div>
            <div class="hint" id="temperatureHint">DHT22 · 2,5 detik</div>
          </article>
          <article class="card">
            <div class="card-h"><span>Kelembapan</span><span>DHT22</span></div>
            <div class="kpi"><b id="humidity">—</b> <small>% RH</small></div>
            <div class="meter"><div class="meter-fill" id="rhBar" style="background:var(--info)"></div></div>
            <div class="hint">Kondisi udara sekitar</div>
          </article>
          <article class="card">
            <div class="card-h"><span>Asap / Gas MQ-2</span><span id="mqLvl">—</span></div>
            <div class="kpi"><b id="mq">—</b> <small>ADC</small></div>
            <div class="meter"><div class="meter-fill" id="mqBar"></div><div class="meter-mk" id="mqMarkS"></div><div class="meter-mk" id="mqMarkB"></div></div>
            <div class="hint" id="mqHint">Menunggu MQ-2</div>
          </article>
          <article class="card">
            <div class="card-h"><span>Sensor Api 5-Ch</span><span id="flameLvl">—</span></div>
            <div class="kpi" id="flame" style="font-size:21px">—</div>
            <div class="hint" id="flameHint">D1–D5 digital + A1–A5</div>
            <div class="hint" id="wsnQuick">WSN: —</div>
          </article>
        </div>

        <article class="card" style="margin-bottom:14px">
          <div class="chart-hdr">
            <h2>Peta Zona Api 5-Channel</h2>
            <span class="badge" id="flameZoneBadge">Zona Dominan: —</span>
          </div>
          <div class="fgrid" id="flameChannels"></div>
        </article>

        <div class="grid2">
          <article class="card">
            <div class="chart-hdr"><h2>Grafik Cepat Suhu (°C)</h2><span class="hint" id="tRangeQuick">—</span></div>
            <svg class="chart" id="svgTempQuick" viewBox="0 0 500 165" style="height:155px"></svg>
          </article>
          <article class="card">
            <div class="chart-hdr"><h2>Grafik Cepat MQ-2 (Raw vs EMA)</h2><span class="hint">0–4095 ADC</span></div>
            <svg class="chart" id="svgMqQuick" viewBox="0 0 500 165" style="height:155px"></svg>
          </article>
        </div>
      </section>

      <!-- TAB 2: SENSOR & GRAFIK -->
      <section class="pane" id="pane-charts">
        <div class="page-hdr"><div><h1>Grafik Sensor & Tautan Nirkabel</h1><p>120 sampel terakhir lengkap dengan pita ambang SIAGA dan BAHAYA</p></div></div>
        <div class="grid2">
          <article class="card">
            <div class="chart-hdr">
              <h2>Suhu DHT22 & Tingkatan Ambang</h2>
              <div class="legend"><span><i class="lg" style="background:var(--ok)"></i>Suhu</span><span><i class="lg" style="background:var(--warn)"></i>Siaga</span><span><i class="lg" style="background:var(--err)"></i>Bahaya</span></div>
            </div>
            <svg class="chart" id="svgTemp" viewBox="0 0 500 185"></svg>
          </article>
          <article class="card">
            <div class="chart-hdr">
              <h2>MQ-2: Raw vs Filter EMA (IIR Orde-1)</h2>
              <div class="legend"><span><i class="lg" style="background:var(--muted)"></i>Raw</span><span><i class="lg" style="background:var(--warn)"></i>EMA</span><span><i class="lg" style="background:var(--err)"></i>Bahaya</span></div>
            </div>
            <svg class="chart" id="svgMq" viewBox="0 0 500 185"></svg>
          </article>
        </div>
        <article class="card">
          <div class="chart-hdr">
            <h2>Kualitas Tautan WSN ESP-NOW (RSSI & RTT)</h2>
            <div class="legend"><span><i class="lg" style="background:var(--info)"></i>RSSI (dBm)</span><span><i class="lg" style="background:#8b5cf6"></i>RTT (ms)</span><span id="wsnChartStat">PDR: —</span></div>
          </div>
          <svg class="chart" id="svgWsn" viewBox="0 0 1000 185"></svg>
        </article>
      </section>

      <!-- TAB 3: KENDALI & UJI -->
      <section class="pane" id="pane-ctrl">
        <div class="page-hdr"><div><h1>Kendali Jarak Jauh & Simulasi</h1><p>Kirim perintah ke Gateway atau uji transisi logika histeresis secara langsung</p></div></div>
        <div class="grid2">
          <article class="card">
            <h2 style="font-size:15px;margin:0 0 6px">Operasi Gateway & Aktuator</h2>
            <p class="hint">Perintah dieksekusi langsung melalui HTTP POST /api/command.</p>
            <div class="btn-row">
              <button class="btn pri" id="cmdA" onclick="sendCmd('A')">Mode ASLI (A)</button>
              <button class="btn" id="cmdP" onclick="sendCmd('P')">Ganti Profil: DEMO / OPERASIONAL (P)</button>
              <button class="btn warn" id="cmdU" onclick="sendCmd('U')">Mute / Unmute Buzzer (U)</button>
              <button class="btn" id="cmdV" onclick="sendCmd('V')">Tes LED 4s (V)</button>
              <button class="btn" id="cmdZ" onclick="sendCmd('Z')">Tes Buzzer 1s (Z)</button>
              <button class="btn pri" onclick="testTelegram()">Tes Kirim Telegram (T)</button>
            </div>
            <h2 style="font-size:15px;margin:18px 0 6px">Mode Testing & Kalibrasi Sensor (ESP-NOW)</h2>
            <div class="btn-row">
              <button class="btn" id="cmdD" onclick="sendCmd('D')">Testing DHT22 (D)</button>
              <button class="btn" id="cmdM" onclick="sendCmd('M')">Testing MQ-2 (M)</button>
              <button class="btn" id="cmdF" onclick="sendCmd('F')">Testing Api 5-Ch (F)</button>
              <button class="btn warn" id="cmdK" onclick="sendCmd('K')">Kalibrasi Baseline MQ 30s (K)</button>
            </div>
            <div class="btn-row">
              <button class="btn" onclick="sendCmd('L')">Polaritas Api LOW (L)</button>
              <button class="btn" onclick="sendCmd('H')">Polaritas Api HIGH (H)</button>
              <button class="btn" onclick="sendCmd('B')">Uji Tenang 5s (B)</button>
              <button class="btn" onclick="sendCmd('C')">Uji Pemicu 5s (C)</button>
              <button class="btn pri" onclick="sendCmd('W')">Simpan Polaritas NVS (W)</button>
            </div>
          </article>

          <article class="card">
            <h2 style="font-size:15px;margin:0 0 6px">Simulasi Uji Logika Kendali (Mode 0–8)</h2>
            <p class="hint">Uji deterministik transisi status, aktuator LED/buzzer, dan notifikasi Telegram.</p>
            <div class="sim-grid">
              <button class="btn" id="cmd0" onclick="sendCmd('0')">0 · Normal</button>
              <button class="btn warn" id="cmd1" onclick="sendCmd('1')">1 · Suhu Siaga</button>
              <button class="btn err" id="cmd2" onclick="sendCmd('2')">2 · Suhu Bahaya</button>
              <button class="btn warn" id="cmd3" onclick="sendCmd('3')">3 · MQ Siaga</button>
              <button class="btn err" id="cmd4" onclick="sendCmd('4')">4 · MQ Bahaya</button>
              <button class="btn err" id="cmd5" onclick="sendCmd('5')">5 · Api D3 Tengah</button>
              <button class="btn err" id="cmd6" onclick="sendCmd('6')">6 · Semua Bahaya</button>
              <button class="btn" id="cmd7" onclick="sendCmd('7')">7 · DHT Error</button>
              <button class="btn" id="cmd8" onclick="sendCmd('8')">8 · MQ Nol</button>
            </div>
            <p class="hint" style="margin-top:12px">Tekan <b>Mode ASLI (A)</b> setelah selesai agar Gateway kembali membaca sensor lapangan.</p>
          </article>
        </div>

        <article class="card" style="margin-top:14px">
          <div style="display:flex;justify-content:space-between;align-items:center;gap:8px;flex-wrap:wrap;margin-bottom:6px">
            <h2 style="font-size:15px;margin:0">Simulasi PWM LED Gateway (GPIO 17 Hijau &amp; GPIO 16 Merah)</h2>
            <span class="badge" id="pwmBadge">Mode: AUTO · H:0% · M:0%</span>
          </div>
          <p class="hint">Uji kendali Pulse Width Modulation (PWM 8-bit, 0–255) langsung pada LED fisik &amp; OLED Gateway.</p>
          <div class="btn-row" style="margin-bottom:10px">
            <button class="btn pri" id="pwm0" onclick="setLedPwm(0)">Otomatis FSM</button>
            <button class="btn" id="pwm1" onclick="setLedPwm(1)">Redup (20%)</button>
            <button class="btn" id="pwm2" onclick="setLedPwm(2)">Terang (100%)</button>
            <button class="btn" id="pwm3" onclick="setLedPwm(3)">Hijau Saja</button>
            <button class="btn err" id="pwm4" onclick="setLedPwm(4)">Merah Saja</button>
            <button class="btn warn" id="pwm5" onclick="setLedPwm(5)">Flip-Flop</button>
            <button class="btn" id="pwm6" onclick="setLedPwm(6)">Breathing / Fade</button>
            <button class="btn" id="pwm7" onclick="setLedPwm(7)">Cross-Fade H↔M</button>
            <button class="btn err" id="pwm8" onclick="setLedPwm(8)">Strobo Darurat</button>
          </div>
          <div class="grid2" style="gap:10px;align-items:end">
            <div>
              <label class="hint" style="display:flex;justify-content:space-between"><span>Duty Cycle LED Hijau (GPIO 17)</span><b id="pwmGVal">50% (128)</b></label>
              <input type="range" id="pwmGSlider" min="0" max="255" value="128" style="width:100%" oninput="updPwmSlider()">
            </div>
            <div>
              <label class="hint" style="display:flex;justify-content:space-between"><span>Duty Cycle LED Merah (GPIO 16)</span><b id="pwmRVal">50% (128)</b></label>
              <input type="range" id="pwmRSlider" min="0" max="255" value="128" style="width:100%" oninput="updPwmSlider()">
            </div>
          </div>
          <div class="btn-row" style="margin-top:8px">
            <button class="btn pri" id="pwm9" onclick="applyManualPwm()">Terapkan Duty Manual (0–100%)</button>
          </div>
        </article>
      </section>

      <!-- TAB 4: RIWAYAT & DIAGNOSTIK -->
      <section class="pane" id="pane-logs">
        <div class="page-hdr">
          <div><h1>Riwayat Kejadian & Diagnostik</h1><p id="count">0 sampel tersimpan di browser (maks 600 sampel)</p></div>
          <button class="btn pri" id="download" disabled>Unduh CSV Lengkap</button>
        </div>
        <div class="grid2">
          <article class="card">
            <div class="chart-hdr"><h2>Riwayat Perubahan Status</h2></div>
            <div class="scroll"><table><thead><tr><th>Waktu</th><th>Status</th><th>Keterangan</th></tr></thead><tbody id="eventsBody"><tr><td colspan="3">Menunggu data...</td></tr></tbody></table></div>
          </article>
          <article class="card">
            <div class="chart-hdr"><h2>Log Bot Telegram</h2><span class="badge" id="tgStatBadge">OK 0 / Gagal 0</span></div>
            <p class="hint" id="tgErrHint" style="margin-bottom:8px">Status terakhir: —</p>
            <div class="scroll"><table><thead><tr><th>Uptime</th><th>Status</th><th>HTTP</th><th>Latensi</th><th>Ket</th></tr></thead><tbody id="tgLogsBody"><tr><td colspan="5">Belum ada pengiriman.</td></tr></tbody></table></div>
            <div class="chart-hdr" style="margin-top:12px"><h2>Jeda Antar-Pengguna (Broadcast Multi-Akun)</h2><span class="badge" id="tgMultiBadge">0 akun</span></div>
            <div class="scroll" style="max-height:150px"><table><thead><tr><th>Akun</th><th>Chat ID</th><th>HTTP</th><th>Latensi</th><th>Jeda vs Akun 1</th></tr></thead><tbody id="tgMultiBody"><tr><td colspan="5">Belum ada uji multi-akun.</td></tr></tbody></table></div>
          </article>
        </div>
        <article class="card">
          <div class="chart-hdr"><h2>Diagnostik Perangkat Keras, WSN & Daya</h2></div>
          <div class="tbl-wrap"><table><tbody>
            <tr><td>Link ESP-NOW</td><td id="espnowLink">—</td><td>Jaringan AP / STA</td><td id="network">—</td></tr>
            <tr><td>RTT / PDR ESP-NOW</td><td id="espnowPerf">—</td><td>Reset Reason Gateway</td><td id="resetReason">—</td></tr>
            <tr><td>ACK Hardware Sensor</td><td id="sensorAck">—</td><td>Tegangan Suplai (ADC)</td><td id="supplyVolt">—</td></tr>
            <tr><td>DHT22 / MQ-2</td><td id="health">—</td><td>Buzzer / Polaritas</td><td id="buzzer">—</td></tr>
            <tr><td>Uptime / Boot ID</td><td id="uptime" colspan="3">—</td></tr>
          </tbody></table></div>
        </article>
      </section>

      <!-- TAB 5: PENGATURAN -->
      <section class="pane" id="pane-cfg">
        <div class="page-hdr"><div><h1>Pengaturan Jaringan, Telegram & Ambang</h1><p>Seluruh perubahan disimpan permanen ke memori NVS ESP32</p></div></div>
        <div class="grid2">
          <article class="card">
            <h2 style="font-size:15px;margin:0 0 6px">Wi-Fi Internet (STA) & Bot Telegram</h2>
            <form id="netForm" onsubmit="saveNetTg(event)">
              <div class="fgrid-form">
                <div class="field"><label>SSID Router / Hotspot HP</label><input id="fSsid" placeholder="Nama Wi-Fi internet"></div>
                <div class="field"><label>Password Wi-Fi (kosongkan jika tetap)</label><input id="fPass" type="password" placeholder="••••••••"></div>
                <div class="field"><label>Bot Token (@BotFather)</label><input id="fTok" type="password" placeholder="123456:ABC-DEF..."></div>
                <div class="field"><label>Chat ID Telegram (maks 5 akun, pisah koma)</label><input id="fChat" placeholder="111111,222222,333333,444444,555555"></div>
                <div class="field"><label>Cooldown Anti-Spam (detik, min 5)</label><input id="fCd" type="number" min="5" max="600" value="15"></div>
                <div class="field"><label>Notifikasi Otomatis</label><label class="chk"><input id="fTgEn" type="checkbox"> Aktifkan kirim ke Telegram</label></div>
              </div>
              <div class="btn-row">
                <button class="btn pri" type="submit">Simpan & Hubungkan</button>
                <button class="btn" type="button" onclick="testTelegram()">Tes Kirim Telegram</button>
                <button class="btn warn" type="button" onclick="testTelegram5()">Uji Broadcast 5x (5 Akun)</button>
                <button class="btn err" type="button" onclick="clearRouter()">Hapus Router (AP Saja)</button>
              </div>
            </form>
          </article>

          <article class="card">
            <h2 style="font-size:15px;margin:0 0 6px">Ambang Batas Histeresis</h2>
            <form id="thrForm" onsubmit="saveThresholds(event)">
              <div class="fgrid-form">
                <div class="field"><label>Suhu SIAGA ON (°C)</label><input id="tSon" type="number" step="0.5"></div>
                <div class="field"><label>Suhu SIAGA OFF (°C)</label><input id="tSoff" type="number" step="0.5"></div>
                <div class="field"><label>Suhu BAHAYA ON (°C)</label><input id="tBon" type="number" step="0.5"></div>
                <div class="field"><label>Suhu BAHAYA OFF (°C)</label><input id="tBoff" type="number" step="0.5"></div>
                <div class="field"><label>MQ SIAGA ON (ADC)</label><input id="mSon" type="number" step="10"></div>
                <div class="field"><label>MQ SIAGA OFF (ADC)</label><input id="mSoff" type="number" step="10"></div>
                <div class="field"><label>MQ BAHAYA ON (ADC)</label><input id="mBon" type="number" step="10"></div>
                <div class="field"><label>MQ BAHAYA OFF (ADC)</label><input id="mBoff" type="number" step="10"></div>
                <div class="field"><label>Konfirmasi Api Anti-Kilat (ms, 0=Instan)</label><input id="fConf" type="number" min="0" max="5000" step="250" value="1500"></div>
              </div>
              <div class="btn-row">
                <button class="btn pri" type="submit">Simpan Ambang</button>
                <button class="btn warn" type="button" onclick="resetThresholds()">Reset Default</button>
              </div>
            </form>
          </article>
        </div>
      </section>
    </div>
  </div>
</div>

<nav class="mob-nav" aria-label="Menu Mobile">
  <button class="mob-btn active" data-tab="dash" onclick="openTab('dash')"><span>▪</span><span>Dashboard</span></button>
  <button class="mob-btn" data-tab="charts" onclick="openTab('charts')"><span>▪</span><span>Grafik</span></button>
  <button class="mob-btn" data-tab="ctrl" onclick="openTab('ctrl')"><span>▪</span><span>Kendali</span></button>
  <button class="mob-btn" data-tab="logs" onclick="openTab('logs')"><span>▪</span><span>Riwayat</span></button>
  <button class="mob-btn" data-tab="cfg" onclick="openTab('cfg')"><span>▪</span><span>Setelan</span></button>
</nav>

<script>
'use strict';
const $=id=>document.getElementById(id), samples=[], trend=[];
const CH_LABELS=['D1 Kiri Jauh','D2 Kiri','D3 Tengah','D4 Kanan','D5 Kanan Jauh'];
let lastOK=0,lastState='',chartSession='',formSeeded=false;
const finite=x=>typeof x==='number'&&Number.isFinite(x);
const show=(id,x)=>{const el=$(id);if(el)el.textContent=x;};

function applyTheme(t){
  document.documentElement.setAttribute('data-theme',t);
  try{localStorage.setItem('rimba_theme',t);}catch(e){}
  const isD=t==='dark';
  show('themeBtnSide',isD?'Mode Terang':'Mode Gelap');
  show('themeBtnTop',isD?'Terang':'Gelap');
}
function toggleTheme(){applyTheme(document.documentElement.getAttribute('data-theme')==='dark'?'light':'dark');}
try{const saved=localStorage.getItem('rimba_theme');if(saved==='dark'||saved==='light')applyTheme(saved);}catch(e){}

function toast(msg,isErr){const el=$('toast');el.textContent=msg;el.className='notice '+(isErr?'err':'ok');el.hidden=false;clearTimeout(el._t);el._t=setTimeout(()=>el.hidden=true,4500);}
function openTab(name){
  document.querySelectorAll('.nav-btn,.mob-btn').forEach(b=>b.classList.toggle('active',b.dataset.tab===name));
  document.querySelectorAll('.pane').forEach(p=>p.classList.toggle('active',p.id==='pane-'+name));
}
function fmtUptime(ms){const s=Math.floor((ms||0)/1000);return Math.floor(s/3600)+'j '+Math.floor(s/60)%60+'m '+s%60+'d';}

function drawTierChart(svgId,W,H,yMin,yMax,siaga,bahaya,series){
  const svg=$(svgId);if(!svg)return;
  const padL=36,padR=8,padT=8,padB=16,pw=W-padL-padR,ph=H-padT-padB;
  const yOf=v=>padT+ph-((Math.max(yMin,Math.min(yMax,v))-yMin)/(yMax-yMin))*ph;
  const yS=yOf(siaga),yB=yOf(bahaya),yTop=padT,yBot=padT+ph;
  let out='';
  out+=`<rect x="${padL}" y="${yTop}" width="${pw}" height="${Math.max(0,yB-yTop)}" fill="rgba(185,28,28,0.09)"/>`;
  out+=`<rect x="${padL}" y="${yB}" width="${pw}" height="${Math.max(0,yS-yB)}" fill="rgba(180,83,9,0.08)"/>`;
  out+=`<rect x="${padL}" y="${yS}" width="${pw}" height="${Math.max(0,yBot-yS)}" fill="rgba(21,128,61,0.05)"/>`;
  [yMin,(yMin+yMax)/2,yMax].forEach(v=>{const y=yOf(v).toFixed(1);out+=`<line x1="${padL}" y1="${y}" x2="${W-padR}" y2="${y}" stroke="var(--grid)" stroke-width="1"/><text x="${padL-4}" y="${(+y+3).toFixed(1)}" text-anchor="end" fill="var(--muted)" font-size="10">${Math.round(v)}</text>`;});
  out+=`<line x1="${padL}" y1="${yS.toFixed(1)}" x2="${W-padR}" y2="${yS.toFixed(1)}" stroke="var(--warn)" stroke-dasharray="4,3" stroke-width="1.2"/>`;
  out+=`<line x1="${padL}" y1="${yB.toFixed(1)}" x2="${W-padR}" y2="${yB.toFixed(1)}" stroke="var(--err)" stroke-dasharray="4,3" stroke-width="1.2"/>`;
  series.forEach(s=>{
    const pts=s.vals.map((v,i)=>finite(v)?`${(padL+(i*pw/119)).toFixed(1)},${yOf(v).toFixed(1)}`:null).filter(Boolean).join(' ');
    if(pts)out+=`<polyline points="${pts}" fill="none" stroke="${s.color}" stroke-width="${s.w||2}" ${s.dash?'stroke-dasharray="'+s.dash+'"':''}/>`;
  });
  svg.innerHTML=out;
}

function drawWsnChart(d){
  const svg=$('svgWsn');if(!svg)return;
  const W=1000,H=185,padL=42,padR=42,padT=10,padB=16,pw=W-padL-padR,ph=H-padT-padB;
  const yRssi=v=>padT+ph-((Math.max(-100,Math.min(-30,v))+100)/70)*ph;
  const yRtt=v=>padT+ph-(Math.max(0,Math.min(50,v))/50)*ph;
  const yOpt=yRssi(-82);
  let out=`<rect x="${padL}" y="${padT}" width="${pw}" height="${Math.max(0,yOpt-padT)}" fill="rgba(3,105,161,0.06)"/>`;
  out+=`<rect x="${padL}" y="${yOpt}" width="${pw}" height="${Math.max(0,padT+ph-yOpt)}" fill="rgba(185,28,28,0.07)"/>`;
  [-30,-65,-100].forEach(v=>{const y=yRssi(v).toFixed(1);out+=`<line x1="${padL}" y1="${y}" x2="${W-padR}" y2="${y}" stroke="var(--grid)"/><text x="${padL-4}" y="${(+y+3).toFixed(1)}" text-anchor="end" fill="var(--info)" font-size="10">${v}</text>`;});
  [0,25,50].forEach(v=>{const y=yRtt(v).toFixed(1);out+=`<text x="${W-padR+4}" y="${(+y+3).toFixed(1)}" fill="#8b5cf6" font-size="10">${v}ms</text>`;});
  const pRssi=trend.map((x,i)=>finite(x.espnow_rssi)&&x.espnow_rssi<0?`${(padL+i*pw/119).toFixed(1)},${yRssi(x.espnow_rssi).toFixed(1)}`:null).filter(Boolean).join(' ');
  const pRtt=trend.map((x,i)=>finite(x.espnow_rtt_ms)&&x.espnow_rtt_ms>=0?`${(padL+i*pw/119).toFixed(1)},${yRtt(x.espnow_rtt_ms).toFixed(1)}`:null).filter(Boolean).join(' ');
  if(pRssi)out+=`<polyline points="${pRssi}" fill="none" stroke="var(--info)" stroke-width="2"/>`;
  if(pRtt)out+=`<polyline points="${pRtt}" fill="none" stroke="#8b5cf6" stroke-width="1.8" stroke-dasharray="4,2"/>`;
  svg.innerHTML=out;
  show('wsnChartStat',`RSSI: ${d.espnow_rssi??'—'} dBm · RTT: ${finite(d.espnow_rtt_ms)&&d.espnow_rtt_ms>=0?d.espnow_rtt_ms.toFixed(2)+' ms':'—'} · PDR: ${finite(d.espnow_pdr_pct)?d.espnow_pdr_pct.toFixed(1)+'%':'—'}`);
}

function addEventRow(st,rsn){
  const tb=$('eventsBody');
  if(!lastState)tb.replaceChildren();
  const tr=document.createElement('tr');
  tr.innerHTML=`<td>${new Date().toLocaleTimeString('id-ID')}</td><td><b>${st}</b></td><td>${rsn}</td>`;
  tb.prepend(tr);
  while(tb.children.length>35)tb.lastChild.remove();
}

function renderFlameChannels(d){
  const box=$('flameChannels'),hasA=Array.isArray(d.flame_a)&&d.flame_a.length===5;
  show('flameZoneBadge','Zona Dominan: '+(d.flame_zone_label||'TIDAK ADA'));
  if(!hasA){box.replaceChildren();return;}
  const actM=d.flame_d_active_mask||0,rawM=d.flame_d_raw_mask||0;
  const nodes=[];
  for(let i=0;i<5;i++){
    const act=((actM>>i)&1)===1,raw=((rawM>>i)&1)===1,adc=d.flame_a[i]||0;
    const pct=Math.max(0,Math.min(100,Math.round(adc*100/4095)));
    const el=document.createElement('div');el.className='fbox'+(act?' on':'');
    el.innerHTML=`<div class="fbox-top"><strong>${CH_LABELS[i]}</strong><span class="badge ${act?'err':''}" style="padding:1px 6px;font-size:10px">${act?'AKTIF':(raw?'PULSA':'TENANG')}</span></div><div class="fbar"><div class="fbar-fill" style="width:${pct}%"></div></div><div class="hint">A${i+1}: <b>${adc}</b> (${pct}%)</div>`;
    nodes.push(el);
  }
  box.replaceChildren(...nodes);
}

function render(d){
  if(!d||typeof d.status!=='string')return;
  lastOK=Date.now();
  const sess=d.boot_id+'|'+d.mode;
  if(sess!==chartSession){trend.length=0;chartSession=sess;}
  const key=d.boot_id+'|'+d.mode+'|'+d.status+'|'+d.reason;
  if(key!==lastState){addEventRow(d.status,d.reason||'—');lastState=key;}

  const fa=Array.isArray(d.flame_a)&&d.flame_a.length===5?d.flame_a:[null,null,null,null,null];
  samples.push({...d,received_at:new Date().toISOString(),flame_a1:fa[0],flame_a2:fa[1],flame_a3:fa[2],flame_a4:fa[3],flame_a5:fa[4]});
  if(samples.length>600)samples.shift();
  trend.push(d);if(trend.length>120)trend.shift();

  ['sideDot','mobDot'].forEach(id=>{const el=$(id);if(el)el.style.background='var(--ok)';});
  $('pillConn').className='badge ok';show('pillConn','Live · 1 dtk');
  $('readings').classList.remove('offline');
  $('pillNet').className='badge '+(d.router_connected?'ok':'info');
  show('pillNet',d.router_connected?`STA: ${d.router_ip}`:`AP: ${d.ap_ip||'192.168.4.1'}`);

  const tgPill=$('pillTg');
  if(!d.tg_configured){tgPill.className='badge';show('pillTg','TG: Belum diset');}
  else if(!d.tg_enabled){tgPill.className='badge warn';show('pillTg','TG: Nonaktif');}
  else if(d.tg_sent_ok>0&&d.tg_last_ok){tgPill.className='badge ok';show('pillTg',`TG: OK (${d.tg_last_latency_ms} ms)`);}
  else if(d.tg_sent_fail>0&&!d.tg_last_ok){tgPill.className='badge err';show('pillTg','TG: Gagal');}
  else{tgPill.className='badge warn';show('pillTg',d.router_connected?'TG: Siap':'TG: Tunggu Wi-Fi');}

  show('pillMode',(d.simulation?'SIMULASI ':d.testing?'TESTING ':'ASLI ')+d.mode);
  const prof=d.op_profile||'OPERASIONAL';
  show('btnProfile','Profil: '+prof);
  $('btnProfile').className='btn '+(prof==='OPERASIONAL'?'pri':'warn');
  show('cmdP','Ganti Profil (Saat ini: '+prof+')');
  $('btnQuickMute').textContent=d.buzzer_muted?'Unmute Buzzer':'Mute Buzzer';
  $('btnQuickMute').className='btn '+(d.buzzer_muted?'err':'warn');
  show('sideInfo',`${prof} · ${d.router_connected?d.router_ip:d.ap_ip||'192.168.4.1'}`);

  $('hero').dataset.state=d.status;
  show('identity',`${d.node||'NODE'} · Kanal Ch${d.espnow_channel||1} · Profil ${prof}`);
  show('status',d.status);show('reason',d.reason||'—');
  show('updated','Diperbarui '+new Date().toLocaleTimeString('id-ID'));
  show('heroMeta',`Uptime: ${fmtUptime(d.uptime_ms)} · Reset: ${d.gw_reset_reason||'—'}`);
  $('hcTS').className='chip'+(d.temperature_warning?' warn':'');
  $('hcTB').className='chip'+(d.temperature_danger?' err':'');
  $('hcMS').className='chip'+(d.mq_warning?' warn':'');
  $('hcMB').className='chip'+(d.mq_danger?' err':'');
  $('hcFL').className='chip'+(d.flame?' err':(d.flame_count>0?' warn':''));

  const warnMsg=d.simulation?'MODE SIMULASI AKTIF: data buatan untuk uji logika kendali.':d.testing?'MODE TESTING AKTIF: alarm otomatis dinonaktifkan sementara.':(prof==='DEMO'?'PROFIL DEMO AKTIF: 1 sensor tunggal cukup memicu BAHAYA (cocok uji korek/lab).':'');
  $('warnBanner').hidden=!warnMsg;show('warnBanner',warnMsg);
  $('solarBanner').hidden=!d.solar_suspect;
  $('bodBanner').hidden=!d.gw_was_brownout;

  const tS=finite(d.temperature_warning_on)?d.temperature_warning_on:45,tB=finite(d.temperature_danger_on)?d.temperature_danger_on:50;
  const mS=finite(d.mq_warning_on)?d.mq_warning_on:1200,mB=finite(d.mq_danger_on)?d.mq_danger_on:1800;
  show('temperature',finite(d.temperature)?d.temperature.toFixed(1):'ERR');
  show('tLvl',d.temperature_danger?'BAHAYA':d.temperature_warning?'SIAGA':'NORMAL');
  $('tBar').style.width=(finite(d.temperature)?Math.max(0,Math.min(100,(d.temperature/70)*100)):0)+'%';
  $('tBar').style.background=d.temperature_danger?'var(--err)':d.temperature_warning?'var(--warn)':'var(--ok)';
  $('tMarkS').style.left=Math.min(98,(tS/70)*100)+'%';$('tMarkB').style.left=Math.min(98,(tB/70)*100)+'%';
  show('temperatureHint',`Siaga ≥${tS}/${d.temperature_warning_off??43}°C · Bahaya ≥${tB}/${d.temperature_danger_off??48}°C · ΔT ${finite(d.temp_rise_c)?(d.temp_rise_c>=0?'+':'')+d.temp_rise_c.toFixed(1):'0.0'}°C`);

  show('humidity',finite(d.humidity)?d.humidity.toFixed(1):'ERR');
  $('rhBar').style.width=(finite(d.humidity)?Math.max(0,Math.min(100,d.humidity)):0)+'%';

  const mqVal=finite(d.mq_filter)?d.mq_filter:(d.mq_adc??0);
  show('mq',mqVal);show('mqLvl',!d.mq_ready?'WARMUP':d.mq_danger?'BAHAYA':d.mq_warning?'SIAGA':'NORMAL');
  $('mqBar').style.width=Math.max(0,Math.min(100,(mqVal/4095)*100))+'%';
  $('mqBar').style.background=d.mq_danger?'var(--err)':d.mq_warning?'var(--warn)':'var(--ok)';
  $('mqMarkS').style.left=Math.min(98,(mS/4095)*100)+'%';$('mqMarkB').style.left=Math.min(98,(mB/4095)*100)+'%';
  show('mqHint',d.mq_ready?`Raw: ${d.mq_raw??mqVal} · ${d.mq_mv??0} mV · Siaga ≥${mS}`:`Pemanasan MQ-2: ${Math.ceil((d.mq_warmup_remaining_ms||0)/1000)} dtk`);

  show('flame',d.flame?(d.flame_zone_label||'TERDETEKSI'):d.solar_suspect?'IR MATAHARI':d.flame_pending?'KONFIRMASI':(d.flame_count>0?`${d.flame_count}/5 SIAGA`:'AMAN'));
  $('flame').style.color=d.flame?'var(--err)':(d.flame_pending||d.solar_suspect||d.flame_count>0)?'var(--warn)':'var(--ok)';
  show('flameLvl',d.flame?'BAHAYA':d.solar_suspect?'SOLAR IR':d.flame_pending?'TUNGGU':`${d.flame_count||0}/5`);
  show('flameHint',`Level ${d.flame_active_level||'HIGH'} · Hold ${(d.flame_hold_ms||2000)/1000}s · Anti-kilat ${(d.flame_confirm_ms??1500)}ms`);
  show('wsnQuick',`ESP-NOW: ${d.espnow_connected?'OK':'OFFLINE'} · ${d.espnow_rssi??'—'} dBm · PDR ${finite(d.espnow_pdr_pct)?d.espnow_pdr_pct.toFixed(1)+'%':'—'}`);

  renderFlameChannels(d);
  const tSeries=[{vals:trend.map(x=>x.temperature),color:'var(--ok)',w:2.2}];
  const mqSeries=[{vals:trend.map(x=>x.mq_raw),color:'var(--muted)',w:1.3,dash:'3,2'},{vals:trend.map(x=>x.mq_filter??x.mq_adc),color:'var(--warn)',w:2.2}];
  drawTierChart('svgTempQuick',500,165,15,70,tS,tB,tSeries);
  drawTierChart('svgMqQuick',500,165,0,4095,mS,mB,mqSeries);
  drawTierChart('svgTemp',500,185,15,70,tS,tB,tSeries);
  drawTierChart('svgMq',500,185,0,4095,mS,mB,mqSeries);
  show('tRangeQuick',`Siaga ${tS}°C · Bahaya ${tB}°C`);
  drawWsnChart(d);

  ['A','D','M','F','K','0','1','2','3','4','5','6','7','8'].forEach(k=>{const b=$('cmd'+k);if(b)b.classList.toggle('act',d.mode===k);});
  if(d.led_pwm_mode!==undefined){
    const pm=Number(d.led_pwm_mode)||0;
    const pg=Math.round(((Number(d.led_pwm_green)||0)/255)*100);
    const pr=Math.round(((Number(d.led_pwm_red)||0)/255)*100);
    show('pwmBadge',`Mode: ${d.led_pwm_name||'AUTO'} · H:${pg}% · M:${pr}%`);
    for(let i=0;i<=9;i++){const b=$('pwm'+i);if(b)b.classList.toggle('act',pm===i);}
  }

  show('espnowLink',`${d.espnow_connected?'TERHUBUNG':'OFFLINE'} · Ch${d.espnow_channel||1} · ${d.espnow_rssi??'—'} dBm · usia ${((d.espnow_age_ms||0)/1000).toFixed(1)}s`);
  show('espnowPerf',`${finite(d.espnow_rtt_ms)&&d.espnow_rtt_ms>=0?d.espnow_rtt_ms.toFixed(2)+' ms':'—'} · PDR ${finite(d.espnow_pdr_pct)?d.espnow_pdr_pct.toFixed(1)+'%':'—'} (${d.espnow_rx_unique||0}/${d.espnow_rx_expected||0})`);
  show('sensorAck',`OK ${d.sensor_tx_ok||0} / Gagal ${d.sensor_tx_fail||0} (seq ${d.sensor_seq||0})`);
  show('network',`AP ${d.ap_ip||'192.168.4.1'} · STA ${d.router_connected?d.router_ip:(d.router_ssid?d.router_ssid+' (menghubungkan)':'Tidak diset')}`);
  show('resetReason',d.gw_reset_reason||'—');
  show('supplyVolt',finite(d.supply_v)?d.supply_v.toFixed(2)+' V':'Slot siap (pin ADC belum disambung)');
  show('health',`${d.dht_ok?'DHT22 OK':'DHT22 ERR'} · ${d.mq_ready?'MQ-2 Siap':'MQ-2 Pemanasan'}`);
  show('buzzer',`${d.buzzer?'MENYALA':(d.buzzer_muted?'MUTE':'MATI')} · Polaritas ${d.flame_active_level||'HIGH'}`);
  show('uptime',`${fmtUptime(d.uptime_ms)} · Boot ${d.boot_id||'—'}`);

  show('tgStatBadge',`OK ${d.tg_sent_ok||0} / Gagal ${d.tg_sent_fail||0} · ${d.tg_reg_count||0} akun`);
  show('tgErrHint',d.tg_last_error?`Error terakhir: ${d.tg_last_error}`:`Uji #${d.tg_trial_seq||0} · Total batch: ${d.tg_last_total_ms||0} ms · E2E ${d.tg_last_e2e_ms||0} ms`);
  if(Array.isArray(d.tg_logs)&&d.tg_logs.length){
    $('tgLogsBody').innerHTML=d.tg_logs.map(l=>`<tr><td>${fmtUptime(l.uptime_ms)}</td><td><b>${l.status}</b></td><td>${l.http}</td><td>${l.latency_ms} ms</td><td style="color:${l.ok?'var(--ok)':'var(--err)'}">${l.note}</td></tr>`).join('');
  }
  show('tgMultiBadge',`${d.tg_reg_count||0} akun · Total ${d.tg_last_total_ms||0} ms`);
  if(Array.isArray(d.tg_recipients)&&d.tg_recipients.length){
    $('tgMultiBody').innerHTML=d.tg_recipients.map(r=>`<tr><td>#${r.idx}</td><td>${r.chat_id}</td><td>${r.http}</td><td>${r.latency_ms} ms</td><td style="color:${r.ok?'var(--ok)':'var(--err)'}">+${r.delta_ms} ms</td></tr>`).join('');
  }

  if(!formSeeded){
    formSeeded=true;
    $('fSsid').value=d.router_ssid||'';
    $('fChat').value=d.tg_chat_ids||'';
    $('fCd').value=d.tg_cooldown_s||15;
    $('fTgEn').checked=!!d.tg_enabled;
    $('tSon').value=tS;$('tSoff').value=d.temperature_warning_off??43;
    $('tBon').value=tB;$('tBoff').value=d.temperature_danger_off??48;
    $('mSon').value=mS;$('mSoff').value=d.mq_warning_off??1000;
    $('mBon').value=mB;$('mBoff').value=d.mq_danger_off??1600;
    $('fConf').value=d.flame_confirm_ms??1500;
  }

  show('count',samples.length+' sampel tersimpan di browser');
  $('download').disabled=false;
}

async function postForm(url,obj){
  const body=new URLSearchParams(obj);
  const res=await fetch(url,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body});
  const data=await res.json().catch(()=>({ok:res.ok,message:'HTTP '+res.status}));
  if(!res.ok||!data.ok)throw Error(data.message||'Gagal ('+res.status+')');
  return data;
}
async function sendCmd(c){try{const r=await postForm('/api/command',{cmd:c});toast(`Perintah [${c}] berhasil -> Mode ${r.mode}, Status ${r.status}`,false);pollOnce();}catch(e){toast('Gagal kirim perintah: '+e.message,true);}}
function updPwmSlider(){
  const g=Number($('pwmGSlider').value)||0,r=Number($('pwmRSlider').value)||0;
  show('pwmGVal',`${Math.round(g/255*100)}% (${g})`);
  show('pwmRVal',`${Math.round(r/255*100)}% (${r})`);
}
async function setLedPwm(m){
  try{
    const g=Number($('pwmGSlider').value)||255,rVal=Number($('pwmRSlider').value)||255;
    const res=await postForm('/api/led_pwm',{mode:String(m),green:String(g),red:String(rVal)});
    toast(`Simulasi PWM LED -> ${res.name} (H:${res.green}, M:${res.red})`,false);
    pollOnce();
  }catch(e){toast('Gagal ubah PWM LED: '+e.message,true);}
}
async function applyManualPwm(){await setLedPwm(9);}
async function testTelegram(){try{const r=await postForm('/api/telegram/test',{});toast(r.message||'Pesan uji Telegram dikirim ke antrean',false);}catch(e){toast('Gagal uji Telegram: '+e.message,true);}}
async function testTelegram5(){try{const r=await postForm('/api/telegram/test5',{});toast(r.message||'Uji broadcast 5x masuk antrean',false);}catch(e){toast('Gagal uji broadcast 5x: '+e.message,true);}}
async function saveNetTg(ev){
  ev.preventDefault();
  try{
    const payload={router_ssid:$('fSsid').value.trim(),tg_enabled:$('fTgEn').checked?'1':'0',tg_cooldown_s:$('fCd').value};
    if($('fPass').value)payload.router_pass=$('fPass').value;
    if($('fTok').value)payload.tg_token=$('fTok').value.trim();
    if($('fChat').value)payload.tg_chat_id=$('fChat').value.trim();
    const r=await postForm('/api/config',payload);
    $('fPass').value='';$('fTok').value='';
    toast(r.message||'Pengaturan tersimpan di NVS',false);
  }catch(e){toast('Gagal simpan pengaturan: '+e.message,true);}
}
async function clearRouter(){try{const r=await postForm('/api/config',{clear_router:'1'});$('fSsid').value='';toast(r.message,false);}catch(e){toast(e.message,true);}}
async function saveThresholds(ev){
  ev.preventDefault();
  try{
    const r=await postForm('/api/config',{t_siaga_on:$('tSon').value,t_siaga_off:$('tSoff').value,t_bahaya_on:$('tBon').value,t_bahaya_off:$('tBoff').value,mq_siaga_on:$('mSon').value,mq_siaga_off:$('mSoff').value,mq_bahaya_on:$('mBon').value,mq_bahaya_off:$('mBoff').value,flame_confirm_ms:$('fConf').value});
    toast(r.message,false);
  }catch(e){toast(e.message,true);}
}
async function resetThresholds(){try{const r=await postForm('/api/config',{reset_thresholds:'1'});formSeeded=false;toast(r.message,false);pollOnce();}catch(e){toast(e.message,true);}}

function stale(){
  const age=lastOK?Math.floor((Date.now()-lastOK)/1000):null;
  if(age===null||age>=5){
    ['sideDot','mobDot'].forEach(id=>{const el=$(id);if(el)el.style.background='var(--err)';});
    $('pillConn').className='badge err';show('pillConn','Terputus');
    $('readings').classList.add('offline');
    show('updated',age!==null?`Data terakhir ${age} dtk lalu`:'Belum terhubung');
  }
}
async function pollOnce(){
  const c=new AbortController(),t=setTimeout(()=>c.abort(),3000);
  try{const r=await fetch('/api/sensors',{cache:'no-store',signal:c.signal});if(!r.ok)throw Error('HTTP '+r.status);render(await r.json());}
  catch(e){stale();}finally{clearTimeout(t);}
}
async function loopPoll(){await pollOnce();setTimeout(loopPoll,1000);}

const csvFields=['received_at','node','op_profile','boot_id','uptime_ms','mode','status','reason','temperature','temp_rise_c','humidity','rh_drop_pct','mq_raw','mq_filter','mq_mv','mq_ready','temperature_warning','temperature_danger','mq_warning','mq_danger','flame','flame_count','solar_suspect','flame_zone_label','flame_d_raw_mask','flame_d_active_mask','flame_a1','flame_a2','flame_a3','flame_a4','flame_a5','buzzer','buzzer_muted','espnow_connected','espnow_rssi','espnow_rtt_ms','espnow_pdr_pct','sensor_seq','sensor_tx_ok','sensor_tx_fail','gw_reset_reason','supply_v','tg_last_latency_ms','tg_sent_ok','tg_sent_fail'];
const qCsv=x=>'"'+String(x??'').replaceAll('"','""')+'"';
$('download').addEventListener('click',()=>{
  const csv=[csvFields.join(','),...samples.map(d=>csvFields.map(k=>qCsv(d[k])).join(','))].join('\r\n');
  const url=URL.createObjectURL(new Blob(['\ufeff'+csv],{type:'text/csv;charset=utf-8'}));
  const a=document.createElement('a');a.href=url;a.download='rimbanet-data-'+Date.now()+'.csv';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);
});
setInterval(()=>{if(lastOK&&Date.now()-lastOK>=5000)stale();},1000);
loopPoll();
</script></body></html>)HTML";
