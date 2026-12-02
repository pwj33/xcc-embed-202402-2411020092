"use strict";

const els = {
  simulation: document.querySelector("#simulation-banner"),
  connection: document.querySelector("#connection"),
  connectionText: document.querySelector("#connection span"),
  temperature: document.querySelector("#temperature-value"),
  humidity: document.querySelector("#humidity-value"),
  temperatureMin: document.querySelector("#temperature-min"),
  temperatureMax: document.querySelector("#temperature-max"),
  humidityMin: document.querySelector("#humidity-min"),
  humidityMax: document.querySelector("#humidity-max"),
  temperatureSpark: document.querySelector("#temperature-spark"),
  humiditySpark: document.querySelector("#humidity-spark"),
  trend: document.querySelector("#trend-chart"),
  sampleCount: document.querySelector("#sample-count"),
  receivedAt: document.querySelector("#received-at"),
  sequence: document.querySelector("#sequence"),
  deviceClock: document.querySelector("#device-clock"),
  sensorStatus: document.querySelector("#sensor-status"),
  dataAge: document.querySelector("#data-age"),
  serialStatus: document.querySelector("#serial-status"),
  syncButton: document.querySelector("#sync-button"),
  syncTitle: document.querySelector("#sync-title"),
  syncMessage: document.querySelector("#sync-message"),
};

const palette = {
  mint: "#69f0d1",
  blue: "#7eb9ff",
  grid: "rgba(115, 145, 164, 0.17)",
  label: "#607786",
};

let lastState = null;
let serviceUnavailable = false;

function displayValue(value) {
  return Number.isFinite(value) ? value.toFixed(1) : "--";
}

function shortTime(value) {
  if (!value) return "--";
  const date = new Date(value);
  if (Number.isNaN(date.valueOf())) return value.replace("T", " ");
  return date.toLocaleTimeString("zh-CN", {
    hour: "2-digit",
    minute: "2-digit",
    second: "2-digit",
    hour12: false,
  });
}

function setConnection(kind, text) {
  els.connection.className = `connection ${kind}`;
  els.connectionText.textContent = text;
}

function setSyncMessage(text, kind = "") {
  els.syncMessage.textContent = text;
  els.syncMessage.className = kind;
}

function setSyncUi(sync) {
  const state = sync?.state || "idle";
  const active = ["queued", "awaiting_ack", "pending"].includes(state);
  els.syncButton.disabled = active;
  if (active) {
    els.syncTitle.textContent = "正在同步开发板时间…";
    setSyncMessage(
      state === "queued"
        ? "请求已排队，等待串口线程发送"
        : "已发送，等待开发板确认",
    );
  } else {
    els.syncTitle.textContent = "使用上位机时间校准开发板";
  }

  if (state === "confirmed") {
    setSyncMessage(`开发板已确认校时成功：${sync.confirmed_device_time}`, "success");
  } else if (state === "rejected") {
    setSyncMessage("开发板拒绝校时：完整日期时间不合法", "error");
  } else if (state === "timeout") {
    setSyncMessage("校时超时：没有收到 TIME 确认", "error");
  } else if (state === "idle") {
    setSyncMessage("开发板尚未确认校时");
  }
}

function setCanvasSize(canvas) {
  const ratio = Math.min(window.devicePixelRatio || 1, 2);
  const rect = canvas.getBoundingClientRect();
  const width = Math.max(1, Math.round(rect.width * ratio));
  const height = Math.max(1, Math.round(rect.height * ratio));
  if (canvas.width !== width || canvas.height !== height) {
    canvas.width = width;
    canvas.height = height;
  }
  const context = canvas.getContext("2d");
  context.setTransform(ratio, 0, 0, ratio, 0, 0);
  return { context, width: rect.width, height: rect.height };
}

function normalizedPath(values, width, height, padding) {
  if (!values.length) return null;
  const min = Math.min(...values);
  const max = Math.max(...values);
  const spread = max - min || 1;
  return values.map((value, index) => ({
    x: values.length === 1
      ? width / 2
      : padding + (index / (values.length - 1)) * (width - padding * 2),
    y: height - padding - ((value - min) / spread) * (height - padding * 2),
  }));
}

function drawLine(context, points, color, lineWidth = 1.6) {
  if (!points?.length) return;
  context.save();
  context.beginPath();
  context.lineWidth = lineWidth;
  context.lineCap = "round";
  context.lineJoin = "round";
  context.strokeStyle = color;
  context.shadowColor = color;
  context.shadowBlur = lineWidth > 1.8 ? 8 : 3;
  points.forEach((point, index) => {
    if (index === 0) context.moveTo(point.x, point.y);
    else context.lineTo(point.x, point.y);
  });
  context.stroke();
  context.restore();
}

function drawSparkline(canvas, values, color) {
  const { context, width, height } = setCanvasSize(canvas);
  context.clearRect(0, 0, width, height);
  if (!values.length) return;
  const points = normalizedPath(values, width, height, 8);
  const baseline = height - 5;
  context.save();
  context.beginPath();
  context.moveTo(points[0].x, baseline);
  points.forEach((point) => context.lineTo(point.x, point.y));
  context.lineTo(points.at(-1).x, baseline);
  context.closePath();
  const gradient = context.createLinearGradient(0, 0, 0, height);
  gradient.addColorStop(
    0,
    color === palette.mint
      ? "rgba(105,240,209,.16)"
      : "rgba(126,185,255,.15)",
  );
  gradient.addColorStop(1, "rgba(0,0,0,0)");
  context.fillStyle = gradient;
  context.fill();
  context.restore();
  drawLine(context, points, color, 1.8);
}

function drawTrend(history) {
  const { context, width, height } = setCanvasSize(els.trend);
  context.clearRect(0, 0, width, height);
  const padding = { left: 10, right: 10, top: 16, bottom: 31 };
  const plotHeight = height - padding.top - padding.bottom;

  context.save();
  context.strokeStyle = palette.grid;
  context.lineWidth = 1;
  context.setLineDash([3, 5]);
  for (let row = 0; row <= 4; row += 1) {
    const y = padding.top + (row / 4) * plotHeight;
    context.beginPath();
    context.moveTo(padding.left, y);
    context.lineTo(width - padding.right, y);
    context.stroke();
  }
  context.restore();

  if (!history.length) {
    context.fillStyle = palette.label;
    context.font = "12px 'Segoe UI', sans-serif";
    context.textAlign = "center";
    context.fillText("等待开发板产生有效样本", width / 2, height / 2);
    return;
  }

  const temperature = history.map((item) => item.temperature);
  const humidity = history.map((item) => item.humidity);
  const tempPoints = normalizedPath(
    temperature,
    width,
    height - padding.bottom,
    padding.top,
  );
  const humidityPoints = normalizedPath(
    humidity,
    width,
    height - padding.bottom,
    padding.top,
  );
  drawLine(context, tempPoints, palette.mint, 2.2);
  drawLine(context, humidityPoints, palette.blue, 2.2);

  context.fillStyle = palette.label;
  context.font = "11px 'Segoe UI', sans-serif";
  context.textAlign = "left";
  context.fillText(shortTime(history[0].received_at), padding.left, height - 7);
  context.textAlign = "right";
  context.fillText(
    shortTime(history.at(-1).received_at),
    width - padding.right,
    height - 7,
  );
}

function updateRanges(history) {
  if (!history.length) {
    els.temperatureMin.textContent = "--";
    els.temperatureMax.textContent = "--";
    els.humidityMin.textContent = "--";
    els.humidityMax.textContent = "--";
    return;
  }
  const temperatures = history.map((item) => item.temperature);
  const humidities = history.map((item) => item.humidity);
  els.temperatureMin.textContent = Math.min(...temperatures).toFixed(1);
  els.temperatureMax.textContent = Math.max(...temperatures).toFixed(1);
  els.humidityMin.textContent = Math.min(...humidities).toFixed(1);
  els.humidityMax.textContent = Math.max(...humidities).toFixed(1);
}

function render(state) {
  lastState = state;
  serviceUnavailable = false;
  els.simulation.hidden = !state.simulation;

  const sample = state.sample;
  els.temperature.textContent = sample ? displayValue(sample.temperature) : "--";
  els.humidity.textContent = sample ? displayValue(sample.humidity) : "--";
  els.receivedAt.textContent = sample ? sample.received_at.replace("T", " ") : "--";
  els.sequence.textContent = sample ? String(sample.seq) : "--";
  els.deviceClock.textContent = sample?.device_clock || "--";
  els.sampleCount.textContent = String(state.history.length);
  els.serialStatus.textContent = state.serial.connected
    ? `已连接 · ${state.serial.port || ""}`
    : "设备断开";

  const sensor = state.sensor;
  if (sensor.status === "error") {
    els.sensorStatus.textContent = `采集异常 · 错误码 ${sensor.error_code}`;
    els.sensorStatus.className = "error";
  } else if (sensor.status === "ok") {
    els.sensorStatus.textContent = "采集正常";
    els.sensorStatus.className = "";
  } else {
    els.sensorStatus.textContent = "等待有效数据";
    els.sensorStatus.className = "";
  }

  if (state.quality.age_seconds == null) {
    els.dataAge.textContent = "--";
    els.dataAge.className = "";
  } else {
    els.dataAge.textContent = `${state.quality.age_seconds.toFixed(1)} 秒前`;
    els.dataAge.className = state.quality.stale ? "stale" : "";
  }

  if (!state.serial.connected) {
    setConnection("offline", "设备断开 · 保留最后数据");
  } else if (!sample) {
    setConnection("waiting", "串口已连接 · 等待有效数据");
  } else if (state.quality.stale) {
    setConnection("stale", "数据已过期 · 超过 7 秒无有效样本");
  } else if (sensor.status === "error") {
    setConnection("error", "采集异常 · 当前显示上次有效读数");
  } else {
    setConnection("live", "实时连接 · 每秒刷新");
  }

  updateRanges(state.history);
  drawSparkline(
    els.temperatureSpark,
    state.history.map((item) => item.temperature),
    palette.mint,
  );
  drawSparkline(
    els.humiditySpark,
    state.history.map((item) => item.humidity),
    palette.blue,
  );
  drawTrend(state.history);
  setSyncUi(state.sync);
}

function showServiceUnavailable() {
  serviceUnavailable = true;
  setConnection("unavailable", "HTTP 服务不可用 · 保留最后数据");
  setSyncMessage("无法连接上位机服务，不能确认校时", "error");
  els.syncButton.disabled = true;
}

async function refresh() {
  try {
    const response = await fetch("/api/state", { cache: "no-store" });
    if (!response.ok) throw new Error(`HTTP ${response.status}`);
    render(await response.json());
    els.syncButton.disabled =
      !lastState?.serial.connected ||
      ["queued", "awaiting_ack", "pending"].includes(lastState?.sync?.state);
  } catch {
    showServiceUnavailable();
  }
}

async function requestSync() {
  els.syncButton.disabled = true;
  els.syncTitle.textContent = "正在提交校时请求…";
  setSyncMessage("请求尚未到达开发板");
  try {
    const response = await fetch("/api/sync", {
      method: "POST",
      cache: "no-store",
      headers: { "Content-Type": "application/json" },
      body: "{}",
    });
    const body = await response.json();
    if (response.status !== 202) {
      throw new Error(body.message || `HTTP ${response.status}`);
    }
    setSyncMessage(`请求 ${body.request_id} 已排队，等待开发板 TIME 确认`);
  } catch (error) {
    setSyncMessage(`校时请求失败：${error.message}`, "error");
    els.syncButton.disabled = false;
  }
}

els.syncButton.addEventListener("click", requestSync);
window.addEventListener("resize", () => {
  if (lastState) render(lastState);
  else if (serviceUnavailable) showServiceUnavailable();
});

refresh();
setInterval(refresh, 1000);
