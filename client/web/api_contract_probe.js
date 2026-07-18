const contract = require("./api_contract.js");

const page = contract.alarmPage(contract.unwrap({
  version: "1.0", code: "OK", message: "success",
  data: { items: [{ id: 1 }], pagination: { limit: 50, offset: 0, count: 1, total: 1 } }
}));
if (page.items[0].id !== 1) process.exit(1);

const detail = contract.alarmDetail(contract.unwrap({
  version: "1.0", code: "OK", message: "success",
  data: { id: 1, detections: [{ type: "smoking", confidence: .9, bbox: [1, 2, 3, 4] }], events: [] }
}));
if (detail.detections[0].type !== "smoking") process.exit(2);

const jobs = contract.jobPage(contract.unwrap({
  version: "1.0", code: "OK", message: "success",
  data: { items: [{ job_id: 80, status: "completed", image_url: "/api/v1/analysis/jobs/80/image", result: { behaviors: [] } }], pagination: { limit: 8, offset: 0, count: 1, total: 80 } }
}));
if (jobs.items[0].job_id !== 80) process.exit(5);

const event = contract.event({ version: "1.0", event_id: "alarm-1-started",
  event_type: "alarm.started", occurred_at: "2026-07-17 10:00:00.000", data: { alarm_id: 1 } });
if (event.event_type !== "alarm.started") process.exit(3);

let rejected = false;
try { contract.unwrap({ version: "0.9", code: "OK", message: "success", data: {} }); }
catch (_) { rejected = true; }
if (!rejected) process.exit(4);

console.log("Web API contract probe passed: envelope, alarm/job pages, detail, version rejection");
