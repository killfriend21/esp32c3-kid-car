// ─── WebSocket ────────────────────────────────────────────────────────────────
var ws = null
var statusDot  = document.getElementById('dot')
var statusText = document.getElementById('status-text')
var wsSeq = 0

function connect() {
  var seq = ++wsSeq
  var proto = location.protocol === 'https:' ? 'wss:' : 'ws:'
  ws = new WebSocket(proto + '//' + location.host + '/ws')
  ws.onopen = function() {
    if (seq !== wsSeq) return
    statusDot.className    = 'status-dot on'
    statusText.textContent = 'ONLINE'
    startPing()
  }
  ws.onclose = function(e) {
    if (seq !== wsSeq) return
    statusDot.className    = 'status-dot'
    statusText.textContent = 'OFFLINE'
    stopPing()
    updateSpeedBars(0, 0)
    if (e.code !== 4002 && e.code !== 4003)
      setTimeout(function() { if (seq === wsSeq) connect() }, 1000)
  }
  ws.onerror = function() { ws.close() }
  ws.onmessage = function(e) {
    if (seq !== wsSeq) return
    var msg = e.data
    if (msg.indexOf('spd:') === 0) {
      var p = msg.slice(4).split(',')
      if (p.length === 2) updateSpeedBars(parseInt(p[0], 10), parseInt(p[1], 10))
    } else if (msg.indexOf('pong:') === 0) {
      document.getElementById('pingVal').textContent = (Date.now() - parseInt(msg.slice(5), 10)) + 'ms'
    }
  }
}

var pingInterval = null
function startPing() {
  stopPing()
  pingInterval = setInterval(function() {
    if (ws && ws.readyState === WebSocket.OPEN) ws.send('ping:' + Date.now())
  }, 2000)
}
function stopPing() { if (pingInterval) { clearInterval(pingInterval); pingInterval = null } }

function safeSend(msg) {
  if (ws && ws.readyState === WebSocket.OPEN && ws.bufferedAmount < 512) ws.send(msg)
}

function reconnect() {
  var btn = document.getElementById('refreshBtn')
  btn.style.opacity = '0.5'; btn.style.pointerEvents = 'none'
  wsSeq += 1000
  if (ws) { ws.onclose = null; ws.close() }
  stopPing()
  fetch('/api/version').finally(function() {
    connect()
    setTimeout(function() { btn.style.opacity = ''; btn.style.pointerEvents = '' }, 1000)
  })
}

fetch('/api/version').finally(function() { connect() })
document.addEventListener('visibilitychange', function() {
  if (!document.hidden && (!ws || ws.readyState !== WebSocket.OPEN)) {
    wsSeq++; if (ws) { ws.onclose = null; ws.close() }; connect()
  }
})

// ─── Speed Bars ───────────────────────────────────────────────────────────────
function updateSpeedBars(left, right) {
  setBar('bar-left-fwd',  'bar-left-bwd',  left)
  setBar('bar-right-fwd', 'bar-right-bwd', right)
  var lv = document.getElementById('lVal');     if (lv) lv.textContent = left  + '%'
  var rv = document.getElementById('rVal');     if (rv) rv.textContent = right + '%'
  var li = document.getElementById('lValInfo'); if (li) li.textContent = left
  var ri = document.getElementById('rValInfo'); if (ri) ri.textContent = right
}
function setBar(fId, bId, pct) {
  var f = document.getElementById(fId), b = document.getElementById(bId)
  if (!f || !b) return
  if (pct > 0)      { f.style.height = pct + '%';  b.style.height = '0%' }
  else if (pct < 0) { f.style.height = '0%';       b.style.height = (-pct) + '%' }
  else              { f.style.height = '0%';        b.style.height = '0%' }
}

// ─── Throttle Switch (3-zone latch) ──────────────────────────────────────────
function makeThrottleSwitch(switchId) {
  var sw = document.getElementById(switchId)
  if (!sw) return { getValue: function() { return 0 } }

  var VALS   = [-1, 0, 1]   // FWD, STOP, REV
  var curIdx = 1             // default: STOP
  var zones  = sw.querySelectorAll('.tz')
  var mouseDown = false
  var touchId   = null

  function setZone(idx) {
    if (idx === curIdx) return
    curIdx = idx
    zones.forEach(function(z, i) { z.classList.toggle('active', i === idx) })
  }

  function getZoneFromY(clientY) {
    var rect = sw.getBoundingClientRect()
    var rel  = (clientY - rect.top) / rect.height
    return rel < 0.333 ? 0 : rel < 0.667 ? 1 : 2
  }

  // Mouse
  sw.addEventListener('mousedown', function(e) {
    e.preventDefault(); mouseDown = true; setZone(getZoneFromY(e.clientY))
  })
  document.addEventListener('mousemove', function(e) {
    if (mouseDown) setZone(getZoneFromY(e.clientY))
  })
  document.addEventListener('mouseup', function() { mouseDown = false })

  // Touch (latch stays on release)
  sw.addEventListener('touchstart', function(e) {
    e.preventDefault()
    if (touchId !== null) return
    var t = e.changedTouches[0]; touchId = t.identifier
    setZone(getZoneFromY(t.clientY))
  }, { passive: false })
  document.addEventListener('touchmove', function(e) {
    if (touchId === null) return
    for (var i = 0; i < e.changedTouches.length; i++) {
      var t = e.changedTouches[i]
      if (t.identifier === touchId) { e.preventDefault(); setZone(getZoneFromY(t.clientY)); break }
    }
  }, { passive: false })
  document.addEventListener('touchend', function(e) {
    for (var i = 0; i < e.changedTouches.length; i++)
      if (e.changedTouches[i].identifier === touchId) { touchId = null; break }
    // curIdx stays — latch!
  })
  document.addEventListener('touchcancel', function(e) {
    for (var i = 0; i < e.changedTouches.length; i++)
      if (e.changedTouches[i].identifier === touchId) { touchId = null; break }
  })

  return {
    getValue: function() { return VALS[curIdx] },
    setStop:  function() { setZone(1) }
  }
}

// ─── Steer Slider (horizontal, spring-return) ─────────────────────────────────
function makeSteerSlider(trackId, thumbId) {
  var track  = document.getElementById(trackId)
  var thumb  = document.getElementById(thumbId)
  if (!track || !thumb) return { getValue: function() { return 0 } }

  var active  = false
  var touchId = null
  var originX = 0
  var curVal  = 0

  function getMaxX() { return (track.offsetWidth - thumb.offsetWidth) / 2 }
  function getOriginX() {
    var r = track.getBoundingClientRect(); return r.left + r.width / 2
  }

  function startDrag(cx) {
    if (window.gyroActive) return
    active = true; originX = getOriginX()
    thumb.style.transition = 'none'; track.classList.add('active')
    moveDrag(cx)
  }
  function moveDrag(cx) {
    if (!active) return
    var MAX_X = getMaxX(), dx = cx - originX
    if (dx >  MAX_X) dx =  MAX_X
    if (dx < -MAX_X) dx = -MAX_X
    thumb.style.left = (50 + (dx / MAX_X) * 50) + '%'
    curVal = parseFloat((dx / MAX_X).toFixed(2))
  }
  function endDrag() {
    if (!active) return
    active = false; touchId = null; curVal = 0
    track.classList.remove('active')
    thumb.style.transition = 'left 0.15s ease'
    thumb.style.left = '50%'
  }

  // Mouse
  track.addEventListener('mousedown', function(e) { e.preventDefault(); startDrag(e.clientX) })
  document.addEventListener('mousemove', function(e) { if (active && touchId === null) moveDrag(e.clientX) })
  document.addEventListener('mouseup',   function()  { if (active && touchId === null) endDrag() })

  // Touch
  track.addEventListener('touchstart', function(e) {
    if (active) return
    e.preventDefault(); var t = e.changedTouches[0]; touchId = t.identifier; startDrag(t.clientX)
  }, { passive: false })
  document.addEventListener('touchmove', function(e) {
    if (!active || touchId === null) return
    for (var i = 0; i < e.changedTouches.length; i++) {
      var t = e.changedTouches[i]
      if (t.identifier === touchId) { e.preventDefault(); moveDrag(t.clientX); break }
    }
  }, { passive: false })
  document.addEventListener('touchend', function(e) {
    if (!active || touchId === null) return
    for (var i = 0; i < e.changedTouches.length; i++)
      if (e.changedTouches[i].identifier === touchId) { endDrag(); break }
  })
  document.addEventListener('touchcancel', function(e) {
    if (!active || touchId === null) return
    for (var i = 0; i < e.changedTouches.length; i++)
      if (e.changedTouches[i].identifier === touchId) { endDrag(); break }
  })

  return { getValue: function() { return curVal } }
}

// ─── Create controls ──────────────────────────────────────────────────────────
var throttleSwitch = makeThrottleSwitch('throttle-switch')
var steerSlider    = makeSteerSlider('steer-track', 'steer-thumb')

// ─── STOP button ──────────────────────────────────────────────────────────────
;['stop-btn', 'stop-btn-p'].forEach(function(id) {
  var el = document.getElementById(id); if (!el) return
  function doStop(e) { e.preventDefault(); throttleSwitch.setStop(); safeSend('stop') }
  el.addEventListener('mousedown',  doStop)
  el.addEventListener('touchstart', doStop, { passive: false })
})

// ─── Send loop (RAF 20 Hz) ────────────────────────────────────────────────────
var lastSteer = null, lastThrottle = null
var lastSentTime = 0
var SEND_INTERVAL = 50

;(function rafLoop() {
  requestAnimationFrame(rafLoop)
  var now = Date.now()
  if (now - lastSentTime < SEND_INTERVAL) return
  lastSentTime = now

  var steer    = window.gyroActive ? gyroSteer    : steerSlider.getValue()
  var throttle = window.gyroActive ? gyroThrottle : throttleSwitch.getValue()

  if (steer !== lastSteer || throttle !== lastThrottle || steer !== 0 || throttle !== 0) {
    safeSend(steer + ',' + throttle)
    lastSteer    = steer
    lastThrottle = throttle
  }
})()

// ─── Gyro Mode ────────────────────────────────────────────────────────────────
var gyroSteer = 0, gyroThrottle = 0
;(function() {
  var active = false, loopId = null, listenerAdded = false
  var betaRef = 0, gammaRef = 0, lastBeta = 0, lastGamma = 0
  window.gyroActive = false

  function onOri(e) {
    if (e.beta  !== null) lastBeta  = e.beta
    if (e.gamma !== null) lastGamma = e.gamma
  }
  function loop() {
    var dg = lastGamma - gammaRef
    var db = lastBeta  - betaRef
    gyroSteer    = parseFloat(Math.max(-1, Math.min(1, dg / 25)).toFixed(2))
    gyroThrottle = parseFloat(Math.max(-1, Math.min(1, -db / 25)).toFixed(2))
    if (Math.abs(dg) < 5) gyroSteer    = 0
    if (Math.abs(db) < 5) gyroThrottle = 0
    var st = document.getElementById('steer-thumb')
    if (st) st.style.left = (50 + gyroSteer * 50) + '%'
  }
  function setActive(on) {
    active = on; window.gyroActive = on
    var btn = document.getElementById('gyro-btn')
    if (btn) btn.classList.toggle('gyro-on', on)
    if (!on) {
      gyroSteer = 0; gyroThrottle = 0
      var st = document.getElementById('steer-thumb')
      if (st) { st.style.left = '50%' }
    }
  }
  function start() {
    betaRef = lastBeta; gammaRef = lastGamma
    if (!loopId) loopId = setInterval(loop, 50); setActive(true)
  }
  function stop() { if (loopId) { clearInterval(loopId); loopId = null } setActive(false) }
  function doToggle() {
    if (active) { stop(); return }
    var needsPerm = typeof DeviceOrientationEvent !== 'undefined' &&
                    typeof DeviceOrientationEvent.requestPermission === 'function'
    if (needsPerm && location.protocol !== 'https:') { window.location.href = 'https://' + location.hostname; return }
    if (needsPerm) {
      DeviceOrientationEvent.requestPermission()
        .then(function(s) {
          if (s === 'granted') {
            if (!listenerAdded) { window.addEventListener('deviceorientation', onOri); listenerAdded = true }
            start()
          }
        }).catch(console.error)
    } else {
      if (!listenerAdded) { window.addEventListener('deviceorientation', onOri); listenerAdded = true }
      start()
    }
  }
  var btn = document.getElementById('gyro-btn'); if (btn) btn.addEventListener('click', doToggle)
})()

// ─── Gamepad ──────────────────────────────────────────────────────────────────
;(function() {
  var gpIndex = null, gpRafId = null, gpLastSent = 0
  function gpLoop() {
    gpRafId = requestAnimationFrame(gpLoop)
    if (gpIndex === null || window.gyroActive) return
    var gp = navigator.getGamepads()[gpIndex]; if (!gp) return
    var now = Date.now(); if (now - gpLastSent < SEND_INTERVAL) return
    gpLastSent = now
    var s = parseFloat(gp.axes[0].toFixed(2))
    var t = parseFloat(gp.axes[1].toFixed(2))
    if (Math.abs(s) < 0.1) s = 0; if (Math.abs(t) < 0.1) t = 0
    var st = document.getElementById('steer-thumb')
    if (st) st.style.left = (50 + s * 50) + '%'
    safeSend(s + ',' + t)
    var cross = gp.buttons[0]
    if (cross && cross.pressed && !cross._wasPressed) { throttleSwitch.setStop(); safeSend('stop') }
    if (cross) cross._wasPressed = cross.pressed
  }
  window.addEventListener('gamepadconnected', function(e) {
    gpIndex = e.gamepad.index; if (!gpRafId) gpRafId = requestAnimationFrame(gpLoop)
  })
  window.addEventListener('gamepaddisconnected', function(e) {
    if (e.gamepad.index === gpIndex) { gpIndex = null; throttleSwitch.setStop(); safeSend('stop') }
  })
})()

// ─── Config ───────────────────────────────────────────────────────────────────
function openConfig() {
  var m = document.getElementById('cfg-msg'); m.style.display = 'none'; m.textContent = ''
  document.getElementById('ota-progress-wrap').style.display = 'none'
  document.getElementById('ota-bar').style.width = '0%'
  var ota = document.getElementById('ota-section'); ota.style.display = 'none'
  var otaBtn = ota.previousElementSibling.querySelector('button')
  if (otaBtn) { otaBtn.textContent='SHOW'; otaBtn.style.color='#555'; otaBtn.style.borderColor='#333' }
  fetch('/api/version').then(function(r) { return r.json() })
    .then(function(v) { document.getElementById('cfg-version').textContent = v.version || '—' })
  fetch('/api/config')
    .then(function(r) { if (r.status === 401) { document.getElementById('loginModal').classList.add('open'); return null } return r.json() })
    .then(function(c) {
      if (!c) return
      document.getElementById('c-ssid').value     = c.ssid    || ''
      document.getElementById('c-wpass').value    = c.wpass   || ''
      document.getElementById('c-cfgpass').value  = c.cfgpass || ''
      document.getElementById('c-maxspeed').value = c.maxspeed != null ? c.maxspeed : 200
      document.getElementById('c-deadzone').value = c.deadzone != null ? c.deadzone.toFixed(2) : '0.10'
      document.getElementById('cfgModal').classList.add('open')
    })
    .catch(function() { document.getElementById('cfgModal').classList.add('open') })
}
function closeConfig() { document.getElementById('cfgModal').classList.remove('open') }
function showCfgMsg(t, ok) { var m=document.getElementById('cfg-msg'); m.textContent=t; m.className=ok?'ok':'err'; m.style.display='block' }
function saveCfg() {
  var wpass=document.getElementById('c-wpass').value, cfgpass=document.getElementById('c-cfgpass').value
  if (wpass.length>0&&wpass.length<8) { showCfgMsg('WiFi Password ต้องมีอย่างน้อย 8 ตัวอักษร',false); return }
  if (cfgpass.length>0&&cfgpass.length<8) { showCfgMsg('Config Password ต้องมีอย่างน้อย 8 ตัวอักษร',false); return }
  var fd=new FormData()
  fd.append('ssid',document.getElementById('c-ssid').value); fd.append('wpass',wpass); fd.append('cfgpass',cfgpass)
  fd.append('maxspeed',document.getElementById('c-maxspeed').value); fd.append('deadzone',document.getElementById('c-deadzone').value)
  fetch('/api/config/save',{method:'POST',body:fd})
    .then(function(r){if(r.ok){showCfgMsg('✓ Saved — Restarting...',true);setTimeout(closeConfig,1500)}else showCfgMsg('Error '+r.status,false)})
    .catch(function(){showCfgMsg('Error',false)})
}
function resetCfg() {
  if (!confirm('Reset to defaults?')) return
  fetch('/api/config/reset',{method:'POST'}).then(function(){showCfgMsg('↺ Reset — Restarting...',true);setTimeout(closeConfig,1500)})
}
document.getElementById('cfgModal').addEventListener('click',function(e){if(e.target===this)closeConfig()})
function doLogin() {
  var pass=document.getElementById('login-pass').value, err=document.getElementById('login-err')
  err.style.display='none'
  fetch('/config/login',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'pass='+encodeURIComponent(pass)})
    .then(function(r){
      if(r.ok){document.getElementById('loginModal').classList.remove('open');document.getElementById('login-pass').value='';openConfig()}
      else{err.style.display='block';document.getElementById('login-pass').value='';document.getElementById('login-pass').focus()}
    })
}
document.getElementById('login-pass').addEventListener('keydown',function(e){if(e.key==='Enter')doLogin()})
function toggleOTA(btn){var s=document.getElementById('ota-section'),show=s.style.display==='none';s.style.display=show?'block':'none';btn.textContent=show?'HIDE':'SHOW';btn.style.color=show?'var(--accent)':'#555';btn.style.borderColor=show?'var(--accent)':'#333'}
function toggleShow(id,btn){var input=document.getElementById(id);if(input.type==='password'){input.type='text';btn.textContent='HIDE';btn.style.color='var(--accent)';btn.style.borderColor='var(--accent)'}else{input.type='password';btn.textContent='SHOW';btn.style.color='#888';btn.style.borderColor='#333'}}
function doOTA(type,inputId,ext){
  var file=document.getElementById(inputId).files[0]
  if(!file){showCfgMsg('เลือกไฟล์ก่อน',false);return}
  if(!file.name.endsWith(ext)){showCfgMsg('ต้องเป็นไฟล์ '+ext,false);return}
  var wrap=document.getElementById('ota-progress-wrap'),bar=document.getElementById('ota-bar'),status=document.getElementById('ota-status')
  wrap.style.display='block';bar.style.width='0%';bar.style.background='var(--accent)';status.textContent='Uploading...'
  var xhr=new XMLHttpRequest();xhr.open('POST','/api/ota/'+type)
  xhr.upload.onprogress=function(e){if(e.lengthComputable){var p=Math.round(e.loaded/e.total*100);bar.style.width=p+'%';status.textContent='Uploading... '+p+'%'}}
  xhr.onload=function(){try{var res=JSON.parse(xhr.responseText);if(res.ok){bar.style.width='100%';bar.style.background='var(--green)';status.textContent='✓ Done — Restarting...'}else{bar.style.background='var(--red)';status.textContent='✗ '+(res.err||'Failed')}}catch(e){status.textContent='✗ Error'}}
  xhr.onerror=function(){if(parseInt(bar.style.width)>=100){bar.style.background='var(--green)';status.textContent='✓ Done — Restarting...';setTimeout(closeConfig,1500)}else{bar.style.background='var(--red)';status.textContent='✗ Upload failed'}}
  var fd=new FormData();fd.append('file',file);xhr.send(fd)
}
