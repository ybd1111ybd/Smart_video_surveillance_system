const params = new URLSearchParams(location.search);
const demoMode = params.has("demo");
const state = {
  alarms: [], selected: null,
  token: sessionStorage.getItem("svss_token") || "",
  socket: null,
  videoUrl: localStorage.getItem("svss_video_url") || `${location.protocol === "file:" ? "http:" : location.protocol}//${location.hostname || "127.0.0.1"}:8889/live`
};
const $ = (id) => document.getElementById(id);
const labels = { smoking: "抽烟", phone_call: "打电话", active: "待处理", acknowledged: "已确认", recovered: "已恢复", ignored: "已忽略" };
const contract = window.SvssApiContract;

function toast(message) { const node = $("toast"); node.textContent = message; node.classList.add("visible"); setTimeout(() => node.classList.remove("visible"), 2400); }
function authHeaders(extra = {}) { return { ...extra, Authorization: `Bearer ${state.token}` }; }
async function api(path, options = {}) {
  const response = await fetch(path, { ...options, headers: authHeaders(options.headers || {}) });
  if (response.status === 401) { openTokenDialog(); throw new Error("需要有效的访问令牌"); }
  const envelope = await response.json();
  if (!response.ok) throw new Error(envelope.message || `HTTP ${response.status}`);
  return contract.unwrap(envelope);
}
function setConnection(mode, text) { const node = document.querySelector(".connection"); node.className = `connection ${mode}`; $("connectionText").textContent = text; }
function openTokenDialog() { $("tokenInput").value = state.token; $("tokenDialog").showModal(); }
function typeBadge(type) { return `<span class="badge ${type}">${labels[type] || type}</span>`; }
function statusBadge(status) { return `<span class="status ${status}">${labels[status] || status}</span>`; }

function connectVideo() {
  if (demoMode) { drawDemoVideo(); return; }
  $("videoSourceLabel").textContent = state.videoUrl;
  $("videoPlaceholder").hidden = true;
  $("demoVideo").hidden = true;
  const player = $("livePlayer");
  player.hidden = false;
  player.src = state.videoUrl;
  $("videoState").textContent = "WebRTC 已加载";
  $("videoState").className = "live-state online";
}
function drawDemoVideo() {
  const canvas = $("demoVideo");
  canvas.hidden = false; $("livePlayer").hidden = true; $("videoPlaceholder").hidden = true;
  canvas.width = 1280; canvas.height = 560;
  const context = canvas.getContext("2d");
  context.fillStyle = "#18242b"; context.fillRect(0, 0, 1280, 560);
  context.fillStyle = "#25343b"; context.fillRect(0, 340, 1280, 220);
  context.fillStyle = "#435158"; context.fillRect(70, 90, 380, 250); context.fillRect(870, 120, 330, 220);
  context.fillStyle = "#607078"; for (let x = 95; x < 430; x += 62) context.fillRect(x, 115, 34, 190);
  context.fillStyle = "#9a6e42"; context.fillRect(520, 360, 280, 75); context.fillRect(555, 325, 210, 35);
  context.fillStyle = "#2d3940"; context.beginPath(); context.arc(665, 220, 38, 0, Math.PI * 2); context.fill(); context.fillRect(625, 250, 80, 170);
  context.strokeStyle = "#e05245"; context.lineWidth = 4; context.strokeRect(600, 176, 132, 255);
  context.fillStyle = "#e05245"; context.fillRect(600, 150, 190, 28);
  context.fillStyle = "#fff"; context.font = "18px sans-serif"; context.fillText("抽烟 91.0%", 610, 171);
  context.fillStyle = "#93a2aa"; context.font = "16px monospace"; context.fillText("DEMO STREAM  320x240 / 15 FPS", 32, 525);
  $("videoSourceLabel").textContent = "前端演示画面 / MediaMTX 接入后替换";
  $("videoState").textContent = "演示模式"; $("videoState").className = "live-state online";
}

function renderList() {
  const list = $("alarmList"); $("recordCount").textContent = `${state.alarms.length} 条`;
  if (!state.alarms.length) { list.innerHTML = '<div class="empty-list">当前筛选条件下没有告警</div>'; return; }
  list.innerHTML = state.alarms.map((alarm) => `<button class="alarm-row ${state.selected?.id === alarm.id ? "selected" : ""}" data-id="${alarm.id}">${typeBadge(alarm.behavior_type)}<span><strong>${alarm.device_id} / 摄像头 ${alarm.camera_id}</strong><small>${alarm.started_at}</small></span>${statusBadge(alarm.status)}</button>`).join("");
  list.querySelectorAll(".alarm-row").forEach((row) => row.addEventListener("click", () => selectAlarm(Number(row.dataset.id))));
}

function demoEvidenceUrl() {
  const canvas = document.createElement("canvas"); canvas.width = 1280; canvas.height = 720;
  const context = canvas.getContext("2d"); context.fillStyle = "#d7d9d5"; context.fillRect(0, 0, 1280, 720);
  context.fillStyle = "#a8b0aa"; context.fillRect(0, 430, 1280, 290); context.fillStyle = "#69767a"; context.fillRect(70, 80, 360, 350); context.fillRect(900, 105, 300, 325);
  context.fillStyle = "#eef0eb"; for (let x = 95; x < 410; x += 64) context.fillRect(x, 110, 38, 280);
  context.fillStyle = "#8b6545"; context.fillRect(490, 485, 330, 90); context.fillRect(530, 445, 250, 40);
  context.fillStyle = "#354249"; context.beginPath(); context.arc(660, 260, 52, 0, Math.PI * 2); context.fill(); context.fillRect(605, 310, 110, 230);
  context.fillStyle = "#c5c7c1"; context.fillRect(704, 300, 10, 50); context.fillStyle = "#f3f3ed"; context.fillRect(720, 280, 22, 8);
  context.fillStyle = "#59676d"; context.font = "18px monospace"; context.fillText("CAM-01  2026-07-16 09:32:18", 32, 686);
  return canvas.toDataURL("image/jpeg", .9);
}
async function loadEvidence(url) {
  const image = $("detailImage");
  if (image.dataset.objectUrl) URL.revokeObjectURL(image.dataset.objectUrl);
  try {
    if (demoMode) image.src = demoEvidenceUrl();
    else {
      const response = await fetch(url, { headers: authHeaders() });
      if (!response.ok) throw new Error(`HTTP ${response.status}`);
      const objectUrl = URL.createObjectURL(await response.blob()); image.dataset.objectUrl = objectUrl; image.src = objectUrl;
    }
    await image.decode(); image.alt = "告警证据图"; drawEvidenceBoxes();
  } catch (_) { image.removeAttribute("src"); image.alt = "证据图加载失败"; drawEvidenceBoxes(); }
}
function drawEvidenceBoxes() {
  const image = $("detailImage"); const canvas = $("evidenceOverlay"); const container = $("evidence");
  const width = container.clientWidth; const height = container.clientHeight; const ratio = window.devicePixelRatio || 1;
  canvas.width = Math.round(width * ratio); canvas.height = Math.round(height * ratio);
  const context = canvas.getContext("2d"); context.scale(ratio, ratio); context.clearRect(0, 0, width, height);
  if (!image.naturalWidth || !state.selected?.behaviors?.length) return;
  const scale = Math.min(width / image.naturalWidth, height / image.naturalHeight);
  const drawnWidth = image.naturalWidth * scale; const drawnHeight = image.naturalHeight * scale;
  const offsetX = (width - drawnWidth) / 2; const offsetY = (height - drawnHeight) / 2;
  state.selected.behaviors.forEach((behavior) => {
    const [x, y, boxWidth, boxHeight] = behavior.bbox; const color = behavior.type === "phone_call" ? "#e0a52c" : "#ef5547";
    const left = offsetX + x * scale; const top = offsetY + y * scale; const w = boxWidth * scale; const h = boxHeight * scale;
    context.strokeStyle = color; context.lineWidth = 3; context.strokeRect(left, top, w, h);
    const label = `${labels[behavior.type] || behavior.type} ${(behavior.confidence * 100).toFixed(1)}%`;
    context.font = "600 13px sans-serif"; const textWidth = context.measureText(label).width;
    context.fillStyle = color; context.fillRect(left, Math.max(0, top - 25), textWidth + 14, 25);
    context.fillStyle = "#fff"; context.fillText(label, left + 7, Math.max(17, top - 8));
  });
}
function renderDetail() {
  const alarm = state.selected; $("emptyDetail").hidden = Boolean(alarm); $("alarmDetail").hidden = !alarm;
  if (!alarm) return;
  $("detailType").className = `badge ${alarm.behavior_type}`; $("detailType").textContent = labels[alarm.behavior_type] || alarm.behavior_type;
  $("detailDevice").textContent = `${alarm.device_id} / 摄像头 ${alarm.camera_id}`;
  $("detailStatus").className = `status ${alarm.status}`; $("detailStatus").textContent = labels[alarm.status] || alarm.status;
  $("detailStarted").textContent = alarm.started_at; $("detailLastSeen").textContent = alarm.last_seen_at;
  $("detailConfidence").textContent = `${(alarm.max_confidence * 100).toFixed(1)}%`; $("detailOccurrences").textContent = String(alarm.occurrence_count);
  $("detectionSummary").innerHTML = (alarm.behaviors || []).map((item) => `<span class="detection-chip ${item.type}">${labels[item.type] || item.type} / ${(item.confidence * 100).toFixed(1)}%</span>`).join("") || '<span class="detection-chip">暂无检测框数据</span>';
  $("ackNote").value = alarm.note || ""; $("ackButton").disabled = alarm.status !== "active"; loadEvidence(alarm.image_url);
}

const demoAlarms = [
  { id: 12, device_id: "workshop-gate-01", camera_id: 1, behavior_type: "smoking", status: "active", started_at: "2026-07-16 09:32:18", last_seen_at: "2026-07-16 09:32:28", max_confidence: .91, occurrence_count: 3, latest_job_id: 42, image_url: "", note: "", behaviors: [{ type: "smoking", confidence: .91, bbox: [570, 170, 205, 390] }] },
  { id: 11, device_id: "warehouse-02", camera_id: 2, behavior_type: "phone_call", status: "acknowledged", started_at: "2026-07-16 09:20:03", last_seen_at: "2026-07-16 09:20:13", max_confidence: .87, occurrence_count: 2, latest_job_id: 38, image_url: "", note: "现场主管已确认", behaviors: [{ type: "phone_call", confidence: .87, bbox: [560, 165, 230, 405] }] },
  { id: 10, device_id: "workshop-gate-01", camera_id: 1, behavior_type: "smoking", status: "recovered", started_at: "2026-07-16 08:51:44", last_seen_at: "2026-07-16 08:51:54", max_confidence: .84, occurrence_count: 2, latest_job_id: 30, image_url: "", note: "", behaviors: [{ type: "smoking", confidence: .84, bbox: [570, 170, 205, 390] }] }
];
async function selectAlarm(id) {
  if (demoMode) { state.selected = demoAlarms.find((alarm) => alarm.id === id); renderList(); renderDetail(); return; }
  try {
    const alarm = contract.alarmDetail(await api(`/api/v1/alarms/${id}`));
    state.selected = { ...alarm, behaviors: alarm.detections || [] }; renderList(); renderDetail();
  } catch (error) { toast(error.message); }
}
async function refresh() {
  if (demoMode) {
    state.alarms = demoAlarms.filter((alarm) => (!$('typeFilter').value || alarm.behavior_type === $('typeFilter').value) && (!$('statusFilter').value || alarm.status === $('statusFilter').value));
    $("totalCount").textContent = "12"; $("openCount").textContent = "3"; $("smokingCount").textContent = "8"; $("phoneCount").textContent = "4";
    renderList(); if (!state.selected) selectAlarm(12); setConnection("online", "演示数据已加载"); return;
  }
  if (!state.token) { openTokenDialog(); return; }
  const query = new URLSearchParams(); if ($("typeFilter").value) query.set("type", $("typeFilter").value); if ($("statusFilter").value) query.set("status", $("statusFilter").value);
  try {
    const [summary, alarmData] = await Promise.all([api("/api/v1/dashboard/summary"), api(`/api/v1/alarms?${query}`)]);
    const alarmPage = contract.alarmPage(alarmData);
    $("totalCount").textContent = summary.total || 0; $("openCount").textContent = summary.open || 0; $("smokingCount").textContent = summary.smoking || 0; $("phoneCount").textContent = summary.phone_call || 0;
    state.alarms = alarmPage.items; if (state.selected) { const current = state.alarms.find((item) => item.id === state.selected.id); state.selected = current ? { ...current, behaviors: state.selected.behaviors } : null; }
    renderList(); renderDetail(); setConnection("online", "服务在线");
  } catch (error) { $("alarmList").innerHTML = `<div class="error-list">${error.message}</div>`; setConnection("offline", "服务异常"); }
}
function connectSocket() {
  if (demoMode) return;
  if (!state.token) return;
  if (state.socket) state.socket.close(); const protocol = location.protocol === "https:" ? "wss" : "ws";
  state.socket = new WebSocket(`${protocol}://${location.hostname}:9000/events?access_token=${encodeURIComponent(state.token)}`);
  state.socket.onopen = () => setConnection("online", "实时事件已连接");
  state.socket.onmessage = (event) => { try { const message = contract.event(JSON.parse(event.data)); if (message.event_type === "alarm.started") { toast("收到新的行为告警"); beep(); } refresh(); } catch (_) { } };
  state.socket.onclose = () => { setConnection("offline", "实时事件重连中"); setTimeout(connectSocket, 3000); };
}
function beep() { const context = new AudioContext(); const oscillator = context.createOscillator(); oscillator.frequency.value = 760; oscillator.connect(context.destination); oscillator.start(); oscillator.stop(context.currentTime + .18); }
function updateClock() { $("liveClock").textContent = new Date().toLocaleString("zh-CN", { hour12: false }); }

$("refreshButton").addEventListener("click", refresh); $("typeFilter").addEventListener("change", refresh); $("statusFilter").addEventListener("change", refresh); $("tokenButton").addEventListener("click", openTokenDialog);
$("saveToken").addEventListener("click", () => { state.token = $("tokenInput").value.trim(); sessionStorage.setItem("svss_token", state.token); setTimeout(() => { refresh(); connectSocket(); }, 0); });
$("videoSettingsButton").addEventListener("click", () => { $("videoUrlInput").value = state.videoUrl; $("videoDialog").showModal(); });
$("connectVideoButton").addEventListener("click", connectVideo); $("saveVideoUrl").addEventListener("click", () => { state.videoUrl = $("videoUrlInput").value.trim(); localStorage.setItem("svss_video_url", state.videoUrl); setTimeout(connectVideo, 0); });
$("ackButton").addEventListener("click", async () => { if (!state.selected) return; if (demoMode) { state.selected.status = "acknowledged"; state.selected.note = $("ackNote").value; renderDetail(); toast("演示告警已确认"); return; } try { state.selected = { ...await api(`/api/v1/alarms/${state.selected.id}/acknowledge`, { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify({ note: $("ackNote").value }) }), behaviors: state.selected.behaviors }; toast("告警已确认"); await refresh(); } catch (error) { toast(error.message); } });
window.addEventListener("resize", drawEvidenceBoxes);

renderList(); connectVideo(); refresh(); connectSocket(); updateClock(); setInterval(updateClock, 1000); if (!demoMode) setInterval(refresh, 15000);
