"use strict";

const $ = (selector) => document.querySelector(selector);
const all = (selector) => [...document.querySelectorAll(selector)];
const bridge = window.chrome.webview;
const modes = ["chinese", "english", "caps"];
const labels = ["中", "En", "A"];
const shapes = ["dot", "ring", "triangle", "square", "text", "custom"];
let strings;

function localize(locale) {
  const next = translations[locale] || translations.en;
  if (strings === next) return;
  strings = next;
  document.documentElement.lang = locale;
  for (const el of all("[data-i18n]")) el.textContent = strings[el.dataset.i18n];
  for (const attr of ["aria-label", "title", "placeholder"]) {
    const key = "data-i18n-" + attr;
    for (const el of all("[" + key + "]")) el.setAttribute(attr, strings[el.getAttribute(key)]);
  }
}

const palette = ["#16D5B1", "#39A1FF", "#A58CFF", "#FF7196", "#FFB02E", "#7FCA60", "#CCD6E3", "#586678"];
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
  if (name.startsWith("#")) {
    b.title = name;
    b.setAttribute("aria-label", name);
  } else {
    b.dataset.i18nTitle = name;
    b.dataset.i18nAriaLabel = name;
  }
  b.onclick = action;
  $(parent).append(b);
  return b;
}
for (const key of shapes) {
  const b = button(".xc-shapes", key, () => (key === "custom" ? openArt() : set("shape" + mode, key)));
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
  note.textContent = disabled ? strings.paused : hidden ? strings.hidden : strings.tryTyping;
  mark.style.display = hidden ? "none" : "flex";
  if (!hidden && data.when === "switch") {
    timer = setTimeout(() => {
      mark.style.display = "none";
      note.textContent = strings.replay;
    }, 1000);
  }
}

function notice(status) {
  const line = $("#notice");
  line.textContent = strings[status] || strings.ready;
  line.dataset.error = String(status.endsWith("Error") || status === "reserved" || status === "invalid");
  $("#result").textContent = line.textContent;
  $("#result").dataset.error = line.dataset.error;
}

function render() {
  localize(data.locale);
  const dark = data.theme === "system" ? data.dark === "1" : data.theme === "dark";
  document.documentElement.style.colorScheme = dark ? "dark" : "light";
  $(".xc-preview").classList.toggle("xc-light", data.light === "1");
  $(".xc-enabled").textContent = data.enabled === "1" ? strings.on : strings.off;
  all("[data-mode]").forEach((b, i) => b.setAttribute("aria-pressed", i === mode));
  for (const el of fields) {
    const key = el.dataset.field;
    const value = data[key];
    if (el.type === "checkbox") el.checked = value === "1";
    else el.value = value;
    if (el.type === "range") {
      el.style.setProperty("--progress", ((value - el.min) * 100) / (el.max - el.min) + "%");
      el.setAttribute("aria-valuetext", value + " " + strings.pixels);
      $("[data-out=" + key + "]").value = value + " px";
    }
  }
  const shape = data["shape" + mode],
    color = data["color" + mode];
  $(".xc-list").classList.toggle("custom", shape === "custom");
  $("#location").textContent =
    data.portable === "1" ? strings.file : "%LOCALAPPDATA%\\XCaret\\settings.ini";
  $("#style-name").textContent = strings.marker.replace("{mode}", strings[modes[mode]]);
  symbol($(".xc-detail-title .xc-glyph"), shape, color, 14);
  all(".xc-shapes button").forEach((b) => {
    symbol(b.firstElementChild, b.dataset.shape, color, 15);
    b.setAttribute("aria-pressed", b.dataset.shape === shape);
  });
  all(".xc-palette button").forEach((b) => b.setAttribute("aria-pressed", b.dataset.color === color));
  picker.value = color;
  hex.value = color;
  $(".xc-swatch").style.background = color;
  $(".xc-reset span").textContent = data.undo === "1" ? strings.undo : strings.reset;
  mark.dataset.side = data.side;
  mark.style.setProperty("--gap", data.gap + "px");
  symbol(mark.firstElementChild, shape, color, data.size);
  positionCaret();
  showPreview();
}

function set(key, value) {
  if (!data || data[key] === String(value)) return;
  if (key === "portable" || key === "language") {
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
const edit = button(".xc-list", "editArt", openArt);
edit.id = "edit-art";
edit.dataset.i18n = "replaceArt";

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
  $("#custom-title").textContent = strings.artTitle.replace("{mode}", strings[modes[mode]]);
  artNote(strings.embedded);
  $("#custom").showModal();
}
$("#browse").onclick = () => source.click();
source.onchange = async () => {
  const file = source.files[0];
  if (!file) return;
  source.value = glyph.value = "";
  const id = ++revision;
  if (file.size > 5 * 1024 * 1024) return artNote(strings.large, true);
  const url = URL.createObjectURL(file);
  const img = new Image();
  artNote(strings.reading, true);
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
    if ($("#apply-art").disabled) artNote(strings.transparent, true);
  } catch {
    if (id === revision) artNote(strings.unreadable, true);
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
  artNote(strings.symbolHint);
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

bridge.postMessage("ready");
