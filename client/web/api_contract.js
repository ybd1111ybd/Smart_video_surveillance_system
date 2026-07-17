(function (root, factory) {
  const contract = factory();
  if (typeof module === "object" && module.exports) module.exports = contract;
  else root.SvssApiContract = contract;
}(typeof self !== "undefined" ? self : this, function () {
  function object(value, name) {
    if (!value || typeof value !== "object" || Array.isArray(value)) {
      throw new Error(`${name} 必须是 JSON 对象`);
    }
    return value;
  }

  function unwrap(envelope) {
    object(envelope, "API 响应");
    if (envelope.version !== "1.0") throw new Error("服务器返回了不兼容的 JSON 协议");
    if (typeof envelope.code !== "string" || typeof envelope.message !== "string") {
      throw new Error("API 响应缺少 code/message");
    }
    if (envelope.code !== "OK") throw new Error(envelope.message || envelope.code);
    return envelope.data;
  }

  function alarmPage(data) {
    object(data, "告警分页数据");
    if (!Array.isArray(data.items)) throw new Error("告警分页缺少 items");
    object(data.pagination, "pagination");
    for (const field of ["limit", "offset", "count", "total"]) {
      if (!Number.isInteger(data.pagination[field]) || data.pagination[field] < 0) {
        throw new Error(`pagination.${field} 无效`);
      }
    }
    return data;
  }

  function alarmDetail(data) {
    object(data, "告警详情");
    if (!Number.isInteger(data.id) || data.id <= 0) throw new Error("告警详情缺少有效 id");
    if (!Array.isArray(data.detections) || !Array.isArray(data.events)) {
      throw new Error("告警详情缺少 detections/events");
    }
    for (const detection of data.detections) {
      if (!Array.isArray(detection.bbox) || detection.bbox.length !== 4) {
        throw new Error("检测结果 bbox 必须是四元素数组");
      }
    }
    return data;
  }

  function event(message) {
    object(message, "WebSocket 事件");
    if (message.version !== "1.0" || typeof message.event_type !== "string" ||
        typeof message.occurred_at !== "string") {
      throw new Error("WebSocket 事件协议无效");
    }
    object(message.data, "WebSocket data");
    return message;
  }

  return { unwrap, alarmPage, alarmDetail, event };
}));
