/*
 * Tu locker 3 ngan - ESP32 tu host web local (khong Flutter, khong Firebase).
 * Dien thoai / may tinh vao WiFi cua ESP32 -> mo trinh duyet -> bam nut.
 *
 * Luong (theo doc, muc 5):
 *   Thue    -> khoa mo, LED sang. Dong cua -> reed bao -> tu khoa lai sau 7s.
 *   Mo lay  -> khoa mo (van dang thue). Dong cua -> tu khoa lai sau 7s, LED van sang.
 *   Ket thuc-> khoa mo de lay do. Dong cua -> tu khoa lai sau 7s, LED tat, tu ve TRONG.
 *
 * ponytail: dung WebServer.h co san trong ESP32 core + polling 1s, khong can thu vien ngoai.
 */

#include <WiFi.h>
#include <WebServer.h>

// ================== CAU HINH - chinh o day ==================
const char* AP_SSID = "TU_LOCKER";     // ten WiFi ESP32 phat ra
const char* AP_PASS = "12345678";      // mat khau (>=8 ky tu). De "" neu muon mo.

const int RELAY_PIN[3] = {25, 26, 27}; // IN1 IN2 IN3 cua module relay
const int LED_PIN[3]   = {32, 33, 13}; // LED bao "dang thue" (qua tro 220R)
const int REED_PIN[3]  = {14, 16, 17}; // cong tac tu (reed) - dau con lai xuong GND

const bool RELAY_ACTIVE_LOW = true;    // module relay optocoupler thuong kich muc THAP
const int  REED_CLOSED_LEVEL = LOW;    // cua DONG -> reed doc muc nay (INPUT_PULLUP: dong=LOW)

const unsigned long AUTOLOCK_MS = 7000;   // tu khoa sau khi dong cua (doc: 7s)
const unsigned long MAX_OPEN_MS = 25000;  // ponytail: an toan, khong giu solenoid qua lau -> nong.
                                          //   chinh theo loai khoa: solenoid giu dien thi giam so nay.

// --- Trang ADMIN chay o PORT RIENG, co mat khau, toan quyen dong/mo tu ---
const int   ADMIN_PORT = 8080;            // http://192.168.4.1:8080
const char* ADMIN_USER = "admin";
const char* ADMIN_PASS = "admin123";      // DOI mat khau nay truoc khi dung that
// ===========================================================

WebServer server(80);        // trang nguoi dung
WebServer adm(ADMIN_PORT);   // trang admin

enum State { EMPTY, OPEN, LOCKED };
struct Locker {
  State st = EMPTY;
  bool endRent = false;          // dang trong phien "ket thuc" -> dong xong ve TRONG
  int  pin = 0;                  // ma mo tu, cap khi thue. Chi ai biet ma moi mo/ket thuc duoc.
  unsigned long openedAt = 0;    // luc mo khoa (cho MAX_OPEN_MS)
  unsigned long closedAt = 0;    // luc cua bat dau dong (cho AUTOLOCK_MS)
} lk[3];

void relay(int i, bool on) {
  bool level = RELAY_ACTIVE_LOW ? !on : on;
  digitalWrite(RELAY_PIN[i], level ? HIGH : LOW);
}
void led(int i, bool on) { digitalWrite(LED_PIN[i], on ? HIGH : LOW); }
bool doorClosed(int i) { return digitalRead(REED_PIN[i]) == REED_CLOSED_LEVEL; }

void openLock(int i, bool endRentFlag) {
  lk[i].st = OPEN;
  lk[i].endRent = endRentFlag;
  lk[i].openedAt = millis();
  lk[i].closedAt = 0;
  relay(i, true);   // mo khoa
}

// ---- Web ----
const char PAGE[] PROGMEM = R"HTML(
<!doctype html><html lang="vi"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1">
<title>Tu Locker</title>
<style>
  *{box-sizing:border-box}
  body{margin:0;font-family:system-ui,Arial,sans-serif;background:#0f172a;color:#e2e8f0;
       min-height:100vh;display:flex;flex-direction:column;align-items:center;justify-content:center;padding:16px}
  h1{font-size:22px;margin:8px 0 20px;letter-spacing:1px}
  .wrap{width:100%;max-width:420px;display:flex;flex-direction:column;gap:16px;align-items:center}
  .card{width:100%;background:#1e293b;border-radius:16px;padding:20px;text-align:center;
        box-shadow:0 4px 16px rgba(0,0,0,.35)}
  .name{font-size:18px;font-weight:600;margin-bottom:6px}
  .badge{display:inline-block;padding:4px 14px;border-radius:999px;font-size:14px;margin-bottom:16px}
  .empty {background:#14532d;color:#86efac}
  .locked{background:#7c2d12;color:#fdba74}
  .open  {background:#1e3a8a;color:#93c5fd}
  .btns{display:flex;flex-direction:column;gap:10px;align-items:center}
  button{width:100%;max-width:300px;border:0;border-radius:12px;padding:16px;font-size:17px;font-weight:600;
         color:#fff;cursor:pointer;transition:transform .05s}
  button:active{transform:scale(.97)}
  .rent {background:#16a34a}
  .take {background:#2563eb}
  .end  {background:#dc2626}
  .hint{font-size:12px;color:#94a3b8;margin-top:6px}
</style></head><body>
<h1>TU LOCKER</h1>
<div class="wrap" id="wrap"></div>
<div class="hint">Bam nut de dieu khien. Trang tu cap nhat moi giay.</div>
<script>
const TXT={0:'Trong',1:'Dang mo',2:'Dang thue - Da khoa'};
const CLS={0:'empty',1:'open',2:'locked'};
function render(a){
  let h='';
  a.forEach(o=>{
    let b='';
    if(o.st==0) b='<button class="rent" onclick="rent('+o.id+')">Thue tu</button>';
    else if(o.st==2) b='<button class="take" onclick="act(\'open\','+o.id+')">Mo lay do</button>'+
                       '<button class="end" onclick="act(\'end\','+o.id+')">Ket thuc thue</button>';
    else b='<div class="hint">Dong cua lai, tu se tu khoa sau 7s.</div>';
    h+='<div class="card"><div class="name">Tu so '+o.id+'</div>'+
       '<span class="badge '+CLS[o.st]+'">'+TXT[o.st]+'</span>'+
       '<div class="btns">'+b+'</div></div>';
  });
  document.getElementById('wrap').innerHTML=h;
}
async function poll(){try{render(await(await fetch('/state')).json());}catch(e){}}
async function rent(i){
  const r=await(await fetch('/rent?l='+i)).json();
  if(r.pin) alert('Tu so '+i+' da mo.\n\nMA MO TU CUA BAN: '+r.pin+'\n\nGhi nho ma nay - can no de mo lai / ket thuc thue.');
  poll();
}
async function act(a,i){
  const pin=prompt('Nhap ma mo tu so '+i+':');
  if(pin===null) return;
  const t=await(await fetch('/'+a+'?l='+i+'&pin='+encodeURIComponent(pin))).text();
  if(t!=='ok') alert('Sai ma mo tu!');
  poll();
}
poll();setInterval(poll,1000);
</script></body></html>
)HTML";

String stateJson() {
  String j = "[";
  for (int i = 0; i < 3; i++) {
    if (i) j += ",";
    j += "{\"id\":" + String(i + 1) + ",\"st\":" + String((int)lk[i].st) + "}";
  }
  return j + "]";
}

int argL(WebServer& s) {                // ?l=1..3 -> index 0..2
  int n = s.arg("l").toInt();
  return (n >= 1 && n <= 3) ? n - 1 : -1;
}

bool pinOK(int i) { return server.arg("pin").toInt() == lk[i].pin; }  // nac bao mat: dung ma moi mo duoc

void handleRent() {
  int i = argL(server);
  if (i >= 0 && lk[i].st == EMPTY) {
    lk[i].pin = 1000 + (int)(esp_random() % 9000);   // ma 4 so cap cho nguoi thue
    led(i, true);
    openLock(i, false);
    server.send(200, "application/json", "{\"pin\":" + String(lk[i].pin) + "}");
    return;
  }
  server.send(200, "application/json", "{\"pin\":0}");
}
void handleOpen() { int i = argL(server); if (i >= 0 && lk[i].st == LOCKED && pinOK(i)) { openLock(i, false); server.send(200, "text/plain", "ok"); return; } server.send(200, "text/plain", "bad"); }
void handleEnd()  { int i = argL(server); if (i >= 0 && lk[i].st == LOCKED && pinOK(i)) { openLock(i, true);  server.send(200, "text/plain", "ok"); return; } server.send(200, "text/plain", "bad"); }

// ================== ADMIN (port rieng, co mat khau) ==================
const char ADMIN_PAGE[] PROGMEM = R"HTML(
<!doctype html><html lang="vi"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1">
<title>Admin - Tu Locker</title>
<style>
  *{box-sizing:border-box}
  body{margin:0;font-family:system-ui,Arial,sans-serif;background:#1a0f0f;color:#e2e8f0;
       min-height:100vh;display:flex;flex-direction:column;align-items:center;justify-content:center;padding:16px}
  h1{font-size:20px;margin:8px 0 4px;letter-spacing:1px;color:#fca5a5}
  .sub{font-size:12px;color:#94a3b8;margin-bottom:18px}
  .wrap{width:100%;max-width:420px;display:flex;flex-direction:column;gap:16px;align-items:center}
  .card{width:100%;background:#2b1b1b;border-radius:16px;padding:20px;text-align:center;
        box-shadow:0 4px 16px rgba(0,0,0,.4)}
  .name{font-size:18px;font-weight:600;margin-bottom:6px}
  .badge{display:inline-block;padding:4px 14px;border-radius:999px;font-size:14px;margin-bottom:16px}
  .empty {background:#14532d;color:#86efac}
  .locked{background:#7c2d12;color:#fdba74}
  .open  {background:#1e3a8a;color:#93c5fd}
  .btns{display:flex;flex-direction:column;gap:10px;align-items:center}
  button{width:100%;max-width:300px;border:0;border-radius:12px;padding:16px;font-size:17px;font-weight:600;
         color:#fff;cursor:pointer;transition:transform .05s}
  button:active{transform:scale(.97)}
  .op{background:#2563eb} .cl{background:#dc2626}
  .hint{font-size:12px;color:#94a3b8;margin-top:6px}
</style></head><body>
<h1>ADMIN - TU LOCKER</h1>
<div class="sub">Toan quyen dong/mo. Dong tu = reset ve TRONG cho nguoi khac thue.</div>
<div class="wrap" id="wrap"></div>
<div class="hint">Dung khi nguoi thue quen ma mo tu.</div>
<script>
const TXT={0:'Trong',1:'Dang mo',2:'Dang thue - Da khoa'};
const CLS={0:'empty',1:'open',2:'locked'};
function render(a){
  let h='';
  a.forEach(o=>{
    h+='<div class="card"><div class="name">Tu so '+o.id+'</div>'+
       '<span class="badge '+CLS[o.st]+'">'+TXT[o.st]+'</span><div class="btns">'+
       '<button class="op" onclick="act(\'open\','+o.id+')">Mo tu '+o.id+'</button>'+
       '<button class="cl" onclick="act(\'close\','+o.id+')">Dong tu '+o.id+' + reset</button>'+
       '</div></div>';
  });
  document.getElementById('wrap').innerHTML=h;
}
async function poll(){try{render(await(await fetch('/state')).json());}catch(e){}}
async function act(a,i){await fetch('/'+a+'?l='+i);poll();}
poll();setInterval(poll,1000);
</script></body></html>
)HTML";

bool admOK() {                          // chua dang nhap -> trinh duyet hien o nhap mat khau
  if (adm.authenticate(ADMIN_USER, ADMIN_PASS)) return true;
  adm.requestAuthentication();
  return false;
}

// Admin dong tu: khoa ngay + xoa ma + tra tu ve TRONG de nguoi khac thue duoc.
void adminClose(int i) {
  relay(i, false);
  led(i, false);
  lk[i].st = EMPTY;
  lk[i].pin = 0;
  lk[i].endRent = false;
  lk[i].closedAt = 0;
}

void admIndex() { if (!admOK()) return; adm.send_P(200, "text/html", ADMIN_PAGE); }
void admState() { if (!admOK()) return; adm.send(200, "application/json", stateJson()); }
void admOpen()  { if (!admOK()) return; int i = argL(adm); if (i >= 0) openLock(i, true); adm.send(200, "text/plain", "ok"); }
void admClose() { if (!admOK()) return; int i = argL(adm); if (i >= 0) adminClose(i);      adm.send(200, "text/plain", "ok"); }

void setup() {
  for (int i = 0; i < 3; i++) {
    pinMode(RELAY_PIN[i], OUTPUT); relay(i, false); // mac dinh KHOA (mat dien = khoa)
    pinMode(LED_PIN[i], OUTPUT);   led(i, false);
    pinMode(REED_PIN[i], INPUT_PULLUP);
  }
  WiFi.softAP(AP_SSID, strlen(AP_PASS) ? AP_PASS : NULL);

  server.on("/", []() { server.send_P(200, "text/html", PAGE); });
  server.on("/state", []() { server.send(200, "application/json", stateJson()); });
  server.on("/rent", handleRent);
  server.on("/open", handleOpen);
  server.on("/end", handleEnd);
  server.begin();

  adm.on("/", admIndex);                // http://192.168.4.1:8080
  adm.on("/state", admState);
  adm.on("/open", admOpen);
  adm.on("/close", admClose);
  adm.begin();
}

void loop() {
  server.handleClient();
  adm.handleClient();
  unsigned long now = millis();
  for (int i = 0; i < 3; i++) {
    if (lk[i].st != OPEN) continue;

    // An toan: mo qua lau -> khoa lai du cua chua dong.
    if (now - lk[i].openedAt >= MAX_OPEN_MS) { relay(i, false); lk[i].st = lk[i].endRent ? EMPTY : LOCKED; if (lk[i].st == EMPTY) { led(i, false); lk[i].pin = 0; } continue; }

    if (doorClosed(i)) {
      if (lk[i].closedAt == 0) lk[i].closedAt = now;             // bat dau dem
      if (now - lk[i].closedAt >= AUTOLOCK_MS) {                 // du 7s -> khoa
        relay(i, false);
        if (lk[i].endRent) { led(i, false); lk[i].st = EMPTY; lk[i].pin = 0; }
        else                 lk[i].st = LOCKED;
      }
    } else {
      lk[i].closedAt = 0;                                        // cua mo lai -> reset dem
    }
  }
}
