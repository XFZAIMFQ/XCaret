"use strict";

const $ = (selector) => document.querySelector(selector);
const all = (selector) => [...document.querySelectorAll(selector)];
const bridge = window.chrome.webview;
const names = ["中文", "英文", "大写"];
const labels = ["中", "En", "A"];
const shapes = {
  dot: "实心圆",
  ring: "空心圆",
  triangle: "三角形",
  square: "方形",
  text: "文字",
  custom: "自定义图案",
};
const palette = ["#16D5B1", "#39A1FF", "#A58CFF", "#FF7196", "#FFB02E", "#7FCA60", "#CCD6E3", "#586678"];
const messages = {
  moved: "已切换配置保存位置",
  exported: "配置已导出",
  exportError: "导出失败，请检查目标目录权限",
  locationError: "切换失败，仍使用原位置。请检查目录写入权限。",
  reserved: "请另选一个 INI 文件，避开自动保存路径",
  ready: "更改会自动保存",
  saving: "正在保存…",
  saved: "已自动保存",
  saveError: "无法保存更改，请检查本地数据目录的权限",
  startupError: "无法更改登录启动项，请检查当前用户的权限",
  invalid: "设置值无效，已恢复原值",
};
const fields = all("[data-field]");
const editor = $(".xc-input");
const caret = $(".xc-caret");
const mark = $(".xc-live");
const hex = $("#hex");
const picker = $("#picker");
let data,
  timer,
  mode = 0,
  edited = false;

function button(parent, name, action) {
  const b = document.createElement("button");
  b.title = name;
  b.setAttribute("aria-label", name);
  b.onclick = action;
  $(parent).append(b);
  return b;
}
for (const [key, name] of Object.entries(shapes)) {
  const b = button(".xc-shapes", name, () => (key === "custom" ? openArt() : set("shape" + mode, key)));
  b.dataset.shape = key;
  const symbol = document.createElement("span");
  symbol.className = "xc-glyph";
  b.append(symbol);
}
for (const color of palette) {
  const b = button(".xc-palette", color, () => set("color" + mode, color));
  b.dataset.color = color;
  b.style.setProperty("--sw", color);
}

function symbol(node, shape, color, size) {
  node.dataset.shape = shape;
  node.style.setProperty("--sw", color);
  node.style.setProperty("--d", size + "px");
  node.textContent = shape === "text" ? labels[mode] : "";
  if (shape === "custom") {
    const image = data["image" + mode];
    if (image) {
      const canvas = document.createElement("canvas");
      canvas.width = canvas.height = 48;
      restore(canvas, image);
      node.append(canvas);
    } else node.textContent = "+";
    return;
  }
  const [r, g, b] = [1, 3, 5].map((i) => parseInt(color.slice(i, i + 2), 16));
  node.style.color = r * 30 + g * 59 + b * 11 > 15000 ? "#142132" : "#fff";
}

function example() {
  if (edited) return;
  editor.value = ["你好，世界！", "Hello, world!", "HELLO, WORLD!"][mode];
  const index = mode === 0 ? 3 : 7;
  editor.setSelectionRange(index, index);
}

// The native process only receives named preferences. Sample text stays in this page.
function positionCaret() {
  const box = $(".xc-edit"),
    measure = $(".xc-measure");
  measure.textContent = editor.value;
  box.style.width = Math.ceil(measure.getBoundingClientRect().width + 2) + "px";
  const offset = editor.selectionDirection === "backward" ? editor.selectionStart : editor.selectionEnd;
  measure.textContent = editor.value.slice(0, offset);
  const x = measure.getBoundingClientRect().width - editor.scrollLeft;
  caret.style.left = Math.max(0, Math.min(box.clientWidth, x)) + "px";
}
function showPreview() {
  clearTimeout(timer);
  const note = $(".xc-note");
  const disabled = data.enabled === "0";
  const hidden = disabled || (data.when === "chinese" && mode !== 0);
  note.textContent = disabled ? "标记已暂停" : hidden ? "仅在中文状态下显示" : "点击引号内的文字试打";
  mark.style.display = hidden ? "none" : "flex";
  if (!hidden && data.when === "switch") {
    timer = setTimeout(() => {
      mark.style.display = "none";
      note.textContent = "点击上方状态可再次预览";
    }, 1000);
  }
}

function notice(status) {
  const line = $("#notice");
  line.textContent = messages[status] || messages.ready;
  line.dataset.error = String(status.endsWith("Error") || status === "reserved" || status === "invalid");
  $("#result").textContent = line.textContent;
  $("#result").dataset.error = line.dataset.error;
}

function render() {
  const dark = data.theme === "system" ? data.dark === "1" : data.theme === "dark";
  document.documentElement.style.colorScheme = dark ? "dark" : "light";
  $(".xc-preview").classList.toggle("xc-light", data.light === "1");
  $(".xc-enabled").textContent = data.enabled === "1" ? "已开启" : "已关闭";
  all("[data-mode]").forEach((b, i) => b.setAttribute("aria-pressed", i === mode));
  for (const el of fields) {
    const key = el.dataset.field;
    const value = data[key];
    if (el.type === "checkbox") el.checked = value === "1";
    else el.value = value;
    if (el.type === "range") {
      el.style.setProperty("--progress", ((value - el.min) * 100) / (el.max - el.min) + "%");
      el.setAttribute("aria-valuetext", value + " 像素");
      $("[data-out=" + key + "]").value = value + " px";
    }
  }
  const shape = data["shape" + mode],
    color = data["color" + mode];
  $(".xc-list").classList.toggle("custom", shape === "custom");
  $("#location").textContent =
    data.portable === "1" ? "XCaret.exe 同目录下的 XCaret.ini" : "%LOCALAPPDATA%\\XCaret\\settings.ini";
  $("#style-name").textContent = names[mode] + "标记";
  symbol($(".xc-detail-title .xc-glyph"), shape, color, 14);
  all(".xc-shapes button").forEach((b) => {
    symbol(b.firstElementChild, b.dataset.shape, color, 15);
    b.setAttribute("aria-pressed", b.dataset.shape === shape);
  });
  all(".xc-palette button").forEach((b) => b.setAttribute("aria-pressed", b.dataset.color === color));
  picker.value = color;
  hex.value = color;
  $(".xc-swatch").style.background = color;
  $(".xc-reset span").textContent = data.undo === "1" ? "撤销恢复" : "恢复标记默认值";
  mark.dataset.side = data.side;
  mark.style.setProperty("--gap", data.gap + "px");
  symbol(mark.firstElementChild, shape, color, data.size);
  positionCaret();
  showPreview();
}

function set(key, value) {
  if (!data || data[key] === String(value)) return;
  if (key === "portable") {
    bridge.postMessage(key + "=" + value);
    return;
  }
  if (key !== "startup") data.undo = "0";
  data[key] = String(value);
  render();
  notice("saving");
  bridge.postMessage(key + "=" + value);
}

for (const field of fields) {
  field.addEventListener("input", () =>
    set(field.dataset.field, field.type === "checkbox" ? Number(field.checked) : field.value),
  );
}
all("[data-mode]").forEach(
  (b, i) =>
    (b.onclick = () => {
      mode = i;
      example();
      render();
    }),
);
$(".xc-paper").onclick = () => set("light", data.light === "1" ? 0 : 1);
$(".xc-reset").onclick = () => {
  bridge.postMessage(data.undo === "1" ? "undo" : "reset");
};
picker.oninput = () => set("color" + mode, picker.value.toUpperCase());
hex.onkeydown = (event) => {
  if (event.key === "Escape") hex.value = data["color" + mode];
  if (event.key === "Enter" || event.key === "Escape") hex.blur();
};
hex.onchange = () => {
  if (/^#?[a-f0-9]{6}$/i.test(hex.value.trim())) {
    const color = "#" + hex.value.trim().replace("#", "").toUpperCase();
    set("color" + mode, color);
  } else notice("invalid");
  hex.value = data["color" + mode];
};
editor.oninput = () => {
  edited = true;
  positionCaret();
};
["keyup", "scroll", "click", "focus", "pointerup"].forEach((type) =>
  editor.addEventListener(type, positionCaret),
);
document.addEventListener("selectionchange", () => {
  if (document.activeElement === editor) positionCaret();
});
new ResizeObserver(positionCaret).observe($(".xc-preview"));

bridge.addEventListener("message", (event) => {
  const next = Object.fromEntries(
    event.data
      .trim()
      .split("\n")
      .map((line) => line.split("=")),
  );
  if (next.version !== "1") return;
  const changed = !data || Object.keys(next).some((k) => k !== "status" && next[k] !== data[k]);
  data = next;
  // Saving acknowledgements must not interrupt typing or restart the one-second timer.
  if (changed || next.status === "locationError") render();
  notice(next.status);
  document.body.classList.add("ready");
});
example();
bridge.postMessage("ready");

$("#about").onclick = () => $("#info").showModal();
$("#close-info").onclick = () => $("#info").close();

$("#config").onclick = () => $("#storage").showModal();
$("#done").onclick = () => $("#storage").close();
$("#export").onclick = () => bridge.postMessage("export");

const sample = $("#sample"),
  ctx = sample.getContext("2d", { willReadFrequently: true });
const source = $("#source"),
  glyph = $("#glyph");
let revision = 0;
const edit = button(".xc-list", "编辑自定义图案", openArt);
edit.id = "edit-art";
edit.textContent = "更换图案或符号…";

function restore(canvas, image) {
  const pixels = new Uint8ClampedArray(48 * 48 * 4);
  for (let i = 0; i < pixels.length; i++) pixels[i] = parseInt(image.slice(2 * i, 2 * i + 2), 16);
  canvas.getContext("2d").putImageData(new ImageData(pixels, 48, 48), 0, 0);
}

function artNote(message, error = false) {
  $("#art-note").textContent = message;
  $("#art-note").dataset.error = String(error);
  $("#apply-art").disabled =
    error || !ctx.getImageData(0, 0, 48, 48).data.some((v, i) => i % 4 === 3 && v);
}
function openArt() {
  ++revision;
  source.value = glyph.value = "";
  ctx.clearRect(0, 0, 48, 48);
  const image = data["image" + mode];
  if (image) restore(sample, image);
  $("#custom-title").textContent = names[mode] + " · 自定义标记";
  artNote("图案将嵌入配置，保留透明背景。");
  $("#custom").showModal();
}
$("#browse").onclick = () => source.click();
source.onchange = async () => {
  const file = source.files[0];
  if (!file) return;
  source.value = glyph.value = "";
  const id = ++revision;
  if (file.size > 5 * 1024 * 1024) return artNote("请选择不超过 5 MB 的图片。", true);
  const url = URL.createObjectURL(file);
  const img = new Image();
  artNote("正在读取图片…", true);
  try {
    img.src = url;
    await img.decode();
    if (id !== revision) return;
    const scale = 48 / Math.max(img.naturalWidth, img.naturalHeight);
    const w = img.naturalWidth * scale,
      h = img.naturalHeight * scale;
    ctx.clearRect(0, 0, 48, 48);
    ctx.imageSmoothingQuality = "high";
    ctx.drawImage(img, (48 - w) / 2, (48 - h) / 2, w, h);
    artNote(file.name);
    if ($("#apply-art").disabled) artNote("图片完全透明，请更换图片。", true);
  } catch {
    if (id === revision) artNote("无法读取图片，请尝试 PNG、ICO 或 SVG。", true);
  } finally {
    URL.revokeObjectURL(url);
  }
};
glyph.oninput = () => {
  ++revision;
  const value = glyph.value.trim();
  ctx.clearRect(0, 0, 48, 48);
  ctx.fillStyle = data["color" + mode];
  ctx.font = '38px "Segoe UI Emoji","Segoe UI Symbol",sans-serif';
  ctx.textAlign = "center";
  ctx.textBaseline = "middle";
  ctx.fillText(value, 24, 24, 46);
  artNote("建议使用单个符号。普通字符沿用当前标记颜色。");
};
$("#apply-art").onclick = () => {
  const hex = Array.from(ctx.getImageData(0, 0, 48, 48).data, (v) =>
    v.toString(16).padStart(2, "0"),
  ).join("");
  data["shape" + mode] = "custom";
  data["image" + mode] = hex;
  data.undo = "0";
  render();
  notice("saving");
  bridge.postMessage("image" + mode + "=" + hex);
  $("#custom").close();
};
$("#cancel-art").onclick = () => $("#custom").close();
