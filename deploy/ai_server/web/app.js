const params = new URLSearchParams(location.search);
const demoMode = params.has("demo");
const state = {
  alarms: [], selected: null, captures: [], selectedCaptureId: null, captureUrls: new Map(),
  token: sessionStorage.getItem("svss_token") || "",
  socket: null,
  videoUrl: localStorage.getItem("svss_video_url") || `${location.protocol === "file:" ? "http:" : location.protocol}//${location.hostname || "127.0.0.1"}:8889/live`
};
const $ = (id) => document.getElementById(id);
const labels = { smoking: "抽烟", phone_call: "打电话", active: "待处理", acknowledged: "已确认", recovered: "已恢复", ignored: "已忽略", queued: "排队中", running: "分析中", completed: "已完成", failed: "失败", expired: "已过期" };
const contract = window.SvssApiContract;

function toast(message) { const node = $("toast"); node.textContent = message; node.classList.add("visible"); setTimeout(() => node.classList.remove("visible"), 2400); }
function authHeaders(extra = {}) { return { ...extra, Authorization: `Bearer ${state.token}` }; }
async function api(path, options = {}) {
  const response = await fetch(path, { ...options, headers: authHeaders(options.headers || {}) });
  if (response.status === 401) { openTokenDialog(); throw new Error("需要有效的访问密码"); }
  const envelope = await response.json();
  if (!response.ok) { const error = new Error(envelope.message || `HTTP ${response.status}`); error.code = envelope.code; throw error; }
  return contract.unwrap(envelope);
}
function setConnection(mode, text) { const node = document.querySelector(".connection"); node.className = `connection ${mode}`; $("connectionText").textContent = text; }
function openTokenDialog() { $("tokenInput").value = state.token; $("tokenDialog").showModal(); }
function typeBadge(type) { return `<span class="badge ${type}">${labels[type] || type}</span>`; }
function statusBadge(status) { return `<span class="status ${status}">${labels[status] || status}</span>`; }
function escapeHtml(value) { return String(value ?? "").replace(/[&<>"']/g, (character) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[character])); }

function connectVideo() {
  if (demoMode) { drawDemoVideo(); return; }
  $("videoSourceLabel").textContent = state.videoUrl;
  $("videoPlaceholder").hidden = true;
  $("demoVideo").hidden = true;
  const player = $("livePlayer");
  player.hidden = false;
  player.onload = () => { $("videoState").textContent = "WebRTC 已连接"; $("videoState").className = "live-state online"; };
  player.onerror = () => { $("videoState").textContent = "视频连接失败"; $("videoState").className = "live-state error"; };
  player.src = state.videoUrl;
  $("videoState").textContent = "正在连接视频";
  $("videoState").className = "live-state";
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

function captureBehaviors(job) { return Array.isArray(job.result?.behaviors) ? job.result.behaviors : []; }
function captureSummary(job) {
  const behaviors = captureBehaviors(job);
  if (behaviors.length) return behaviors.map((item) => labels[item.type] || item.type).join("、");
  if (job.status === "completed") return "未发现违规";
  if (job.status === "failed") return job.error_message || "分析失败";
  return labels[job.status] || job.status;
}
async function captureImageUrl(job) {
  if (state.captureUrls.has(job.job_id)) return state.captureUrls.get(job.job_id);
  if (demoMode) {
    const demoUrl = demoEvidenceUrl(); state.captureUrls.set(job.job_id, demoUrl); return demoUrl;
  }
  if (!job.image_url) throw new Error("图片尚未就绪");
  const response = await fetch(job.image_url, { headers: authHeaders() });
  if (!response.ok) throw new Error(`HTTP ${response.status}`);
  const blob = await response.blob();
  if (!blob.type.startsWith("image/")) throw new Error("服务器未返回图片");
  const url = URL.createObjectURL(blob); state.captureUrls.set(job.job_id, url); return url;
}
async function loadCaptureThumbnail(job) {
  const image = $(`captureImage-${job.job_id}`);
  if (!image || (!job.image_url && !demoMode)) return;
  try { image.src = await captureImageUrl(job); image.classList.add("loaded"); }
  catch (_) { image.alt = "抓拍图片加载失败"; }
}
function renderCaptures() {
  const grid = $("captureGrid"); $("captureCount").textContent = `${state.captures.length} 张`;
  $("clearCapturesButton").disabled = state.captures.length === 0;
  const activeIds = new Set(state.captures.map((job) => job.job_id));
  for (const [jobId, url] of state.captureUrls) {
    if (!activeIds.has(jobId)) { if (url.startsWith("blob:")) URL.revokeObjectURL(url); state.captureUrls.delete(jobId); }
  }
  if (!state.captures.length) { grid.innerHTML = '<div class="empty-captures">尚未收到周期抓拍</div>'; return; }
  grid.innerHTML = state.captures.map((job) => {
    const detected = captureBehaviors(job).length > 0;
    return `<button type="button" class="capture-card" data-job-id="${job.job_id}"><span class="capture-media"><img id="captureImage-${job.job_id}" alt="抓拍 ${job.job_id}"><span class="job-status ${job.status}">${escapeHtml(labels[job.status] || job.status)}</span></span><span class="capture-info"><strong>${escapeHtml(job.device_id)} / 摄像头 ${job.camera_id}</strong><small>${escapeHtml(job.captured_at || job.created_at)}</small><span class="capture-result ${detected ? "detected" : ""}">${escapeHtml(captureSummary(job))}</span></span></button>`;
  }).join("");
  grid.querySelectorAll(".capture-card").forEach((card) => card.addEventListener("click", () => openCapture(Number(card.dataset.jobId))));
  state.captures.forEach(loadCaptureThumbnail);
}
async function openCapture(jobId) {
  const job = state.captures.find((item) => item.job_id === jobId); if (!job) return;
  state.selectedCaptureId = jobId;
  $("captureDialogTitle").textContent = `${job.device_id} / 摄像头 ${job.camera_id}`;
  $("captureDialogMeta").textContent = `${job.captured_at || job.created_at} · ${labels[job.status] || job.status}`;
  const behaviors = captureBehaviors(job);
  $("captureDialogResult").innerHTML = behaviors.map((item) => { const typeClass = item.type === "smoking" || item.type === "phone_call" ? item.type : ""; return `<span class="detection-chip ${typeClass}">${escapeHtml(labels[item.type] || item.type)} / ${(Number(item.confidence || 0) * 100).toFixed(1)}%</span>`; }).join("") || `<span class="detection-chip">${escapeHtml(captureSummary(job))}</span>`;
  const image = $("captureDialogImage"); image.removeAttribute("src"); image.alt = "正在加载周期抓拍";
  $("captureDialog").showModal();
  try { image.src = await captureImageUrl(job); image.alt = "周期抓拍原图"; }
  catch (error) { image.alt = "抓拍图片加载失败"; toast(`抓拍图片加载失败：${error.message}`); }
}

function forgetCaptureUrl(jobId) {
  const url = state.captureUrls.get(jobId);
  if (url?.startsWith("blob:")) URL.revokeObjectURL(url);
  state.captureUrls.delete(jobId);
}

async function deleteSelectedCapture() {
  const jobId = state.selectedCaptureId;
  if (!jobId || !window.confirm("确定删除这张抓拍及其分析任务？告警正在使用的证据不会被删除。")) return;
  if (demoMode) {
    const index = demoCaptures.findIndex((job) => job.job_id === jobId);
    if (index >= 0) demoCaptures.splice(index, 1);
    $("captureDialog").close(); state.selectedCaptureId = null; forgetCaptureUrl(jobId);
    toast("抓拍已删除"); await refresh(); return;
  }
  try {
    await api(`/api/v1/analysis/jobs/${jobId}`, { method: "DELETE" });
    $("captureDialog").close(); state.selectedCaptureId = null; forgetCaptureUrl(jobId);
    toast("抓拍已删除"); await refresh();
  } catch (error) {
    if (error.code === "job_in_use") toast("该抓拍是告警证据，请先处理或删除对应告警");
    else if (error.code === "job_not_terminal") toast("抓拍仍在排队或分析中，暂时不能删除");
    else toast(error.message);
  }
}

async function clearAllCaptures() {
  if (!window.confirm("确定清除全部可删除抓拍？告警证据和正在处理的任务将保留。")) return;
  if (demoMode) {
    demoCaptures.splice(0, demoCaptures.length);
    state.selectedCaptureId = null; $("captureDialog").close(); toast("全部抓拍已清除");
    await refresh(); return;
  }
  try {
    const result = await api("/api/v1/analysis/jobs", { method: "DELETE" });
    state.selectedCaptureId = null; $("captureDialog").close();
    const protectedText = result.protected ? `，保留 ${result.protected} 条告警证据` : "";
    toast(`已清除 ${result.deleted} 张抓拍${protectedText}`); await refresh();
  } catch (error) { toast(error.message); }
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
    let source;
    if (demoMode) source = demoEvidenceUrl();
    else {
      const response = await fetch(url, { headers: authHeaders() });
      if (!response.ok) throw new Error(`HTTP ${response.status}`);
      const blob = await response.blob();
      if (!blob.type.startsWith("image/")) throw new Error(`无效图片类型 ${blob.type || "unknown"}`);
      source = URL.createObjectURL(blob); image.dataset.objectUrl = source;
    }
    await new Promise((resolve, reject) => {
      image.onload = resolve;
      image.onerror = () => reject(new Error("浏览器无法解码 JPEG"));
      image.src = source;
    });
    image.alt = "告警证据图"; drawEvidenceBoxes();
  } catch (error) {
    image.removeAttribute("src"); image.alt = "证据图加载失败"; drawEvidenceBoxes();
    toast(`证据图加载失败：${error.message}`);
  }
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
  $("ackNote").value = alarm.note || "";
  $("ackButton").disabled = alarm.status !== "active";
  $("ackButton").textContent = alarm.status === "active" ? "确认处理" : "已处理";
  $("deleteAlarmButton").disabled = false;
  loadEvidence(alarm.image_url);
}

const demoAlarms = [
  { id: 12, device_id: "workshop-gate-01", camera_id: 1, behavior_type: "smoking", status: "active", started_at: "2026-07-16 09:32:18", last_seen_at: "2026-07-16 09:32:28", max_confidence: .91, occurrence_count: 3, latest_job_id: 42, image_url: "", note: "", behaviors: [{ type: "smoking", confidence: .91, bbox: [570, 170, 205, 390] }] },
  { id: 11, device_id: "warehouse-02", camera_id: 2, behavior_type: "phone_call", status: "acknowledged", started_at: "2026-07-16 09:20:03", last_seen_at: "2026-07-16 09:20:13", max_confidence: .87, occurrence_count: 2, latest_job_id: 38, image_url: "", note: "现场主管已确认", behaviors: [{ type: "phone_call", confidence: .87, bbox: [560, 165, 230, 405] }] },
  { id: 10, device_id: "workshop-gate-01", camera_id: 1, behavior_type: "smoking", status: "recovered", started_at: "2026-07-16 08:51:44", last_seen_at: "2026-07-16 08:51:54", max_confidence: .84, occurrence_count: 2, latest_job_id: 30, image_url: "", note: "", behaviors: [{ type: "smoking", confidence: .84, bbox: [570, 170, 205, 390] }] }
];
const demoCaptures = [
  { job_id: 45, device_id: "workshop-gate-01", camera_id: 1, status: "completed", captured_at: "2026-07-16 09:34:40", image_url: "demo", result: { behaviors: [] } },
  { job_id: 44, device_id: "workshop-gate-01", camera_id: 1, status: "completed", captured_at: "2026-07-16 09:34:10", image_url: "demo", result: { behaviors: [{ type: "smoking", confidence: .91, bbox: [570, 170, 205, 390] }] } },
  { job_id: 43, device_id: "warehouse-02", camera_id: 2, status: "completed", captured_at: "2026-07-16 09:33:40", image_url: "demo", result: { behaviors: [] } }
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
    state.captures = demoCaptures;
    $("totalCount").textContent = String(demoAlarms.length); $("openCount").textContent = String(demoAlarms.filter((alarm) => alarm.status === "active").length); $("smokingCount").textContent = String(demoAlarms.filter((alarm) => alarm.behavior_type === "smoking").length); $("phoneCount").textContent = String(demoAlarms.filter((alarm) => alarm.behavior_type === "phone_call").length); $("deleteAllButton").disabled = demoAlarms.length === 0;
    renderCaptures(); renderList(); if (!state.selected && state.alarms.length) selectAlarm(state.alarms[0].id); setConnection("online", "演示数据已加载"); return;
  }
  if (!state.token) { openTokenDialog(); return; }
  const query = new URLSearchParams(); if ($("typeFilter").value) query.set("type", $("typeFilter").value); if ($("statusFilter").value) query.set("status", $("statusFilter").value);
  try {
    const [summary, alarmData, captureData] = await Promise.all([api("/api/v1/dashboard/summary"), api(`/api/v1/alarms?${query}`), api("/api/v1/analysis/jobs?limit=8&offset=0")]);
    const alarmPage = contract.alarmPage(alarmData);
    const capturePage = contract.jobPage(captureData);
    $("totalCount").textContent = summary.total || 0; $("openCount").textContent = summary.open || 0; $("smokingCount").textContent = summary.smoking || 0; $("phoneCount").textContent = summary.phone_call || 0; $("deleteAllButton").disabled = !summary.total;
    state.captures = capturePage.items; state.alarms = alarmPage.items; if (state.selected) { const current = state.alarms.find((item) => item.id === state.selected.id); state.selected = current ? { ...current, behaviors: state.selected.behaviors } : null; }
    renderCaptures(); renderList(); renderDetail(); setConnection("online", "服务在线");
    if (!state.selected && state.alarms.length) await selectAlarm(state.alarms[0].id);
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

async function deleteSelectedAlarm() {
  if (!state.selected || !window.confirm("确定删除当前告警记录？分析任务和证据照片将保留。")) return;
  if (demoMode) {
    const index = demoAlarms.findIndex((alarm) => alarm.id === state.selected.id);
    if (index >= 0) demoAlarms.splice(index, 1);
    state.selected = null; toast("告警已删除"); await refresh(); return;
  }
  try {
    await api(`/api/v1/alarms/${state.selected.id}`, { method: "DELETE" });
    state.selected = null; toast("告警已删除"); await refresh();
  } catch (error) { toast(error.message); }
}

async function deleteAllAlarms() {
  if (!window.confirm("确定删除全部告警记录？此操作不可撤销，分析任务和证据照片将保留。")) return;
  if (demoMode) {
    demoAlarms.splice(0, demoAlarms.length); state.selected = null; toast("全部告警已删除"); await refresh(); return;
  }
  try {
    const result = await api("/api/v1/alarms", { method: "DELETE" });
    state.selected = null; toast(`已删除 ${result.deleted} 条告警`); await refresh();
  } catch (error) { toast(error.message); }
}

$("refreshButton").addEventListener("click", refresh); $("typeFilter").addEventListener("change", refresh); $("statusFilter").addEventListener("change", refresh); $("deleteAllButton").addEventListener("click", deleteAllAlarms); $("tokenButton").addEventListener("click", openTokenDialog);
$("saveToken").addEventListener("click", () => { state.token = $("tokenInput").value.trim(); sessionStorage.setItem("svss_token", state.token); setTimeout(() => { refresh(); connectSocket(); }, 0); });
$("videoSettingsButton").addEventListener("click", () => { $("videoUrlInput").value = state.videoUrl; $("videoDialog").showModal(); });
$("connectVideoButton").addEventListener("click", connectVideo); $("saveVideoUrl").addEventListener("click", () => { state.videoUrl = $("videoUrlInput").value.trim(); localStorage.setItem("svss_video_url", state.videoUrl); setTimeout(connectVideo, 0); });
$("ackButton").addEventListener("click", async () => { if (!state.selected) return; if (demoMode) { state.selected.status = "acknowledged"; state.selected.note = $("ackNote").value; renderDetail(); toast("演示告警已确认"); return; } try { state.selected = { ...await api(`/api/v1/alarms/${state.selected.id}/acknowledge`, { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify({ note: $("ackNote").value }) }), behaviors: state.selected.behaviors }; toast("告警已确认"); await refresh(); } catch (error) { toast(error.message); } });
$("deleteAlarmButton").addEventListener("click", deleteSelectedAlarm);
$("deleteCaptureButton").addEventListener("click", deleteSelectedCapture);
$("clearCapturesButton").addEventListener("click", clearAllCaptures);
$("captureDialog").addEventListener("close", () => { state.selectedCaptureId = null; });
window.addEventListener("resize", drawEvidenceBoxes);

renderCaptures(); renderList(); connectVideo(); refresh(); connectSocket(); updateClock(); setInterval(updateClock, 1000); if (!demoMode) setInterval(refresh, 15000);
