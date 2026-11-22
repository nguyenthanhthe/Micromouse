/* Bộ điều khiển chính của Team 16 · UET Micromouse Command Hub. */
(function () {
  "use strict";

  const CM_PER_COUNT = 6.2831853 * 1.71 / 840;
  const WHEEL_TRACK = 7.2;
  const DRIVE_MAX_CMS = 75;
  const START_HEADING = Math.PI / 2;
  const TOF_LABEL = ["L40", "L10", "R10", "R40"];
  const PAGES = ["run", "map", "sensors", "log", "params"];

  const $ = id => document.getElementById(id);
  const store = {
    get(k) { try { return localStorage.getItem(k); } catch (e) { return null; } },
    set(k, v) { try { localStorage.setItem(k, v); } catch (e) {} },
  };

  let last = null;
  let pose = { x: 19.5, y: -7.0, th: START_HEADING };
  let trail = [];
  let yawOffset = 0;
  let yawLast = 0;
  function resetPose(keepYaw) {
    pose = { x: 19.5, y: -7.0, th: START_HEADING };
    trail = [];
    yawOffset = keepYaw ? yawLast : 0;
  }
  let tseqPrev = null;
  let fsmPrev = null;
  let wheelV = { l: 0, r: 0 };
  let hist = [];
  let histIdx = -1;
  let chipPrev = 0;
  let hubAlive = false;
  let lastMsg = 0;
  let estopFailed = false;

  let mapData = null;
  let runPhotoImg = null;
  let runPhotoUrl = null;
  const runView = window.MapRenderer.createViewState();

  /* ==================== Theme ==================== */
  const COL = {};
  function loadColors() {
    const cs = getComputedStyle(document.documentElement);
    for (const k of ["bg", "panel", "sunken", "border", "select", "text", "ok", "warn", "danger", "primary", "dim", "dim2", "zone", "edge", "cube", "cube-line"]) {
      COL[k] = cs.getPropertyValue("--" + k).trim();
    }
  }

  const themeBtn = $("btn-theme");
  const SUN_ICO = `<svg class="ico" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M4.93 4.93l1.41 1.41M17.66 17.66l1.41 1.41M2 12h2M20 12h2M4.93 19.07l1.41-1.41M17.66 6.34l1.41-1.41"/></svg>`;
  const MOON_ICO = `<svg class="ico" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z"/></svg>`;

  function applyTheme(theme) {
    document.documentElement.dataset.theme = theme;
    loadColors();
    themeBtn.innerHTML = theme === "dark" ? SUN_ICO : MOON_ICO;
    const label = theme === "dark" ? "Chuyển sang giao diện sáng" : "Chuyển sang giao diện tối";
    themeBtn.title = label;
    themeBtn.setAttribute("aria-label", label);
  }
  applyTheme(document.documentElement.dataset.theme);
  themeBtn.addEventListener("click", () => {
    const next = document.documentElement.dataset.theme === "dark" ? "light" : "dark";
    applyTheme(next);
    store.set("mm-theme", next);
  });
  matchMedia("(prefers-color-scheme: light)").addEventListener("change", e => {
    if (!store.get("mm-theme")) applyTheme(e.matches ? "light" : "dark");
  });

  /* ==================== Dialogs chuẩn HTML5 ==================== */
  function askText({ title, label, defaultValue }) {
    return new Promise(resolve => {
      const dlg = $("dlg-input");
      const opener = document.activeElement;
      $("dlg-input-title").textContent = title || "Nhập thông tin";
      $("dlg-input-label").textContent = label || "Giá trị";
      const inp = $("dlg-input-field");
      inp.value = defaultValue || "";
      const cleanup = val => {
        dlg.close();
        if (opener && opener.focus) opener.focus();
        resolve(val);
      };
      $("dlg-input-ok").onclick = () => cleanup(inp.value.trim() || null);
      $("dlg-input-cancel").onclick = () => cleanup(null);
      $("dlg-input-close").onclick = () => cleanup(null);
      dlg.oncancel = e => { e.preventDefault(); cleanup(null); };
      inp.onkeydown = e => {
        if (e.isComposing || e.keyCode === 229) return;
        if (e.key === "Enter") { e.preventDefault(); cleanup(inp.value.trim() || null); }
      };
      dlg.showModal();
      inp.focus();
      inp.select();
    });
  }

  function askConfirm({ title, message }) {
    return new Promise(resolve => {
      const dlg = $("dlg-confirm");
      const opener = document.activeElement;
      $("dlg-confirm-title").textContent = title || "Xác nhận";
      $("dlg-confirm-msg").textContent = message || "";
      const cleanup = val => {
        dlg.close();
        if (opener && opener.focus) opener.focus();
        resolve(val);
      };
      $("dlg-confirm-ok").onclick = () => cleanup(true);
      $("dlg-confirm-cancel").onclick = () => cleanup(false);
      $("dlg-confirm-close").onclick = () => cleanup(false);
      dlg.oncancel = e => { e.preventDefault(); cleanup(false); };
      dlg.showModal();
      $("dlg-confirm-ok").focus();
    });
  }

  /* ==================== Terminal & Bộ lọc Log ==================== */
  const tlog = $("termlog");
  let logFilter = "all";

  function applyLogFilter() {
    for (const node of tlog.children) {
      if (logFilter === "all") node.style.display = "";
      else node.style.display = node.classList.contains(logFilter) ? "" : "none";
    }
    tlog.scrollTop = tlog.scrollHeight;
  }

  function tprint(text, cls) {
    const d = document.createElement("div");
    d.className = cls || "chip";
    d.textContent = new Date().toTimeString().slice(0, 8) + "  " + text;
    if (logFilter !== "all" && !d.classList.contains(logFilter)) d.style.display = "none";
    tlog.appendChild(d);
    while (tlog.childNodes.length > 600) tlog.removeChild(tlog.firstChild);
    tlog.scrollTop = tlog.scrollHeight;
  }

  document.querySelectorAll(".log-filter").forEach(btn => {
    btn.addEventListener("click", () => {
      logFilter = btn.dataset.filter;
      document.querySelectorAll(".log-filter").forEach(b => b.classList.toggle("active-tool", b === btn));
      applyLogFilter();
    });
  });
  $("btn-log-clear").addEventListener("click", () => { tlog.innerHTML = ""; });
  $("btn-log-copy").addEventListener("click", async () => {
    const lines = Array.from(tlog.children).filter(n => n.style.display !== "none").map(n => n.textContent).join("\n");
    try {
      await navigator.clipboard.writeText(lines);
      tprint("Đã sao chép nhật ký vào clipboard.", "ack");
    } catch (e) {
      tprint("Không sao chép được clipboard: " + e.message, "warn");
    }
  });

  async function postJson(url, body, timeoutMs) {
    const r = await fetch(url, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(body || {}),
      signal: AbortSignal.timeout(timeoutMs),
    });
    return r.json();
  }

  async function sendCmd(cmd, timeoutMs = 6000) {
    tprint("> " + cmd, "in");
    try {
      const j = await postJson("/api/cmd", { cmd }, timeoutMs);
      if (!j.ok) tprint("LỖI: " + (j.error || (j.reply || []).join(" ")), "err");
      else if (!cmd.startsWith("$")) (j.reply || []).forEach(l => tprint(l, "ack"));
      else if (j.connected === false) tprint("Xe chưa kết nối: lệnh chưa tới xe", "err");
      else if (!(j.reply || []).length && !(last && last.ble.mock)) tprint("Chưa thấy xe trả lời sau 2 s", "warn");
      return j;
    } catch (e) {
      tprint("Không gửi được, Hub không trả lời: " + e.message, "err");
      return { ok: false, reply: [], error: String(e) };
    }
  }

  document.querySelectorAll("button[data-cmd]").forEach(b => {
    b.addEventListener("click", () => sendCmd(b.dataset.cmd));
  });

  $("btn-line-thr").addEventListener("click", () => {
    const v = Math.round(Number($("line-thr-in").value));
    if (v >= 100 && v <= 4000) sendCmd("$SET,LINE_THR," + v);
    else tprint("Ngưỡng phải nằm trong khoảng 100..4000 ADC", "err");
  });

  $("btn-reset-trail").addEventListener("click", () => {
    resetPose(true);
    drawRunMap();
  });
  $("rec-alert-ok").addEventListener("click", () => { $("rec-alert").hidden = true; });

  $("btn-pull").addEventListener("click", async () => {
    const b = $("btn-pull");
    b.dataset.busy = "1";
    b.disabled = true;
    await sendCmd("path pull", 60000);
    delete b.dataset.busy;
    refreshActions();
    await loadMap();
    if (document.body.dataset.page === "map") studio.loadMap(mapData ? mapData.map_id : null, false);
  });

  function lineClass(l) {
    if (/NAK|refused|timeout|RECOVERY|FAULT|từ chối/i.test(l)) return "err";
    if (/^\$?ACK|FINISH|^# hub: .* ok/.test(l)) return "ack";
    if (/^# hub|WARN/.test(l)) return "warn";
    return "chip";
  }

  function recAlert(l) {
    const box = $("rec-alert");
    if (/REC refused/.test(l)) {
      const why = (/REC refused: ([^.]*)/.exec(l) || [])[1] || "";
      $("rec-alert-text").textContent = "ĐƯỜNG MỚI CHƯA ĐƯỢC LƯU" + (why ? " (" + why + ")" : "") +
        ": xe vẫn giữ đường cũ, bấm Chạy sẽ chạy đường cũ. Bấm Y về ARMED, bấm BACK để BẮT ĐẦU ghi, lái, dừng hẳn, rồi bấm BACK để lưu.";
      box.hidden = false;
    } else if (/^# REC: taught path/.test(l)) {
      box.hidden = true;
    }
  }

  function onChipLines(lines) {
    for (const l of lines) {
      if (l.startsWith("$ (mock)")) continue;
      tprint(l, lineClass(l));
      parseRunResult(l);
      recAlert(l);
    }
  }

  function parseRunResult(l) {
    const fin = /^# FINISH t=([\d.]+)s.*xte_max=(-?\d+)mm end=(-?\d+),(-?\d+)mm(?: tof_fix=(-?\d+)mm n=(\d+))?/.exec(l);
    const rec = fin ? null : /^# RECOVERY \(([^)]*)\)/.exec(l);
    if (!fin && !rec) return;
    const st = $("res-state");
    st.textContent = fin ? "Về đích" : "Dừng: " + rec[1];
    st.className = "v " + (fin ? "ok" : "bad");
    $("res-time").textContent = new Date().toTimeString().slice(0, 8);
    $("res-t").textContent = fin ? fin[1] + " s" : "--";
    $("res-xte").textContent = fin ? fin[2] + " mm" : "--";
    $("res-end").textContent = fin ? `${fin[3]}, ${fin[4]} mm` : "--";
    const fix = fin ? [fin[5], fin[6]] : (/tof_fix=(-?\d+)mm n=(\d+)/.exec(l) || []).slice(1);
    $("res-fix").textContent = fix[0] !== undefined ? `${fix[0]} mm, ${fix[1]} lần` : "--";
  }

  /* ==================== Bản đồ trang Chạy xe & Studio ==================== */
  const LAYERS = [
    ["photo", "Ảnh chụp sân", true],
    ["cubes", "Khối cố định", true],
    ["random", "Vật cản ngẫu nhiên (Lượt 2)", true],
    ["taught", "Đường đã lái", true],
    ["golden", "Đường golden", false],
    ["parts", "Vạch chia phần", false],
    ["tof", "Tia ToF", true],
    ["grid", "Lưới tọa độ", true],
  ];
  const layerOn = {};
  let savedLayers = {};
  try { savedLayers = JSON.parse(store.get("mm-layers")) || {}; } catch (e) {}
  for (const [key, label, def] of LAYERS) {
    layerOn[key] = key in savedLayers ? !!savedLayers[key] : def;
    const w = document.createElement("label");
    const c = document.createElement("input");
    c.type = "checkbox";
    c.checked = layerOn[key];
    c.addEventListener("change", () => {
      layerOn[key] = c.checked;
      store.set("mm-layers", JSON.stringify(layerOn));
    });
    w.append(c, label);
    $("layers").append(w);
  }

  function syncRunPhoto(url) {
    if (!url) {
      runPhotoImg = null;
      runPhotoUrl = null;
      return;
    }
    if (url === runPhotoUrl && runPhotoImg) return;
    runPhotoUrl = url;
    const img = new Image();
    img.onload = () => { runPhotoImg = img; };
    img.src = url + (url.includes("?") ? "&" : "?") + "_r=" + Date.now();
  }

  function renderRunMapControls() {
    if (!mapData) return;
    const sel = $("run-map-select");
    sel.innerHTML = "";
    for (const m of (mapData.maps || [])) {
      sel.add(new Option(`${m.name} (${m.cube_count})`, m.id));
    }
    sel.value = mapData.active_map_id || "official";
    $("run-map-badge").textContent = mapData.source === "photo" ? "Ảnh thực tế" : (mapData.source === "custom" ? "Tùy chỉnh" : "Chuẩn 12/10");
    $("mini-map").textContent = mapData.map_name || "Chuẩn 12/10";

    const clr = mapData.clearance;
    const clrEl = $("run-clearance");
    if (clr && typeof clr.min_clearance_cm === "number") {
      clrEl.textContent = `Khe hở: ${clr.min_clearance_cm.toFixed(1)} cm`;
      clrEl.className = "map-badge " + (clr.min_clearance_cm <= 0 ? "clearance-bad" : (clr.min_clearance_cm < 2.5 ? "clearance-warn" : "clearance-ok"));
    } else {
      clrEl.textContent = "Khe hở: --";
      clrEl.className = "map-badge";
    }

    // Nút chọn nhanh vị trí bốc thăm Lượt 2
    const bar = $("run-random-btns");
    bar.innerHTML = "";
    const placed = mapData.random_placed;
    const makeBtn = (label, pt) => {
      const b = document.createElement("button");
      b.type = "button";
      b.className = "btn sm";
      const on = pt === null ? !placed : (placed && Math.hypot(placed[0] - pt[0], placed[1] - pt[1]) < 1.0);
      if (on) b.classList.add("active-tool");
      b.textContent = label;
      b.addEventListener("click", async () => {
        try {
          const mid = mapData.active_map_id || "official";
          const res = await fetch(`/api/maps/${mid}`, {
            method: "PUT",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({ random_placed: pt }),
          }).then(r => r.json());
          if (!res.ok) throw new Error(res.error);
          await loadMap();
          if (document.body.dataset.page === "map") studio.loadMap(mid, false);
        } catch (e) {
          tprint("Không cập nhật được khối ngẫu nhiên: " + e.message, "err");
        }
      });
      bar.appendChild(b);
    };
    makeBtn("Chưa đặt", null);
    (mapData.random || []).forEach((pt, idx) => {
      const zone = pt[1] > 60 ? "Ô4" : "Ô5";
      makeBtn(`?${idx + 1} ${zone}`, pt);
    });
  }

  async function loadMap() {
    try {
      const r = await fetch("/api/map");
      if (!r.ok) {
        const why = r.status === 404 ? "Hub đang chạy bản cũ: khởi động lại server.py" : "Lỗi tải bản đồ (" + r.status + ")";
        $("map-source").textContent = why;
        tprint(why, "warn");
        return;
      }
      mapData = await r.json();
      syncRunPhoto(mapData.photo_url);
      renderRunMapControls();
      const notes = [];
      notes.push(`${mapData.map_name} · ${mapData.cubes.length} khối`);
      if (mapData.random_placed) notes.push(`Ngẫu nhiên Lượt 2: (${mapData.random_placed[0]}, ${mapData.random_placed[1]}) cm`);
      else notes.push("Lượt 2: 1 khối ngẫu nhiên tại Ô 4 hoặc Ô 5");
      notes.push(mapData.taught ? "Đường lái mẫu: " + mapData.taught.name : "Chưa tải đường lái mẫu");
      $("map-source").textContent = notes.join(" · ");
      $("map-summary").textContent = notes.join(". ");
    } catch (e) {
      $("map-source").textContent = "Không tải được dữ liệu bản đồ từ Hub";
    }
  }

  $("run-map-select").addEventListener("change", async e => {
    try {
      const res = await postJson(`/api/maps/${e.target.value}/activate`, {}, 4000);
      if (!res.ok) throw new Error(res.error);
      await loadMap();
    } catch (err) {
      tprint("Lỗi đổi bản đồ: " + err.message, "err");
    }
  });
  $("btn-open-studio").addEventListener("click", () => { location.hash = "#map"; });

  const runCanvas = $("map");
  window.MapRenderer.attachPanZoom(runCanvas, runView);
  $("run-zoom-in").addEventListener("click", () => { runView.zoom = Math.min(4, runView.zoom * 1.2); });
  $("run-zoom-out").addEventListener("click", () => { runView.zoom = Math.max(0.75, runView.zoom / 1.2); });
  $("run-zoom-reset").addEventListener("click", () => { runView.zoom = 1; runView.panX = 0; runView.panY = 0; });

  runCanvas.addEventListener("pointermove", ev => {
    const rect = runCanvas.getBoundingClientRect();
    const tf = window.MapRenderer.computeTransform(rect.width, rect.height, runView);
    const ax = tf.invX(ev.clientX - rect.left);
    const ay = tf.invY(ev.clientY - rect.top);
    const zp = window.MapRenderer.arenaZoneAndPart(ax, ay);
    $("run-cursor").textContent = `X ${ax.toFixed(1)} · Y ${ay.toFixed(1)} cm · ${zp.zone}${zp.part ? " · P" + zp.part : ""}`;
  });

  function tofColor(cm) {
    if (cm >= 255) return COL.dim2;
    if (cm < 25) return COL.danger;
    if (cm < 60) return COL.warn;
    return COL.ok;
  }

  function drawRunMap() {
    window.MapRenderer.drawArena(runCanvas, {
      colors: COL,
      view: runView,
      mapData,
      photoImg: runPhotoImg,
      photoOpacity: mapData ? mapData.photo_opacity : 0.72,
      layers: layerOn,
      trail,
      pose,
      telemetry: last ? last.telemetry : null,
      line: last ? last.line : null,
      tofColor,
    });
    $("pose-read").textContent = `x ${pose.x.toFixed(1)}  y ${pose.y.toFixed(1)} cm  θ ${(pose.th * 180 / Math.PI).toFixed(0)}°`;
  }

  const studio = window.MapStudio.createStudio({
    colors: () => COL,
    tprint,
    postJson,
    askText,
    askConfirm,
    onMapChanged: async () => { await loadMap(); },
  });

  /* ==================== Điều hướng trang ==================== */
  function showPage() {
    const want = location.hash.slice(1);
    const page = PAGES.includes(want) ? want : "run";
    document.body.dataset.page = page;
    document.querySelectorAll(".page").forEach(p => p.classList.toggle("active", p.id === "p-" + page));
    document.querySelectorAll(".nav").forEach(a => {
      const on = a.getAttribute("href") === "#" + page;
      a.classList.toggle("active", on);
      if (on) a.setAttribute("aria-current", "page");
      else a.removeAttribute("aria-current");
    });
    if (page === "params" && hubAlive) prLoad();
    if (page === "map") studio.loadMap(mapData ? mapData.active_map_id : null, false);
    tlog.scrollTop = tlog.scrollHeight;
  }

  /* ==================== Trang Tham số ==================== */
  const prBody = $("pr-body"), prNote = $("pr-note"), pfList = $("pf-list");
  let prValues = {}, prProfiles = {}, prGroupsCache = [];

  function prSay(t) { prNote.textContent = t; }
  function prProfilesShow() {
    pfList.innerHTML = "";
    Object.keys(prProfiles).sort().forEach(n => pfList.add(new Option(n, n)));
  }

  async function prSet(name, value, input) {
    prSay("Đang gửi " + name + " ...");
    const j = await sendCmd("$SET," + name + "," + value);
    const bad = (j.reply || []).find(l => /NAK,SET/.test(l));
    if (bad || !j.ok) {
      prSay(name + ": xe từ chối (" + (bad || j.error) + "). Xe phải dừng và giá trị trong khoảng cho phép.");
      if (input && prValues[name] !== undefined) input.value = prValues[name];
      return false;
    }
    prValues[name] = value;
    prSay(name + " = " + value + " trên xe. Chưa lưu: tắt nguồn sẽ mất, bấm Lưu vào xe để giữ.");
    return true;
  }

  function prRender(groups) {
    prGroupsCache = groups || prGroupsCache;
    const q = ($("pr-search").value || "").trim().toLowerCase();
    prBody.innerHTML = "";
    const known = new Set();
    const row = p => {
      known.add(p.name);
      const hay = `${p.name} ${p.label || ""} ${p.help || ""}`.toLowerCase();
      if (q && !hay.includes(q)) return false;
      const w = document.createElement("label");
      w.className = "prrow";
      const t = document.createElement("span");
      t.textContent = p.label;
      t.title = p.help || p.name;
      const i = document.createElement("input");
      i.type = "number";
      i.step = p.step || "any";
      i.value = prValues[p.name] ?? "";
      if (p.min !== undefined) i.min = p.min;
      if (p.max !== undefined) i.max = p.max;
      i.dataset.name = p.name;
      i.addEventListener("change", () => { if (i.value !== "") prSet(p.name, parseFloat(i.value), i); });
      const u = document.createElement("span");
      u.textContent = p.unit || "";
      w.append(t, i, u);
      prBody.append(w);
      return true;
    };
    prGroupsCache.forEach(g => {
      const h = document.createElement("h3");
      h.textContent = g.title;
      prBody.append(h);
      let any = false;
      g.params.forEach(p => { if (row(p)) any = true; });
      if (!any) h.remove();
    });
    const extra = Object.keys(prValues).filter(n => !known.has(n));
    if (extra.length) {
      const h = document.createElement("h3");
      h.textContent = "Khác";
      prBody.append(h);
      let any = false;
      extra.forEach(n => { if (row({ name: n, label: n })) any = true; });
      if (!any) h.remove();
    }
  }

  async function prLoad() {
    prSay("Đang đọc từ xe ...");
    try {
      const r = await (await fetch("/api/params")).json();
      prValues = r.values;
      prProfiles = r.profiles;
      prRender(r.groups);
      prProfilesShow();
      prSay(Object.keys(prValues).length ? "" : "Chưa đọc được tham số: kiểm tra kết nối xe rồi bấm Đọc từ xe.");
    } catch (e) { prSay("Không đọc được: Hub không trả lời."); }
  }

  $("pr-search").addEventListener("input", () => prRender(prGroupsCache));
  $("pr-read").addEventListener("click", prLoad);
  $("pr-save").addEventListener("click", async () => {
    const j = await sendCmd("$SAVE");
    const ok = (j.reply || []).some(l => /ACK,SAVE/.test(l));
    prSay(ok ? "Đã lưu trên xe, tắt nguồn vẫn còn." : "Chưa thấy xác nhận lưu: xe phải ở ARMED. Xem Nhật ký, thử lại.");
  });
  $("pr-def").addEventListener("click", async () => {
    await sendCmd("$DEF");
    await prLoad();
    prSay("Đã về giá trị trong firmware. Bản đã lưu vẫn còn cho tới khi bấm Lưu vào xe.");
  });
  $("pf-save").addEventListener("click", async () => {
    const name = await askText({ title: "Lưu hồ sơ tham số", label: "Tên hồ sơ", defaultValue: pfList.value || "" });
    if (!name) return;
    try {
      const r = await postJson("/api/profiles", { name, values: prValues }, 3000);
      prProfiles = r.profiles;
      prProfilesShow();
      pfList.value = name;
      prSay("Đã lưu hồ sơ " + name + " trên máy tính.");
    } catch (e) { prSay("Không lưu được: Hub không trả lời."); }
  });
  $("pf-del").addEventListener("click", async () => {
    if (!pfList.value) return;
    const ok = await askConfirm({ title: "Xoá hồ sơ", message: "Xoá hồ sơ tham số \"" + pfList.value + "\"?" });
    if (!ok) return;
    try {
      const r = await postJson("/api/profiles", { name: pfList.value, values: null }, 3000);
      prProfiles = r.profiles;
      prProfilesShow();
    } catch (e) { prSay("Không xoá được: Hub không trả lời."); }
  });
  $("pf-apply").addEventListener("click", async () => {
    const want = prProfiles[pfList.value];
    if (!want) return;
    const changed = Object.keys(want).filter(n => n in prValues && want[n] !== prValues[n]);
    for (const n of changed) {
      if (!await prSet(n, want[n], null)) break;
    }
    await prLoad();
    prSay(changed.length ? "Đã áp dụng " + changed.length + " giá trị. Bấm Lưu vào xe để giữ." : "Xe đã đúng với hồ sơ này.");
  });

  /* IME-safe Enter cho ô lệnh */
  const tin = $("termin");
  tin.addEventListener("keydown", e => {
    if (e.isComposing || e.keyCode === 229) return;
    if (e.key === "Enter" && tin.value.trim()) {
      e.preventDefault();
      hist.push(tin.value.trim());
      histIdx = hist.length;
      sendCmd(tin.value.trim());
      tin.value = "";
    } else if (e.key === "ArrowUp") {
      if (histIdx > 0) tin.value = hist[--histIdx];
      e.preventDefault();
    } else if (e.key === "ArrowDown") {
      tin.value = (++histIdx < hist.length) ? hist[histIdx] : (histIdx = hist.length, "");
      e.preventDefault();
    }
  });

  /* ==================== E-STOP & Lái tay ==================== */
  $("estop").addEventListener("click", async () => {
    try {
      const j = await postJson("/api/estop", {}, 1000);
      if (!j.ok) throw new Error("Hub từ chối");
      estopFailed = false;
      tprint("E-STOP đã chốt. Bấm Nhả phanh (tay cầm: A) để nhả", "warn");
    } catch (e) {
      estopFailed = true;
      tprint("E-STOP KHÔNG tới được Hub", "err");
    }
    refreshAlert();
  });
  $("release").addEventListener("click", () => sendCmd("release"));

  let tuningInteracting = false;
  async function applyTuning(speed_limit, steer_expo) {
    try {
      const res = await postJson("/api/tuning", { speed_limit, steer_expo }, 2000);
      if (res && res.ok) {
        if (speed_limit !== undefined) {
          $("val-cap-pct").textContent = res.speed_limit;
          $("val-cap-cms").textContent = Math.round(DRIVE_MAX_CMS * res.speed_limit / 100);
          $("tune-summary").textContent = `Trần ${res.speed_limit}% · ${Math.round(DRIVE_MAX_CMS * res.speed_limit / 100)} cm/s`;
        }
        if (steer_expo !== undefined) {
          $("val-expo").textContent = Number(res.steer_expo).toFixed(1);
        }
      }
    } catch (e) {
      tprint("Lỗi chỉnh tốc độ: " + e.message, "err");
    }
  }

  const rCap = $("range-cap"), rExpo = $("range-expo");
  if (rCap) {
    rCap.addEventListener("input", e => {
      tuningInteracting = true;
      const val = parseInt(e.target.value, 10);
      $("val-cap-pct").textContent = val;
      $("val-cap-cms").textContent = Math.round(DRIVE_MAX_CMS * val / 100);
    });
    rCap.addEventListener("change", e => {
      tuningInteracting = false;
      applyTuning(parseInt(e.target.value, 10), undefined);
    });
  }
  if (rExpo) {
    rExpo.addEventListener("input", e => {
      tuningInteracting = true;
      $("val-expo").textContent = Number(e.target.value).toFixed(1);
    });
    rExpo.addEventListener("change", e => {
      tuningInteracting = false;
      applyTuning(undefined, parseFloat(e.target.value));
    });
  }
  document.querySelectorAll(".btn-preset").forEach(btn => {
    btn.addEventListener("click", () => {
      const cap = parseInt(btn.dataset.cap, 10);
      if (rCap) rCap.value = cap;
      $("val-cap-pct").textContent = cap;
      $("val-cap-cms").textContent = Math.round(DRIVE_MAX_CMS * cap / 100);
      applyTuning(cap, undefined);
    });
  });
  $("cap-pill").addEventListener("click", () => {
    if (document.body.dataset.page !== "run") location.hash = "#run";
    setTimeout(() => {
      const card = $("card-tuning");
      if (card) card.scrollIntoView({ behavior: "smooth", block: "center" });
    }, 80);
  });

  /* ==================== ToF & Telemetry WebSocket ==================== */
  const tofFills = [], tofVals = [], miniTof = [];
  for (let i = 0; i < 4; i++) {
    const row = document.createElement("div");
    row.className = "tofrow";
    row.innerHTML = `<span class="k">${TOF_LABEL[i]}</span><div class="tofbar"><div></div></div><span class="v">--</span>`;
    $("tofrows").appendChild(row);
    tofFills.push(row.querySelector(".tofbar>div"));
    tofVals.push(row.children[2]);

    const c = document.createElement("div");
    c.innerHTML = `${TOF_LABEL[i]}<b>--</b>`;
    $("mini-tof").appendChild(c);
    miniTof.push(c.querySelector("b"));
  }

  let ws = null;
  function connect() {
    ws = new WebSocket((location.protocol === "https:" ? "wss://" : "ws://") + location.host + "/ws");
    ws.onmessage = ev => onStatus(JSON.parse(ev.data));
    ws.onclose = () => { ws = null; setHub(false); setTimeout(connect, 1000); };
  }

  function setHub(alive) {
    if (alive === hubAlive) return;
    hubAlive = alive;
    if (alive) {
      tprint("Đã kết nối Team 16 · UET Hub", "ack");
      estopFailed = false;
      if (!mapData) loadMap();
      if (document.body.dataset.page === "params") prLoad();
    } else {
      tprint("Mất Hub: mọi số trên trang không còn cập nhật", "err");
    }
    refreshLink();
  }
  setInterval(() => { if (hubAlive && performance.now() - lastMsg > 2000) setHub(false); }, 500);

  function refreshLink() {
    const ble = last ? last.ble : null;
    const connected = hubAlive && ble && ble.state === "connected";
    const age = ble ? ble.telemetry_age_ms : null;
    const fresh = connected && age !== null && age < 1000;
    const pill = $("link-pill");
    pill.className = "pill " + (!hubAlive ? "bad" : fresh ? "ok" : "warn");
    $("ble-state").textContent = !hubAlive ? "Mất Hub" : !ble ? "Đang nối Hub" :
      !connected ? "Xe chưa nối (" + ble.state + ")" : !fresh ? "Không có telemetry" :
      ble.mock ? "Xe ảo" : "Đã kết nối";
    $("hz").textContent = fresh ? (last.telemetry_hz || 0).toFixed(0) + " Hz" : "";
    document.body.classList.toggle("stale", !fresh);
    refreshActions();
    refreshAlert();
  }

  function refreshActions() {
    const ble = last ? last.ble : null;
    const can = hubAlive && ble && ble.state === "connected";
    const st = last && last.telemetry ? last.telemetry.state : "";
    document.querySelectorAll(".act").forEach(b => { b.disabled = !can; });
    const pull = $("btn-pull");
    if (pull.dataset.busy || st === "RUN" || st === "START_DELAY") pull.disabled = true;
    $("btn-run").classList.toggle("primary", st === "ARMED");
    $("btn-resume").classList.toggle("primary", st === "RECOVERY");
  }

  function refreshAlert() {
    const el = $("alert");
    const est = last ? last.arbitrator.estop : false;
    let bad = "";
    if (!hubAlive) {
      bad = "Hub không chạy: E-STOP và mọi nút trên trang này KHÔNG tới được xe. Xe đang tự chạy phải tắt nguồn bằng công tắc.";
    } else if (estopFailed) {
      bad = "E-STOP vừa bấm không tới được Hub: tắt nguồn xe nếu xe đang chạy.";
    } else if (est && last.ble.state !== "connected") {
      bad = "E-STOP mới chốt trên Hub nhưng BLE đang ngắt. Tắt nguồn xe nếu xe đang chạy.";
    }
    const notes = last ? (last.hints || []).filter(h => !/tay cầm/i.test(h)) : [];
    el.textContent = bad || notes.join(" · ");
    el.classList.toggle("bad", !!bad);
    el.classList.toggle("show", !!(bad || notes.length));
  }

  const fmtDeg = v => (v >= 0 ? "+" : "") + v.toFixed(1) + "°";

  function onStatus(d) {
    last = d;
    lastMsg = performance.now();
    const t = d.telemetry, ble = d.ble, arb = d.arbitrator;
    setHub(true);

    if (d.chip_total < chipPrev) chipPrev = 0;
    const fresh = Math.min(d.chip_total - chipPrev, d.chip_log.length);
    if (fresh > 0) onChipLines(d.chip_log.slice(-fresh));
    chipPrev = d.chip_total;

    refreshLink();

    $("cap").textContent = `${arb.speed_limit}% · ${Math.round(DRIVE_MAX_CMS * arb.speed_limit / 100)} cm/s`;
    if (!tuningInteracting && arb) {
      if (rCap) {
        rCap.value = arb.speed_limit;
        $("val-cap-pct").textContent = arb.speed_limit;
        $("val-cap-cms").textContent = Math.round(DRIVE_MAX_CMS * arb.speed_limit / 100);
        $("tune-summary").textContent = `Trần ${arb.speed_limit}% · ${Math.round(DRIVE_MAX_CMS * arb.speed_limit / 100)} cm/s`;
      }
      if (rExpo && arb.steer_expo !== undefined) {
        rExpo.value = arb.steer_expo;
        $("val-expo").textContent = Number(arb.steer_expo).toFixed(1);
      }
    }

    const est = $("estop");
    est.classList.toggle("latched", !!arb.estop);
    est.textContent = arb.estop ? "ĐÃ CHỐT E-STOP" : "E-STOP";
    $("release").classList.toggle("show", !!arb.estop);

    const pad = $("pad-pill");
    const padOk = arb.xbox_connected;
    pad.className = "pill live " + (padOk ? "ok" : "warn");
    $("xbs").textContent = padOk ? "Tay cầm: " + (arb.input === "web" ? "Trình duyệt" : "USB") : "Chưa có tay cầm";
    pad.title = (d.hints || []).find(h => /tay cầm/i.test(h)) || "Nguồn tay cầm";

    if (t) {
      $("vbat").textContent = t.vbat_v.toFixed(1);
      const pct = Math.max(0, Math.min(1, (t.vbat_v - 6.0) / 2.4));
      $("vfill").style.width = (pct * 100).toFixed(0) + "%";
      $("vfill").style.background = pct < 0.25 ? "var(--danger)" : "var(--ok)";
      const chip = $("fsm-chip");
      chip.textContent = t.state;
      chip.className = "pill live s-" + t.state;
      $("sw3-chip").classList.toggle("down", !!t.btn_sw3);

      if (t.state === "START_DELAY" && fsmPrev === "ARMED") {
        resetPose(false);
      }
      fsmPrev = t.state;
      if (d.arena) {
        pose.x = d.arena.pose.x;
        pose.y = d.arena.pose.y;
      }
      integrate(t, ble.mock ? 0.05 : 0.1);

      tofFills.forEach((el, i) => {
        const cm = t.tof_cm[i];
        el.style.width = Math.min(100, cm / 150 * 100).toFixed(1) + "%";
        el.style.background = tofColor(cm);
      });
      tofVals.forEach((el, i) => { el.textContent = t.tof_cm[i] >= 255 ? "--" : t.tof_cm[i] + " cm"; });
      miniTof.forEach((el, i) => { el.textContent = t.tof_cm[i] >= 255 ? "--" : t.tof_cm[i]; });

      $("wl").textContent = wheelV.l.toFixed(1);
      $("wr").textContent = wheelV.r.toFixed(1);
      $("el").textContent = t.enc_l;
      $("er").textContent = t.enc_r;
      $("mini-yaw").textContent = fmtDeg(t.yaw_deg);
      $("mini-enc").textContent = t.enc_l + " / " + t.enc_r;
    }

    const ln = d.line;
    const lp = $("line-pill"), ltop = $("line-top"), ml = $("mini-line");
    if (ln) {
      const tape = !!ln.left_tape;
      lp.className = "pill live " + (tape ? "bad" : "ok");
      ltop.textContent = `Vạch S1: ${ln.left_raw} (${tape ? "VẠCH ĐEN" : "TRẮNG"})`;
      ml.textContent = `${ln.left_raw} · ${tape ? "ĐEN" : "TRẮNG"}`;
      const thr = Math.max(100, Math.min(4000, ln.threshold || 1800));
      const fill = $("line1-fill");
      fill.style.width = Math.min(100, (ln.left_raw / 4095) * 100).toFixed(1) + "%";
      fill.style.background = tape ? COL.danger : COL.ok;
      $("line1-thr-mark").style.left = Math.min(100, (thr / 4095) * 100).toFixed(1) + "%";
      $("line1-adc").textContent = ln.left_raw;
      const b = $("line1-badge");
      b.textContent = tape ? "BĂNG DÍNH ĐEN" : "SÀN TRẮNG";
      b.className = "linebadge " + (tape ? "bad" : "ok");
      $("line-guard-badge").textContent = ln.guard_active
        ? "ĐANG PHANH BẢO VỆ"
        : (ln.guard_armed ? "Đang bảo vệ · SENS2 đã đóng" : "Chỉ đo (SENS2 đã đóng)");
      $("line-thr-val").textContent = thr;
      const thrIn = $("line-thr-in");
      if (document.activeElement !== thrIn) thrIn.value = thr;
    } else {
      lp.className = "pill live";
      ltop.textContent = "Vạch S1: --";
      ml.textContent = "--";
    }

    $("ln-rx").textContent = ble.rx_frames;
    $("ln-crc").textContent = ble.rx_crc_errors;
    $("ln-lost").textContent = ble.up_lost + " / " + ble.dn_lost;
    $("ln-mode").textContent = `${ble.mode.ok} / ${ble.mode.retries} / ${ble.mode.timeouts}`;
    $("arb-src").textContent = arb.source;
  }

  function integrate(t, dt) {
    if (t.tseq === tseqPrev) return;
    tseqPrev = t.tseq;
    const dl = t.enc_l * CM_PER_COUNT, dr = t.enc_r * CM_PER_COUNT;
    wheelV = { l: dl / dt, r: dr / dt };
    if (typeof t.yaw_deg === "number") {
      yawLast = t.yaw_deg;
      pose.th = START_HEADING + ((t.yaw_deg - yawOffset) * Math.PI / 180);
    } else {
      pose.th += (dr - dl) / WHEEL_TRACK;
    }
    const ds = (dl + dr) / 2;
    pose.x += ds * Math.cos(pose.th);
    pose.y += ds * Math.sin(pose.th);
    if (trail.length === 0 || Math.hypot(pose.x - trail[trail.length - 1][0], pose.y - trail[trail.length - 1][1]) > 1) {
      trail.push([pose.x, pose.y]);
    }
    if (trail.length > 2000) trail.shift();
  }

  /* ==================== 3D Avatar & Web Gamepad ==================== */
  const avatar = $("avatar");
  function drawAvatar() {
    if (!last || !last.telemetry) return;
    const t = last.telemetry;
    const yaw = (typeof t.yaw_deg === "number") ? t.yaw_deg : (pose.th - START_HEADING) * 180 / Math.PI;
    avatar.style.transform = `rotateZ(${-yaw}deg) rotateX(${-t.pitch_deg}deg) rotateY(${t.roll_deg}deg)`;
    $("av-p").textContent = fmtDeg(t.pitch_deg);
    $("av-r").textContent = fmtDeg(t.roll_deg);
    $("av-y").textContent = fmtDeg(yaw);
  }

  let hasWebGamepad = false;
  let lastGpSend = 0;
  function pollWebGamepad() {
    const gamepads = navigator.getGamepads ? navigator.getGamepads() : [];
    let gp = null;
    for (let i = 0; i < gamepads.length; i++) {
      if (gamepads[i] && (gamepads[i].axes.length >= 2 || (gamepads[i].id && gamepads[i].id.toLowerCase().includes("xbox")))) {
        gp = gamepads[i];
        break;
      }
    }
    if (!gp && gamepads.length > 0 && gamepads[0]) gp = gamepads[0];
    if (!gp) { hasWebGamepad = false; return; }
    hasWebGamepad = true;
    let rx = (gp.axes.length > 2) ? gp.axes[2] : 0;
    let ry = (gp.axes.length > 3) ? gp.axes[3] : 0;
    if (Math.abs(rx) < 0.12) rx = 0;
    if (Math.abs(ry) < 0.12) ry = 0;
    let rt = 0;
    if (gp.buttons && gp.buttons[7]) rt = gp.buttons[7].value;
    else if (gp.axes && gp.axes.length > 5 && gp.axes[5] > -0.9) rt = (gp.axes[5] + 1) / 2;
    let lt = 0;
    if (gp.buttons && gp.buttons[6]) lt = gp.buttons[6].value;
    else if (gp.axes && gp.axes.length > 4 && gp.axes[4] > -0.9) lt = (gp.axes[4] + 1) / 2;
    const pressed = i => !!(gp.buttons && gp.buttons[i] && gp.buttons[i].pressed);
    const btns = { A: pressed(0), B: pressed(1), X: pressed(2), Y: pressed(3), LB: pressed(4), RB: pressed(5), BACK: pressed(8), START: pressed(9) };
    const hat = [(pressed(15) ? 1 : 0) - (pressed(14) ? 1 : 0), (pressed(12) ? 1 : 0) - (pressed(13) ? 1 : 0)];
    showStick(rx, ry, rt);
    const now = performance.now();
    if (now - lastGpSend >= 30) {
      lastGpSend = now;
      if (ws && ws.readyState === WebSocket.OPEN) {
        ws.send(JSON.stringify({ type: "gamepad", name: gp.id, lx: 0, ly: 0, rx, ry, rt, lt, hat, buttons: btns }));
      }
    }
  }

  function showStick(lx, ly, rt) {
    const knob = $("stk");
    knob.style.left = (50 + lx * 40) + "%";
    knob.style.top = (50 + ly * 40) + "%";
    $("stkval").textContent = lx.toFixed(2) + " / " + ly.toFixed(2);
    $("rtval").textContent = Math.round(rt * 100) + "%";
    $("rtbar").style.width = (rt * 100).toFixed(0) + "%";
  }

  function drawXbox() {
    if (hasWebGamepad || !last) return;
    const xb = last.arbitrator, st = xb.stick;
    if (xb.xbox_connected && st) showStick(st.rx, st.ry, st.rt);
    else showStick(0, 0, 0);
  }

  let frameError = "";
  function frame() {
    try {
      pollWebGamepad();
      const page = document.body.dataset.page;
      if (page === "run") drawRunMap();
      if (page === "map") studio.draw();
      if (page === "sensors") { drawAvatar(); drawXbox(); }
    } catch (e) {
      if (String(e) !== frameError) {
        frameError = String(e);
        tprint("Lỗi vẽ trang: " + e, "err");
      }
    } finally {
      requestAnimationFrame(frame);
    }
  }

  window.addEventListener("hashchange", showPage);
  refreshLink();
  showPage();
  loadMap();
  connect();
  requestAnimationFrame(frame);
})();
