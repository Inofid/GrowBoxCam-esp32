#include "webui.h"
#include "config.h"
#include "settings.h"
#include "sensors.h"
#include "rtc.h"
#include "faults.h"
#include "light.h"
#include "pump.h"
#include "camera.h"
#include "camstream.h"

#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoOTA.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static WebServer server(80);

// Один параметр: заголовок + значение + кнопка, под ним ползунок во всю ширину.
// separator=false — не выводить <hr> после блока (для парных ползунков).
static String sliderRow(const char* id, const char* label, int minV, int maxV, int step,
                        float value, const char* unit = "", bool separator = true) {
  String s = "<div class='param'>";
  s += "<div class='head'><label for='" + String(id) + "'>" + String(label) + "</label>";
  s += "<output id='out_" + String(id) + "' data-unit='" + String(unit) + "'>" +
       String((long)value) + String(unit) + "</output>";
  s += "<button id='btn_" + String(id) + "' disabled onclick=\"send('" + String(id) + "')\">OK</button></div>";
  s += "<input type='range' id='" + String(id) + "' min='" + String(minV) +
       "' max='" + String(maxV) + "' step='" + String(step) +
       "' value='" + String((long)value) + "'>";
  s += "</div>";
  if (separator) s += "<hr>";
  return s;
}

// Ячейка выпадающего списка часов (рассвет/закат): значения from..to, подписи «Ч:00».
// Логика та же, что у ползунков: выбрал значение → нажал ОК → /set?id=value.
static String hourSelectCell(const char* id, const char* label, int fromHour, int toHour, int value) {
  String s = "<div class='cell'><label for='" + String(id) + "'>" + String(label) + "</label>";
  s += "<div class='ctl'><select id='" + String(id) + "'>";
  for (int h = fromHour; h <= toHour; h++) {
    s += "<option value='" + String(h) + "'";
    if (h == value) s += " selected";
    s += ">" + String(h) + ":00</option>";
  }
  s += "</select>";
  s += "<button id='btn_" + String(id) + "' disabled onclick=\"send('" + String(id) + "')\">OK</button>";
  s += "</div></div>";
  return s;
}

// Расшифровка кода ошибки последнего снимка (см. CameraDiag::error)
static String cameraErrorText(uint8_t code) {
  switch (code) {
    case 1: return "кадр не получен";
    case 2: return "нет памяти";
    case 3: return "очередь заполнена";
    case 4: return "нет Wi-Fi";
    case 5: return "POST не начат";
    case 6: return "очередь не создана";
    default: return "?";
  }
}

static String htmlPage() {
  Settings s = settingsGet();

  String p = "<!DOCTYPE html><html><head><meta charset='utf-8'>"
             "<meta name='viewport' content='width=device-width,initial-scale=1'>"
             "<title>Grow Box</title><style>"
             "body{font-family:sans-serif;max-width:680px;margin:auto;padding:12px}"
             "h2{margin:16px 0 8px;font-size:1.1em}"
             "table{width:100%;border-collapse:collapse}"
             "td{padding:4px 6px;vertical-align:middle}"
             "button{padding:6px 14px;margin-left:6px;font-size:1em}"
             "button:disabled{opacity:.45;cursor:not-allowed}"
             ".err{color:#b00;font-weight:bold}.ok{color:#080}"
             ".raw{color:#666;font-size:.9em}"
             ".param{display:block;margin:10px 0}"
             ".param .head{display:flex;align-items:center;justify-content:space-between;gap:8px}"
             ".param .head label{flex:1}"
             ".param .head output{font-weight:bold;min-width:60px;text-align:right}"
             ".param input[type=range]{width:calc(100% - 100px);margin-left:100px;margin-top:6px;touch-action:pan-y}"
             ".row2{display:grid;grid-template-columns:1fr 1fr;gap:10px}"
             ".cell{display:flex;flex-direction:column;gap:4px}"
             ".cell .ctl{display:flex;align-items:center;gap:6px}"
             ".cell select{flex:1;min-width:0;padding:6px 8px;font-size:1em}"
             "#stream_box{margin:8px 0}"
             "#stream_img{display:block;width:320px;max-width:100%;border:1px solid #ccc;"
             "border-radius:6px;background:#000}"
             "#sb{width:18px;height:18px;vertical-align:middle;margin:0 6px 0 0}"
             "hr{border:0;border-top:1px solid #ddd;margin:8px 0}"
             "</style></head><body>";

  p += "<h2>Текущее время</h2>";
  DateTime n;
  // Время берём из кэша основного цикла: веб-задача не должна обращаться к I2C,
  // иначе её запросы накладываются на опрос датчиков и дают битые чтения RTC.
  if (rtcSnapshot(n)) {
    char buf[24];
    snprintf(buf, sizeof(buf), "%02d.%02d.%04d %02d:%02d",
             n.day(), n.month(), n.year(), n.hour(), n.minute());
    p += "<p class='ok'>" + String(buf) + "</p>";
  } else {
    p += "<p class='err'>ERROR</p>";
  }

  if (faultMode) {
    p += "<p class='err'>АВАРИЙНЫЙ РЕЖИМ: " + faultDescription(faultFlags) + "</p>";
  }

  p += "<h2>Состояние системы</h2><table>";
  p += "<tr><td>Уровень яркости подсветки:</td><td>" + String(lightCurrent, 1) + " %</td></tr>";
  p += "<tr><td>Уровень насоса:</td><td>" + String(pumpLevel, 1) + " %</td></tr>";
  p += "<tr><td>Уровень влажности почвы:</td><td>" + String(sens.soilPercent, 1) + " % "
       "<span class='raw'>(raw: " + String(sens.soilRawInstant, 0) +
       ", фильтр: " + String(sens.soilRaw, 0) + ")</span></td></tr>";
  p += "<tr><td>Датчик бака:</td><td>" + String(sens.waterRaw, 0) +
       " <span class='raw'>(" + String(waterEmpty ? "ПУСТО" : "есть вода") + ")</span></td></tr>";
  p += "<tr><td>Фоторезистор (A1):</td><td>" + String(sens.lightRaw, 0) + "</td></tr>";
  p += "<tr><td>Поливов сегодня:</td><td>" + String(pumpWateringsToday()) +
       " из " + String(pumpWateringsLimit()) + "</td></tr>";
  p += "</table>";

  p += "<h2>Камера</h2>";
  p += "<p><label><input type='checkbox' id='sb' onchange=\"setFlag('sb',this.checked)\"";
  if (s.shotLightBoost) p += " checked";
  p += "> Подсветить снимки (подсветка 100% на время снимка)</label></p>";
  p += "<p><button id='btn_shot' onclick=\"snap()\">Сделать снимок</button>"
       "<button id='btn_stream_on' onclick=\"streamStart()\">Старт видео</button>"
       "<button id='btn_stream_off' onclick=\"streamStop()\" disabled>Стоп видео</button>"
       " <span id='shot_status' class='raw'></span></p>";
  p += "<div id='stream_box' style='display:none'>";
  p += "<img id='stream_img' alt='Видео с камеры'>";
  p += "<p class='raw'>Идёт видео (предпросмотр для настройки камеры). "
       "Снимки в это время не делаются — нажмите «Стоп видео».</p>";
  p += "</div>";

  p += "<h2>Настройки</h2>";
  p += sliderRow("lt", "Порог отключения подсветки:", 0, 32767, 100, s.lightThreshold);
  p += sliderRow("lh", "Гистерезис подсветки:", 0, 5000, 100, s.lightHysteresis);
  p += sliderRow("st", "Порог начала полива (почва):", 0, 32767, 100, s.soilThreshold);
  p += sliderRow("wt", "Порог «нет воды» (бак):", 0, 32767, 100, s.waterTankThreshold);
  p += sliderRow("wd", "Длительность полива:", 3, 30, 1, s.waterDuration, " сек");
  p += sliderRow("pm", "Максимальный напор насоса:", 10, 100, 1, s.pumpMaxPercent, " %");
  p += sliderRow("fd", "Скорость кулера (100 — 255):", 100, 255, 1, s.fanDuty);
  p += sliderRow("ci", "Интервал снимков:", 1, 60, 1, s.captureIntervalMin, " мин");
  // Рассвет и закат: выпадающие списки часов, по два в строке.
  // Логика прежняя: выбрал значение → ОК → /set?id=value.
  p += "<div class='param'><div class='row2'>";
  p += hourSelectCell("ds", "Рассвет: начало", 6, 11, s.dawnStartHour);
  p += hourSelectCell("de", "Рассвет: конец", 7, 12, s.dawnEndHour);
  p += "</div></div><hr>";
  p += "<div class='param'><div class='row2'>";
  p += hourSelectCell("ks", "Закат: начало", 18, 22, s.duskStartHour);
  p += hourSelectCell("ke", "Закат: конец", 19, 23, s.duskEndHour);
  p += "</div></div><hr>";

  p += "<h2>Диагностика</h2><table>";
  p += "<tr><td>Статус камеры:</td><td>" +
       String(cameraOk() ? "<span class='ok'>ОК</span>" : "<span class='err'>ERROR</span>") + "</td></tr>";
  p += "<tr><td>Статус RTC:</td><td>" +
       String(rtcOk ? "<span class='ok'>ОК</span>" : "<span class='err'>ERROR</span>") + "</td></tr>";
  p += "<tr><td>Статус ADS1115:</td><td>" +
       String(adsOk ? "<span class='ok'>ОК</span>" : "<span class='err'>ERROR</span>") + "</td></tr>";
  p += "<tr><td>Напряжение батарейки RTC:</td><td>" + String(sens.batteryVoltage, 2) + " В</td></tr>";
  p += "<tr><td>OTA (mDNS):</td><td>" + String(OTA_HOSTNAME) + ".local</td></tr>";
  p += "</table>";

  // Диагностика последнего снимка — рядом с остальными статусами
  {
    CameraDiag cd = cameraDiag();
    p += "<p class='raw'>Последний снимок: ";
    if (cd.ageSec == 0xFFFFFFFFUL) {
      p += "ещё не делался";
    } else {
      p += String(cd.ageSec) + " с назад, " + String(cd.size) + " Б, " +
           (cd.manual ? "кнопка" : "расписание") + ", POST: " + String(cd.httpCode);
      if (cd.grabMs > 0) p += ", снятие: " + String(cd.grabMs) + " мс";
      if (cd.error) {
        p += ", ошибка " + String(cd.error) + " (" + cameraErrorText(cd.error) + ")";
      }
    }
    p += (cd.sensorPid ? (", сенсор 0x" + String(cd.sensorPid, HEX)) : ", сенсор не отвечает");
    if (cd.recoveries) p += ", переинициализаций: " + String(cd.recoveries);
    p += "</p>";
  }

  p += "<script>"
       "const fields=['lt','lh','st','wt','wd','pm','fd','ci'];"
       "fields.forEach(f=>{"
       "  const inp=document.getElementById(f);"
       "  const out=document.getElementById('out_'+f);"
       "  const btn=document.getElementById('btn_'+f);"
       "  inp.addEventListener('input',()=>{"
       "    out.textContent=inp.value+(out.dataset.unit||'');"
       "    btn.disabled=false;"
       "  });"
       "});"
       "const hours=['ds','de','ks','ke'];"
       "hours.forEach(f=>{"
       "  const el=document.getElementById(f);"
       "  const btn=document.getElementById('btn_'+f);"
       "  el.addEventListener('change',()=>{btn.disabled=false;});"
       "});"
       "function send(f){"
       "  const v=document.getElementById(f).value;"
       "  fetch('/set?'+f+'='+encodeURIComponent(v))"
       "    .then(()=>{document.getElementById('btn_'+f).disabled=true;})"
       "    .catch(()=>{alert('Ошибка сохранения');});"
       "}"
       "function setFlag(f,on){"
       "  fetch('/set?'+f+'='+(on?1:0))"
       "    .catch(()=>{alert('Ошибка сохранения');});"
       "}"
       "function snap() {"
       "const st = document.getElementById('shot_status');"
       "st.textContent = '…';"
       "fetch('/snap').then(r => r.text()).then(t => {"
       "st.textContent = t;"
       "})"
       ".catch(() => {"
       "st.textContent = 'Ошибка';"
       "});"
       "}"
       "const STREAM_PORT=" + String(STREAM_PORT) + ";"
       "function streamUi(on){"
       "document.getElementById('stream_box').style.display=on?'block':'none';"
       "document.getElementById('btn_stream_on').disabled=on;"
       "document.getElementById('btn_stream_off').disabled=!on;"
       "document.getElementById('btn_shot').disabled=on;"
       "}"
       "function streamStart(){"
       "const img=document.getElementById('stream_img');"
       "const st=document.getElementById('shot_status');"
       "st.textContent='Видео запущено';"
       "img.onerror=function(){streamUi(false);st.textContent='Не удалось открыть видео';};"
       "img.src='http://'+location.hostname+':'+STREAM_PORT+'/stream?t='+Date.now();"
       "streamUi(true);"
       "}"
       "function streamStop(){"
       "const img=document.getElementById('stream_img');"
       "img.onerror=null;"
       "img.src='';"
       "streamUi(false);"
       "document.getElementById('shot_status').textContent='Видео остановлено';"
       "}"
       "</script>";

  p += "</body></html>";
  return p;
}

static void handleRoot() {
  server.send(200, "text/html; charset=utf-8", htmlPage());
}

static void handleSet() {
  Settings s = settingsGet();
  if (server.hasArg("ci")) s.captureIntervalMin = (uint8_t)constrain(server.arg("ci").toInt(), 1, 60);
  if (server.hasArg("lt")) s.lightThreshold     = server.arg("lt").toFloat();
  if (server.hasArg("lh")) s.lightHysteresis    = server.arg("lh").toFloat();
  if (server.hasArg("st")) s.soilThreshold      = server.arg("st").toFloat();
  if (server.hasArg("wt")) s.waterTankThreshold = server.arg("wt").toFloat();
  if (server.hasArg("wd")) s.waterDuration      = server.arg("wd").toInt();
  if (server.hasArg("pm")) s.pumpMaxPercent     = (uint8_t)constrain(server.arg("pm").toInt(), 10, 100);
  if (server.hasArg("fd")) s.fanDuty            = (uint8_t)server.arg("fd").toInt();
  if (server.hasArg("ds")) s.dawnStartHour      = (uint8_t)server.arg("ds").toInt();
  if (server.hasArg("de")) s.dawnEndHour        = (uint8_t)server.arg("de").toInt();
  if (server.hasArg("ks")) s.duskStartHour      = (uint8_t)server.arg("ks").toInt();
  if (server.hasArg("ke")) s.duskEndHour        = (uint8_t)server.arg("ke").toInt();
  if (server.hasArg("sb")) s.shotLightBoost     = server.arg("sb").toInt() != 0;
  settingsSet(s);
  settingsSave();

  server.send(200, "text/plain", "OK");
}

static void handleSnap() {
  if (!cameraOk()) {
    server.send(200, "text/plain", "Камера недоступна");
    return;
  }
  if (cameraStreamActive()) {
    server.send(200, "text/plain", "Идёт видео — сначала «Стоп видео»");
    return;
  }
  cameraRequestSnapshot();
  server.send(200, "text/plain", "Запрос принят");
}

static void webTask(void* arg) {
  server.on("/snap", handleSnap);
  server.on("/", handleRoot);
  server.on("/set", handleSet);
  server.begin();
  for (;;) {
    ArduinoOTA.handle();
    server.handleClient();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void webInit() {
  ArduinoOTA.setHostname(OTA_HOSTNAME);
  if (strlen(OTA_PASSWORD) > 0) {
    ArduinoOTA.setPassword(OTA_PASSWORD);
  }
  ArduinoOTA.begin();

  xTaskCreatePinnedToCore(webTask, "web", 8192, nullptr, 1, nullptr, 0);
  camStreamInit();  // MJPEG-поток для предпросмотра (порт STREAM_PORT)
}
