#pragma once
// Included by app_httpd.cpp after the HTTP server and Arduino headers.
static const char PAN_PAGE[] PROGMEM = R"PANHTML(<!doctype html>
<html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>摄像头云台</title>
<style>[hidden]{display:none!important}body{margin:0;background:#eef2f6;color:#172336;font:17px system-ui,sans-serif}main{max-width:850px;margin:24px auto;padding:22px;background:white;border-radius:18px}h1{font-size:28px}.video{background:#111827;border-radius:12px;min-height:200px;display:grid;place-items:center;overflow:hidden}img{display:block;max-width:100%;height:auto}button,select,a{font:inherit}button{background:#2863c5;color:white;border:0;padding:12px 16px;border-radius:9px;cursor:pointer}button:disabled{opacity:.5}.row{display:flex;gap:10px;flex-wrap:wrap;margin:16px 0}input{width:100%;margin:20px 0}small,.note{color:#58687b;line-height:1.7}a{color:#2863c5}#reply{min-height:28px}select{padding:8px} @media(max-width:600px){main{margin:8px;padding:16px}.row button{flex:1}}</style></head>
<body><main><h1>摄像头云台</h1><div class="video"><img id="video" hidden alt="摄像头画面"><p id="hint">点击“开始视频”查看画面</p></div>
<div class="row"><button id="start">开始视频</button><button id="stop">停止视频</button><label>分辨率 <select id="resolution"><option value="5">320 × 240</option><option value="8">640 × 480</option></select></label></div><p id="videoState" class="note"></p>
<h2>水平角度：<span id="angleLabel">90</span>°</h2><input id="angle" type="range" min="0" max="180" step="1" value="90" aria-label="水平目标角度">
<div class="row"><button id="minus">减小 10°</button><button id="center">回中 90°</button><button id="plus">增加 10°</button><button id="send">发送目标角度</button></div>
<p id="reply" role="status">正在读取 ESP 状态…</p><p>ESP 已接收的目标：<strong id="accepted">—</strong>°</p>
<p class="note">滑块只修改待发送角度；点击发送后生效。当前仅测试指令接收，尚未驱动 STM32 或舵机，也不代表实际角度。重启后目标恢复为 90°。</p>
<a href="/settings" id="settings">打开原版摄像头设置</a><p><small>当前用于家里局域网。先用一个手机或电脑观看视频；视频使用 81 端口，网页和角度控制使用 80 端口。</small></p></main>
<script>
const el=id=>document.getElementById(id);let streaming=false,busy=false;
function setAngle(n){n=Math.max(0,Math.min(180,Number(n)));el('angle').value=n;el('angleLabel').textContent=n;}
async function request(path,options={},json=true){const c=new AbortController(),timer=setTimeout(()=>c.abort(),6000);try{const r=await fetch(path,{...options,signal:c.signal,cache:'no-store'});if(!r.ok)throw new Error('HTTP '+r.status);return json ? await r.json() : await r.text();}finally{clearTimeout(timer);}}
function stopVideo(){streaming=false;el('video').removeAttribute('src');el('video').hidden=true;el('hint').hidden=false;el('videoState').textContent='视频已停止';}
function startVideo(){const url=new URL('/stream',location.href);url.port='81';url.searchParams.set('t',Date.now());streaming=true;el('hint').hidden=true;el('video').hidden=false;el('video').src=url.href;el('videoState').textContent='正在请求视频；若无画面，请确认只打开了一个视频页面。';}
el('start').onclick=startVideo;el('stop').onclick=stopVideo;el('settings').onclick=stopVideo;
el('video').onload=()=>{if(streaming)el('videoState').textContent='视频连接已建立';};
el('video').onerror=()=>{if(streaming)el('videoState').textContent='画面加载失败，请停止后重试，并检查 ESP 供电和 Wi-Fi。';};
el('angle').oninput=()=>setAngle(el('angle').value);el('minus').onclick=()=>setAngle(Number(el('angle').value)-10);el('plus').onclick=()=>setAngle(Number(el('angle').value)+10);el('center').onclick=()=>setAngle(90);
el('send').onclick=async()=>{if(busy)return;busy=true;el('send').disabled=true;el('reply').textContent='正在发送…';try{const data=await request('/pan',{method:'POST',headers:{'Content-Type':'text/plain'},body:String(el('angle').value)});el('accepted').textContent=data.angle;el('reply').textContent='ESP 已收到目标角度：'+data.angle+'°';}catch(e){el('reply').textContent='未收到确认，请检查网络后重试（指令可能已到达 ESP）。';}finally{busy=false;el('send').disabled=false;}};
el('resolution').onchange=async()=>{const was=streaming;stopVideo();try{await request('/control?var=framesize&val='+el('resolution').value,{},false);if(was)startVideo();}catch(e){el('videoState').textContent='分辨率设置失败，请重新打开页面。';}};
async function readPan(initial=false){if(busy)return;try{const data=await request('/pan');el('accepted').textContent=data.angle;if(initial){setAngle(data.angle);el('reply').textContent='ESP 在线，可以发送角度';}}catch(e){if(initial)el('reply').textContent='状态读取失败，请刷新页面';}}
readPan(true);setInterval(()=>{if(!document.hidden)readPan();},4000);window.addEventListener('pagehide',stopVideo);
</script></body></html>)PANHTML";

static int pan_target_angle = 90; // Only accessed by the control HTTP server task.
static esp_err_t pan_page_handler(httpd_req_t *req) {
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, PAN_PAGE, sizeof(PAN_PAGE) - 1);
}
static esp_err_t pan_state_handler(httpd_req_t *req) {
  char body[80];
  snprintf(body, sizeof(body), "{\"angle\":%d,\"actuator_connected\":false}", pan_target_angle);
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, body, HTTPD_RESP_USE_STRLEN);
}
static esp_err_t pan_command_handler(httpd_req_t *req) {
  if (req->content_len < 1 || req->content_len > 3) {
    return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Angle must be 0..180");
  }
  char body[4] = {}; size_t received = 0;
  while (received < req->content_len) {
    int n = httpd_req_recv(req, body + received, req->content_len - received);
    if (n == HTTPD_SOCK_ERR_TIMEOUT) {
      httpd_resp_send_err(req, HTTPD_408_REQ_TIMEOUT, "Request timeout");
      return ESP_FAIL;
    }
    if (n <= 0) return ESP_FAIL;
    received += n;
  }
  int value = 0;
  for (size_t i = 0; i < received; ++i) {
    if (body[i] < '0' || body[i] > '9') return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Digits only");
    value = value * 10 + body[i] - '0';
  }
  if (value > 180) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Angle must be 0..180");
  pan_target_angle = value;
  Serial.printf("WEB COMMAND | target angle: %d\n", value);
  return pan_state_handler(req);
}
