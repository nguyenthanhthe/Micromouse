/* Studio Bản đồ Ảnh thực tế — Hiệu chỉnh 4 góc phối cảnh, nhận diện & sửa vật cản. */
(function (global) {
  "use strict";

  const MR = global.MapRenderer;

  function solveHomography(src, dst) {
    // Giải hệ 8×8 Gaussian elimination ánh xạ 4 điểm [x,y] -> [u,v]
    const A = [];
    for (let i = 0; i < 4; i++) {
      const [x, y] = src[i];
      const [u, v] = dst[i];
      A.push([x, y, 1, 0, 0, 0, -u * x, -u * y, u]);
      A.push([0, 0, 0, x, y, 1, -v * x, -v * y, v]);
    }
    const n = 8;
    for (let col = 0; col < n; col++) {
      let piv = col;
      for (let r = col + 1; r < n; r++) {
        if (Math.abs(A[r][col]) > Math.abs(A[piv][col])) piv = r;
      }
      if (Math.abs(A[piv][col]) < 1e-9) return null;
      [A[col], A[piv]] = [A[piv], A[col]];
      const div = A[col][col];
      for (let c = col; c <= n; c++) A[col][c] /= div;
      for (let r = 0; r < n; r++) {
        if (r === col) continue;
        const f = A[r][col];
        for (let c = col; c <= n; c++) A[r][c] -= f * A[col][c];
      }
    }
    const h = A.map(row => row[n]);
    return [h[0], h[1], h[2], h[3], h[4], h[5], h[6], h[7], 1.0];
  }

  function applyH(H, x, y) {
    const w = H[6] * x + H[7] * y + H[8];
    if (Math.abs(w) < 1e-8) return [0, 0];
    return [(H[0] * x + H[1] * y + H[2]) / w, (H[3] * x + H[4] * y + H[5]) / w];
  }

  function createStudio(deps) {
    const $ = id => document.getElementById(id);
    const view = MR.createViewState();
    const state = {
      mapId: "official",
      record: null,
      mapsList: [],
      mode: "edit",         // "calibrate" | "edit"
      tool: "select",       // "select" | "add" | "random" | "erase"
      snapCm: 5,
      selectedIdx: -1,
      draggingCube: false,
      draggingCorner: -1,
      hoverArena: null,
      dirty: false,
      undoStack: [],
      redoStack: [],
      rawImg: null,
      rectImg: null,
      clearance: null,
      calibRect: null,      // vùng vẽ ảnh gốc trên calib-canvas
    };

    function isEditable() {
      return state.record && state.record.id !== "official";
    }

    function snap(v) {
      const s = state.snapCm;
      if (!s || s <= 0) return Math.round(v * 10) / 10;
      return Math.round(Math.round(v / s) * s * 10) / 10;
    }

    function clampCube(x, y) {
      let cx = Math.max(5, Math.min(175, snap(x)));
      let cy = Math.max(5, Math.min(115, snap(y)));
      if (cx > 55 && cx < 125 && cy < 65) {
        const dl = Math.abs(cx - 55), dr = Math.abs(125 - cx), dt = Math.abs(65 - cy);
        const m = Math.min(dl, dr, dt);
        if (m === dt) cy = 65;
        else if (m === dl) cx = 55;
        else cx = 125;
      }
      return [Math.round(cx * 10) / 10, Math.round(cy * 10) / 10];
    }

    function snapshotData() {
      if (!state.record) return null;
      return {
        cubes: state.record.cubes.map(c => [...c]),
        random_placed: state.record.random_placed ? [...state.record.random_placed] : null,
      };
    }

    function pushUndo() {
      const s = snapshotData();
      if (!s) return;
      state.undoStack.push(s);
      if (state.undoStack.length > 40) state.undoStack.shift();
      state.redoStack = [];
    }

    function setDirty(flag) {
      state.dirty = !!flag;
      $("studio-dirty").classList.toggle("show", state.dirty);
    }

    function loadImg(url, targetKey) {
      if (!url) {
        state[targetKey] = null;
        return;
      }
      const img = new Image();
      img.onload = () => {
        state[targetKey] = img;
        draw();
      };
      img.src = url + (url.includes("?") ? "&" : "?") + "_t=" + Date.now();
    }

    function setMode(m) {
      if (m === "calibrate" && (!state.record || !state.record.raw_photo_url)) {
        m = "edit";
      }
      state.mode = m;
      $("st-calib-pane").classList.toggle("active", m === "calibrate");
      $("st-edit-pane").classList.toggle("active", m === "edit");
      $("st-tab-calib").classList.toggle("active-tool", m === "calibrate");
      $("st-tab-edit").classList.toggle("active-tool", m === "edit");
      if (state.record) {
        $("st-readonly-note").textContent = m === "calibrate"
          ? "Kéo 4 điểm tròn vào 4 góc băng dính ngoài sân, rồi bấm Phẳng hóa 180 × 120 cm."
          : (isEditable()
            ? "Kéo trực tiếp khối trên sa bàn hoặc dùng công cụ bên trên."
            : "Đang xem Sa bàn chuẩn 12/10 (chỉ đọc). Hãy tải ảnh chụp sân hoặc tạo bản sao để sửa.");
      }
      draw();
    }

    function setTool(t) {
      state.tool = t;
      document.querySelectorAll("#st-tools button[data-tool]").forEach(btn => {
        btn.classList.toggle("active-tool", btn.dataset.tool === t);
      });
      $("studio-canvas").dataset.editorTool = (t === "select" && !isEditable()) ? "" : t;
    }

    async function loadMap(mapId, preferCalib) {
      try {
        const q = mapId ? `?map_id=${encodeURIComponent(mapId)}` : "";
        const data = await (await fetch("/api/map" + q)).json();
        state.mapsList = data.maps || [];
        state.mapId = data.map_id;
        state.record = {
          id: data.map_id,
          name: data.map_name,
          source: data.source,
          cubes: (data.cubes || []).map(c => [...c]),
          random: (data.random || []).map(c => [...c]),
          random_placed: data.random_placed ? [...data.random_placed] : null,
          random_measured: !!data.random_measured,
          has_photo: !!data.has_photo,
          photo_url: data.photo_url,
          raw_photo_url: data.raw_photo_url,
          corners: data.corners ? data.corners.map(c => [...c]) : [[0.08, 0.12], [0.92, 0.12], [0.92, 0.88], [0.08, 0.88]],
          rotation: data.rotation || 0,
          enhance: data.enhance !== false,
          photo_opacity: typeof data.photo_opacity === "number" ? data.photo_opacity : 0.72,
          notes: data.notes || "",
          part_lines: data.part_lines || [],
          golden: data.golden || [],
          taught: data.taught || null,
          clearance: data.clearance || null,
        };
        state.selectedIdx = -1;
        state.undoStack = [];
        state.redoStack = [];
        setDirty(false);
        loadImg(state.record.raw_photo_url, "rawImg");
        loadImg(state.record.photo_url, "rectImg");
        renderSidebar();
        syncSelect();
        if (preferCalib && state.record.raw_photo_url) setMode("calibrate");
        else setMode("edit");
        await refreshClearance();
      } catch (e) {
        deps.tprint("Không tải được bản đồ trong Studio: " + e.message, "err");
      }
    }

    function syncSelect() {
      const sel = $("st-map-select");
      sel.innerHTML = "";
      for (const m of state.mapsList) {
        const tag = m.active ? " [ĐANG DÙNG]" : "";
        sel.add(new Option(`${m.name} (${m.cube_count} khối)${tag}`, m.id));
      }
      sel.value = state.mapId;
    }

    function renderSidebar() {
      const r = state.record;
      if (!r) return;
      const editable = isEditable();
      $("st-name-in").value = r.name;
      $("st-name-in").disabled = !editable;
      $("st-opacity").value = Math.round((r.photo_opacity || 0.72) * 100);
      $("st-opacity-val").textContent = Math.round((r.photo_opacity || 0.72) * 100) + "%";
      $("st-opacity").disabled = !r.photo_url;
      $("st-chk-enhance").checked = !!r.enhance;

      $("st-tab-calib").disabled = !r.raw_photo_url;
      $("st-btn-detect").disabled = !editable || !r.photo_url;
      $("st-btn-save").disabled = !editable;
      $("st-btn-delete").disabled = !editable;
      $("st-btn-activate").disabled = state.mapsList.some(m => m.id === r.id && m.active);
      $("st-add-x").disabled = !editable;
      $("st-add-y").disabled = !editable;
      $("st-btn-add-xy").disabled = !editable;
      $("st-drop-hint").classList.toggle("show", !editable || !r.has_photo);
      $("st-readonly-note").textContent = editable
        ? "Kéo trực tiếp khối trên sa bàn hoặc dùng công cụ bên trên."
        : "Đang xem Sa bàn chuẩn 12/10 (chỉ đọc). Hãy tải ảnh chụp sân hoặc tạo bản sao để sửa.";

      renderCubeTable();
      updateSummary();
    }

    function renderCubeTable() {
      const r = state.record;
      const tb = $("st-cube-tbody");
      tb.innerHTML = "";
      const editable = isEditable();
      $("st-cube-count").textContent = `${r.cubes.length} khối`;

      r.cubes.forEach(([cx, cy], idx) => {
        const tr = document.createElement("tr");
        if (idx === state.selectedIdx) tr.className = "selected";
        const zp = MR.arenaZoneAndPart(cx, cy);
        tr.innerHTML = `<td class="mono">#${idx + 1}</td><td class="mono">${cx.toFixed(1)}, ${cy.toFixed(1)}</td><td>${zp.zone}${zp.part ? " · P" + zp.part : ""}</td><td></td>`;
        tr.addEventListener("click", () => {
          state.selectedIdx = idx;
          renderCubeTable();
          draw();
        });
        const del = document.createElement("button");
        del.type = "button";
        del.className = "btn sm danger-outline";
        del.textContent = "Xóa";
        del.disabled = !editable;
        del.setAttribute("aria-label", `Xóa khối ${idx + 1}`);
        del.addEventListener("click", ev => {
          ev.stopPropagation();
          pushUndo();
          r.cubes.splice(idx, 1);
          state.selectedIdx = -1;
          setDirty(true);
          renderCubeTable();
          draw();
        });
        tr.children[3].appendChild(del);
        tb.appendChild(tr);
      });

      $("st-random-read").textContent = r.random_placed
        ? `${r.random_placed[0].toFixed(1)}, ${r.random_placed[1].toFixed(1)} cm`
        : "Chưa đặt";
      $("st-btn-clear-rnd").disabled = !editable || !r.random_placed;
    }

    function updateSummary() {
      const r = state.record;
      if (!r) return;
      const parts = [
        `${r.name}: ${r.cubes.length} khối vật cản`,
        r.random_placed ? `khối ngẫu nhiên tại (${r.random_placed[0]}, ${r.random_placed[1]}) cm` : "chưa chốt khối ngẫu nhiên",
        r.has_photo ? "có ảnh nền phẳng hóa" : "không có ảnh nền",
      ];
      $("st-summary").textContent = parts.join(" · ");
    }

    async function refreshClearance() {
      const r = state.record;
      if (!r) return;
      // Dùng đường taught nếu có, fallback đường golden
      const pathPts = (r.taught && r.taught.points && r.taught.points.length >= 2) ? r.taught.points : r.golden;
      if (!pathPts || pathPts.length < 2) return;
      // Tính nhanh tại client khi đang sửa chưa lưu, đồng thời đồng bộ server khi cần
      const allObs = r.cubes.map((c, i) => ({ label: `#${i + 1}`, x: c[0], y: c[1] }));
      if (r.random_placed) allObs.push({ label: "Ngẫu nhiên", x: r.random_placed[0], y: r.random_placed[1] });
      let minEdge = Infinity;
      const risky = [];
      for (const ob of allObs) {
        let best = Infinity;
        for (const [px, py] of pathPts) {
          const dx = Math.max(0, Math.abs(px - ob.x) - 5);
          const dy = Math.max(0, Math.abs(py - ob.y) - 5);
          const d = Math.hypot(dx, dy);
          if (d < best) best = d;
        }
        if (best < minEdge) minEdge = best;
        const clr = best - 4.1;
        if (clr < 2.5) risky.push({ ...ob, clearance_cm: Math.round(clr * 10) / 10, level: clr <= 0 ? "collision" : "tight" });
      }
      risky.sort((a, b) => a.clearance_cm - b.clearance_cm);
      const minClr = Number.isFinite(minEdge) ? Math.round((minEdge - 4.1) * 10) / 10 : null;
      r.clearance = { min_clearance_cm: minClr, risky_cubes: risky };

      const sumEl = $("st-clearance-summary");
      const listEl = $("st-clearance-list");
      listEl.innerHTML = "";
      if (minClr === null) {
        sumEl.textContent = "Chưa có dữ liệu quỹ đạo để kiểm tra.";
        sumEl.className = "";
        return;
      }
      const refName = (r.taught && r.taught.points) ? "Đường đã lái (taught)" : "Đường golden";
      sumEl.textContent = `${refName}: khe hở tối thiểu ${minClr.toFixed(1)} cm`;
      sumEl.className = minClr <= 0 ? "clearance-bad" : (minClr < 2.5 ? "clearance-warn" : "clearance-ok");

      for (const rk of risky.slice(0, 6)) {
        const row = document.createElement("div");
        row.className = "risk-item";
        row.innerHTML = `<span>${rk.label} (${rk.x}, ${rk.y} cm)</span><span class="${rk.level === "collision" ? "clearance-bad" : "clearance-warn"}">${rk.clearance_cm <= 0 ? "CHẠM THÂN" : "Hẹp " + rk.clearance_cm + " cm"}</span>`;
        listEl.appendChild(row);
      }
    }

    /* ==================== Vẽ bản chỉnh 4 góc phối cảnh ==================== */
    function drawCalib() {
      const canvas = $("calib-canvas");
      const wrap = canvas.parentElement;
      if (!wrap) return;
      const W = wrap.clientWidth, H = wrap.clientHeight;
      if (!W || !H) return;

      const dpr = Math.min(window.devicePixelRatio || 1, 2.5);
      if (canvas.width !== Math.round(W * dpr) || canvas.height !== Math.round(H * dpr)) {
        canvas.width = Math.round(W * dpr);
        canvas.height = Math.round(H * dpr);
      }
      const ctx = canvas.getContext("2d");
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
      ctx.clearRect(0, 0, W, H);

      const img = state.rawImg;
      const COL = deps.colors();
      if (!img) {
        ctx.fillStyle = COL.dim;
        ctx.font = "500 14px 'Be Vietnam Pro', sans-serif";
        ctx.textAlign = "center";
        ctx.fillText("Chưa có ảnh gốc — hãy bấm 'Tải ảnh / Chụp sân'", W / 2, H / 2);
        return;
      }

      const pad = 20;
      const scale = Math.min((W - pad * 2) / img.naturalWidth, (H - pad * 2) / img.naturalHeight);
      const dw = img.naturalWidth * scale;
      const dh = img.naturalHeight * scale;
      const dx = (W - dw) / 2;
      const dy = (H - dh) / 2;
      state.calibRect = { dx, dy, dw, dh, scale };

      ctx.imageSmoothingEnabled = true;
      ctx.imageSmoothingQuality = "high";
      ctx.drawImage(img, dx, dy, dw, dh);

      const cornersPx = state.record.corners.map(([u, v]) => [dx + u * dw, dy + v * dh]);

      // Vẽ vùng tối bên ngoài tứ giác được chọn
      ctx.save();
      ctx.fillStyle = "rgba(6, 12, 22, 0.55)";
      ctx.beginPath();
      ctx.rect(dx, dy, dw, dh);
      ctx.moveTo(cornersPx[0][0], cornersPx[0][1]);
      for (let i = 3; i >= 0; i--) ctx.lineTo(cornersPx[i][0], cornersPx[i][1]);
      ctx.closePath();
      ctx.fill("evenodd");
      ctx.restore();

      // Vẽ lưới phối cảnh 5 ô & vùng cấm dự kiến từ phép đồng hình 4 góc
      const hom = solveHomography(
        [[0, 120], [180, 120], [180, 0], [0, 0]],
        cornersPx
      );
      if (hom) {
        const lineArena = (ax, ay, bx, by, color, w, dash) => {
          const [px0, py0] = applyH(hom, ax, ay);
          const [px1, py1] = applyH(hom, bx, by);
          ctx.save();
          ctx.strokeStyle = color;
          ctx.lineWidth = w;
          ctx.setLineDash(dash || []);
          ctx.beginPath();
          ctx.moveTo(px0, py0);
          ctx.lineTo(px1, py1);
          ctx.stroke();
          ctx.restore();
        };
        // Đường chia ô 60 cm
        lineArena(60, 60, 60, 120, COL.primary, 1.2, [4, 4]);
        lineArena(120, 60, 120, 120, COL.primary, 1.2, [4, 4]);
        lineArena(0, 60, 180, 60, COL.primary, 1.2, [4, 4]);
        // Vùng cấm 60×60
        lineArena(60, 0, 60, 60, COL.danger, 1.8, null);
        lineArena(60, 60, 120, 60, COL.danger, 1.8, null);
        lineArena(120, 60, 120, 0, COL.danger, 1.8, null);
      }

      // Viền khung 4 góc & nút kéo
      ctx.save();
      ctx.strokeStyle = COL.primary;
      ctx.lineWidth = 2.2;
      ctx.beginPath();
      ctx.moveTo(cornersPx[0][0], cornersPx[0][1]);
      for (let i = 1; i < 4; i++) ctx.lineTo(cornersPx[i][0], cornersPx[i][1]);
      ctx.closePath();
      ctx.stroke();

      const labels = ["1 · TL (0,120)", "2 · TR (180,120)", "3 · BR (180,0)", "4 · BL (0,0)"];
      cornersPx.forEach(([px, py], i) => {
        const active = state.draggingCorner === i;
        ctx.fillStyle = active ? COL.warn : COL.primary;
        ctx.beginPath();
        ctx.arc(px, py, active ? 10 : 8, 0, Math.PI * 2);
        ctx.fill();
        ctx.strokeStyle = "#FFFFFF";
        ctx.lineWidth = 2;
        ctx.stroke();

        ctx.font = "600 12px 'Be Vietnam Pro', sans-serif";
        const tw = ctx.measureText(labels[i]).width + 12;
        const lx = Math.min(W - tw - 6, Math.max(6, px + 12));
        const ly = Math.min(H - 26, Math.max(20, py - 10));
        ctx.fillStyle = "rgba(11, 17, 27, 0.88)";
        ctx.fillRect(lx, ly - 15, tw, 22);
        ctx.fillStyle = "#FFFFFF";
        ctx.fillText(labels[i], lx + 6, ly);
      });

      // Kính lúp 2.5× khi đang kéo góc
      if (state.draggingCorner >= 0) {
        const [u, v] = state.record.corners[state.draggingCorner];
        const sx = u * img.naturalWidth;
        const sy = v * img.naturalHeight;
        const r = 56;
        const mx = cornersPx[state.draggingCorner][0] > W / 2 ? r + 18 : W - r - 18;
        const my = r + 18;
        const srcHalf = 42;
        ctx.save();
        ctx.beginPath();
        ctx.arc(mx, my, r, 0, Math.PI * 2);
        ctx.clip();
        ctx.fillStyle = "#000000";
        ctx.fillRect(mx - r, my - r, r * 2, r * 2);
        ctx.drawImage(img, sx - srcHalf, sy - srcHalf, srcHalf * 2, srcHalf * 2, mx - r, my - r, r * 2, r * 2);
        ctx.strokeStyle = COL.warn;
        ctx.lineWidth = 1.5;
        ctx.beginPath();
        ctx.moveTo(mx - 16, my); ctx.lineTo(mx + 16, my);
        ctx.moveTo(mx, my - 16); ctx.lineTo(mx, my + 16);
        ctx.stroke();
        ctx.restore();

        ctx.beginPath();
        ctx.arc(mx, my, r, 0, Math.PI * 2);
        ctx.strokeStyle = COL.warn;
        ctx.lineWidth = 2.5;
        ctx.stroke();
      }
      ctx.restore();
    }

    function drawEdit() {
      const r = state.record;
      if (!r) return;
      let ghost = null;
      if (isEditable() && state.hoverArena && (state.tool === "add" || state.tool === "random")) {
        ghost = clampCube(state.hoverArena[0], state.hoverArena[1]);
      }
      MR.drawArena($("studio-canvas"), {
        colors: deps.colors(),
        view,
        mapData: r,
        photoImg: state.rectImg,
        photoOpacity: r.photo_opacity,
        layers: { photo: true, grid: true, parts: true, cubes: true, random: true, golden: true, taught: true, tof: false },
        selectedIdx: state.selectedIdx,
        ghostCube: ghost,
        ghostKind: state.tool,
      });
    }

    function draw() {
      if (state.mode === "calibrate") drawCalib();
      else drawEdit();
    }

    /* ==================== Sự kiện chuột / cảm ứng ==================== */
    function bindEvents() {
      const editCanvas = $("studio-canvas");
      const calibCanvas = $("calib-canvas");
      MR.attachPanZoom(editCanvas, view, draw);

      const canvasArenaPos = (canvas, ev) => {
        const rect = canvas.getBoundingClientRect();
        const px = ev.clientX - rect.left;
        const py = ev.clientY - rect.top;
        const tf = MR.computeTransform(rect.width, rect.height, view);
        return [tf.invX(px), tf.invY(py)];
      };

      const findCubeAt = (ax, ay) => {
        const r = state.record;
        if (!r) return -1;
        for (let i = r.cubes.length - 1; i >= 0; i--) {
          if (Math.abs(ax - r.cubes[i][0]) <= 5.5 && Math.abs(ay - r.cubes[i][1]) <= 5.5) return i;
        }
        return -1;
      };

      editCanvas.addEventListener("pointerdown", ev => {
        if (ev.button !== 0 || ev.altKey) return;
        const r = state.record;
        if (!r) return;
        const [ax, ay] = canvasArenaPos(editCanvas, ev);
        const editable = isEditable();
        if (!editable) return;

        if (state.tool === "add") {
          pushUndo();
          const [cx, cy] = clampCube(ax, ay);
          r.cubes.push([cx, cy]);
          state.selectedIdx = r.cubes.length - 1;
          setDirty(true);
          renderCubeTable();
          refreshClearance();
          draw();
          return;
        }
        if (state.tool === "random") {
          pushUndo();
          r.random_placed = clampCube(ax, ay);
          setDirty(true);
          renderCubeTable();
          refreshClearance();
          draw();
          return;
        }
        if (state.tool === "erase") {
          const hit = findCubeAt(ax, ay);
          if (hit >= 0) {
            pushUndo();
            r.cubes.splice(hit, 1);
            state.selectedIdx = -1;
            setDirty(true);
            renderCubeTable();
            refreshClearance();
            draw();
            return;
          }
          if (r.random_placed && Math.abs(ax - r.random_placed[0]) <= 5.5 && Math.abs(ay - r.random_placed[1]) <= 5.5) {
            pushUndo();
            r.random_placed = null;
            setDirty(true);
            renderCubeTable();
            refreshClearance();
            draw();
          }
          return;
        }

        // tool === "select": chọn và kéo khối
        const hit = findCubeAt(ax, ay);
        state.selectedIdx = hit;
        renderCubeTable();
        if (hit >= 0) {
          pushUndo();
          state.draggingCube = true;
          editCanvas.setPointerCapture(ev.pointerId);
        }
        draw();
      });

      editCanvas.addEventListener("pointermove", ev => {
        const [ax, ay] = canvasArenaPos(editCanvas, ev);
        state.hoverArena = [ax, ay];
        const zp = MR.arenaZoneAndPart(ax, ay);
        $("st-cursor").textContent =
          `X: ${ax.toFixed(1)} cm · Y: ${ay.toFixed(1)} cm · ${zp.zone}${zp.part ? " · Phần " + zp.part : ""}`;

        if (state.draggingCube && state.selectedIdx >= 0 && isEditable()) {
          const [cx, cy] = clampCube(ax, ay);
          state.record.cubes[state.selectedIdx] = [cx, cy];
          setDirty(true);
          renderCubeTable();
          refreshClearance();
        }
        draw();
      });

      editCanvas.addEventListener("pointerup", () => {
        state.draggingCube = false;
      });

      /* Kéo 4 góc phối cảnh */
      calibCanvas.addEventListener("pointerdown", ev => {
        if (!state.calibRect || !state.record || !state.record.corners) return;
        const rect = calibCanvas.getBoundingClientRect();
        const px = ev.clientX - rect.left;
        const py = ev.clientY - rect.top;
        const { dx, dy, dw, dh } = state.calibRect;
        let best = -1, bestD = 28;
        state.record.corners.forEach(([u, v], i) => {
          const d = Math.hypot(px - (dx + u * dw), py - (dy + v * dh));
          if (d < bestD) { bestD = d; best = i; }
        });
        if (best >= 0) {
          state.draggingCorner = best;
          calibCanvas.setPointerCapture(ev.pointerId);
          drawCalib();
        }
      });

      calibCanvas.addEventListener("pointermove", ev => {
        if (state.draggingCorner < 0 || !state.calibRect) return;
        const rect = calibCanvas.getBoundingClientRect();
        const px = ev.clientX - rect.left;
        const py = ev.clientY - rect.top;
        const { dx, dy, dw, dh } = state.calibRect;
        const u = Math.max(-0.05, Math.min(1.05, (px - dx) / dw));
        const v = Math.max(-0.05, Math.min(1.05, (py - dy) / dh));
        state.record.corners[state.draggingCorner] = [u, v];
        drawCalib();
      });

      const endCorner = () => {
        if (state.draggingCorner >= 0) {
          state.draggingCorner = -1;
          drawCalib();
        }
      };
      calibCanvas.addEventListener("pointerup", endCorner);
      calibCanvas.addEventListener("pointercancel", endCorner);

      /* Nút chọn tab hiệu chỉnh / chỉnh sửa */
      $("st-tab-calib").addEventListener("click", () => setMode("calibrate"));
      $("st-tab-edit").addEventListener("click", () => setMode("edit"));

      /* Upload / Kéo thả / Dán ảnh */
      const handleUploadFile = async file => {
        if (!file) return;
        const fd = new FormData();
        fd.append("file", file);
        const baseName = (file.name || "San_thi").replace(/\.[^.]+$/, "");
        fd.append("name", baseName);
        deps.tprint(`Đang tải ảnh bản đồ "${baseName}" lên Studio...`, "in");
        try {
          const r = await fetch("/api/maps/upload", { method: "POST", body: fd });
          const j = await r.json();
          if (!r.ok || !j.ok) throw new Error(j.error || "Upload thất bại");
          deps.tprint(j.map.detect_message || "Đã tạo bản đồ từ ảnh.", "ack");
          await loadMap(j.map.id, true);
          await deps.onMapChanged();
        } catch (e) {
          deps.tprint("Lỗi tải ảnh bản đồ: " + e.message, "err");
        }
      };

      $("st-btn-upload").addEventListener("click", () => $("st-file-in").click());
      $("st-btn-upload-inline").addEventListener("click", () => $("st-file-in").click());
      $("st-file-in").addEventListener("change", ev => {
        const f = ev.target.files && ev.target.files[0];
        ev.target.value = "";
        if (f) handleUploadFile(f);
      });

      const card = $("studio-canvas-card");
      card.addEventListener("dragover", ev => { ev.preventDefault(); card.classList.add("drag-over"); });
      card.addEventListener("dragleave", () => card.classList.remove("drag-over"));
      card.addEventListener("drop", ev => {
        ev.preventDefault();
        card.classList.remove("drag-over");
        const f = ev.dataTransfer && ev.dataTransfer.files && ev.dataTransfer.files[0];
        if (f) handleUploadFile(f);
      });
      window.addEventListener("paste", ev => {
        if (document.body.dataset.page !== "map") return;
        const items = ev.clipboardData && ev.clipboardData.items;
        if (!items) return;
        for (const it of items) {
          if (it.type && it.type.startsWith("image/")) {
            handleUploadFile(it.getAsFile());
            break;
          }
        }
      });

      /* Hiệu chỉnh phối cảnh */
      $("st-btn-rotate").addEventListener("click", async () => {
        if (!isEditable()) return;
        const r = state.record;
        const nextRot = (r.rotation + 90) % 360;
        const nextCorners = r.corners.map(([u, v]) => [1 - v, u]);
        try {
          const j = await deps.postJson(`/api/maps/${r.id}/calibrate`, {
            corners: nextCorners,
            rotation: nextRot,
            enhance: $("st-chk-enhance").checked,
            auto_detect: false,
          }, 10000);
          if (!j.ok) throw new Error(j.error);
          await loadMap(r.id, true);
        } catch (e) {
          deps.tprint("Lỗi xoay ảnh: " + e.message, "err");
        }
      });

      $("st-btn-auto-corners").addEventListener("click", async () => {
        if (!isEditable()) return;
        const r = state.record;
        try {
          const j = await deps.postJson(`/api/maps/${r.id}/calibrate`, {
            rotation: r.rotation,
            enhance: $("st-chk-enhance").checked,
            auto_corners: true,
            auto_detect: false,
          }, 10000);
          if (!j.ok) throw new Error(j.error);
          deps.tprint(j.map.notes || "Đã tự tìm 4 góc.", j.map.corner_auto_detected ? "ack" : "warn");
          await loadMap(r.id, true);
        } catch (e) {
          deps.tprint("Lỗi tìm 4 góc: " + e.message, "err");
        }
      });

      $("st-btn-warp").addEventListener("click", async () => {
        if (!isEditable()) return;
        const r = state.record;
        try {
          const j = await deps.postJson(`/api/maps/${r.id}/calibrate`, {
            corners: r.corners,
            rotation: r.rotation,
            enhance: $("st-chk-enhance").checked,
            auto_detect: $("st-chk-autodetect-warp").checked,
            sensitivity: parseFloat($("st-sens").value),
            snap_cm: parseFloat($("st-snap").value),
          }, 15000);
          if (!j.ok) throw new Error(j.error);
          deps.tprint(j.map.detect_message || "Đã phẳng hóa ảnh sa bàn 180 × 120 cm.", "ack");
          await loadMap(r.id, false);
          await deps.onMapChanged();
        } catch (e) {
          deps.tprint("Lỗi phẳng hóa: " + e.message, "err");
        }
      });

      /* Tự nhận diện khối */
      $("st-sens").addEventListener("input", e => {
        $("st-sens-val").textContent = Number(e.target.value).toFixed(2);
      });
      $("st-btn-detect").addEventListener("click", async () => {
        if (!isEditable()) return;
        const r = state.record;
        pushUndo();
        try {
          const j = await deps.postJson(`/api/maps/${r.id}/detect`, {
            sensitivity: parseFloat($("st-sens").value),
            snap_cm: parseFloat($("st-snap").value),
            apply: true,
          }, 10000);
          if (!j.ok) throw new Error(j.error);
          $("st-detect-msg").textContent = j.result.detect_message || "Đã cập nhật khối.";
          await loadMap(r.id, false);
          await deps.onMapChanged();
        } catch (e) {
          deps.tprint("Lỗi nhận diện khối: " + e.message, "err");
        }
      });

      /* Công cụ chỉnh sửa */
      document.querySelectorAll("#st-tools button[data-tool]").forEach(btn => {
        btn.addEventListener("click", () => setTool(btn.dataset.tool));
      });
      $("st-snap").addEventListener("change", e => { state.snapCm = parseFloat(e.target.value); });

      $("st-btn-undo").addEventListener("click", () => {
        if (!state.undoStack.length || !isEditable()) return;
        state.redoStack.push(snapshotData());
        const prev = state.undoStack.pop();
        state.record.cubes = prev.cubes;
        state.record.random_placed = prev.random_placed;
        state.selectedIdx = -1;
        setDirty(true);
        renderCubeTable();
        refreshClearance();
        draw();
      });

      $("st-btn-redo").addEventListener("click", () => {
        if (!state.redoStack.length || !isEditable()) return;
        state.undoStack.push(snapshotData());
        const nxt = state.redoStack.pop();
        state.record.cubes = nxt.cubes;
        state.record.random_placed = nxt.random_placed;
        state.selectedIdx = -1;
        setDirty(true);
        renderCubeTable();
        refreshClearance();
        draw();
      });

      $("st-zoom-in").addEventListener("click", () => { view.zoom = Math.min(4, view.zoom * 1.2); draw(); });
      $("st-zoom-out").addEventListener("click", () => { view.zoom = Math.max(0.75, view.zoom / 1.2); draw(); });
      $("st-zoom-reset").addEventListener("click", () => { view.zoom = 1; view.panX = 0; view.panY = 0; draw(); });

      /* Thêm tọa độ bằng tay */
      $("st-btn-add-xy").addEventListener("click", () => {
        if (!isEditable()) return;
        const x = parseFloat($("st-add-x").value);
        const y = parseFloat($("st-add-y").value);
        if (!Number.isFinite(x) || !Number.isFinite(y) || x < 0 || x > 180 || y < 0 || y > 120) {
          deps.tprint("Tọa độ khối phải trong khoảng X: 0..180 cm, Y: 0..120 cm.", "err");
          return;
        }
        pushUndo();
        state.record.cubes.push([Math.round(x * 10) / 10, Math.round(y * 10) / 10]);
        setDirty(true);
        renderCubeTable();
        refreshClearance();
        draw();
      });

      $("st-btn-clear-rnd").addEventListener("click", () => {
        if (!isEditable() || !state.record.random_placed) return;
        pushUndo();
        state.record.random_placed = null;
        setDirty(true);
        renderCubeTable();
        refreshClearance();
        draw();
      });

      $("st-name-in").addEventListener("input", () => {
        if (isEditable()) { state.record.name = $("st-name-in").value; setDirty(true); }
      });
      $("st-opacity").addEventListener("input", e => {
        if (!state.record) return;
        const op = parseInt(e.target.value, 10) / 100;
        state.record.photo_opacity = op;
        $("st-opacity-val").textContent = e.target.value + "%";
        if (isEditable()) setDirty(true);
        draw();
      });

      /* Lưu / Chuyển / Tạo mới / Xuất / Xóa */
      $("st-map-select").addEventListener("change", e => loadMap(e.target.value, false));

      const createNew = async cloneOfficial => {
        const name = await deps.askText({
          title: cloneOfficial ? "Tạo bản sao từ Sa bàn chuẩn 12/10" : "Tạo bản đồ trống mới",
          label: "Tên bản đồ",
          defaultValue: cloneOfficial ? "Sân thi UET (bản sao)" : "Sân thi thực tế",
        });
        if (!name) return;
        try {
          const j = await deps.postJson("/api/maps/create", { name, clone_official: cloneOfficial, activate: true }, 4000);
          if (!j.ok) throw new Error(j.error);
          await loadMap(j.map.id, false);
          await deps.onMapChanged();
        } catch (e) {
          deps.tprint("Lỗi tạo bản đồ: " + e.message, "err");
        }
      };
      $("st-btn-new-official").addEventListener("click", () => createNew(true));
      $("st-btn-new-empty").addEventListener("click", () => createNew(false));

      const saveCurrent = async () => {
        if (!isEditable()) return true;
        const r = state.record;
        const j = await fetch(`/api/maps/${r.id}`, {
          method: "PUT",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({
            name: r.name,
            cubes: r.cubes,
            random_placed: r.random_placed,
            photo_opacity: r.photo_opacity,
          }),
        }).then(res => res.json());
        if (!j.ok) throw new Error(j.error);
        setDirty(false);
        return j;
      };

      $("st-btn-save").addEventListener("click", async () => {
        if (!isEditable()) return;
        try {
          const j = await saveCurrent();
          deps.tprint(`Đã lưu bản đồ "${j.map.name}" (${j.map.cubes.length} khối).`, "ack");
          await loadMap(state.record.id, false);
          await deps.onMapChanged();
        } catch (e) {
          deps.tprint("Lỗi lưu bản đồ: " + e.message, "err");
        }
      });

      $("st-btn-activate").addEventListener("click", async () => {
        if (!state.record) return;
        try {
          if (state.dirty && isEditable()) await saveCurrent();
          const j = await deps.postJson(`/api/maps/${state.record.id}/activate`, {}, 4000);
          if (!j.ok) throw new Error(j.error);
          deps.tprint(`Đã kích hoạt bản đồ "${state.record.name}" cho Chạy xe & Mô phỏng.`, "ack");
          await loadMap(state.record.id, false);
          await deps.onMapChanged();
        } catch (e) {
          deps.tprint("Lỗi kích hoạt bản đồ: " + e.message, "err");
        }
      });

      $("st-btn-export").addEventListener("click", () => {
        if (!state.record) return;
        window.open(`/api/maps/${state.record.id}/export`, "_blank");
      });

      $("st-btn-delete").addEventListener("click", async () => {
        if (!isEditable()) return;
        const ok = await deps.askConfirm({
          title: "Xóa bản đồ",
          message: `Xóa vĩnh viễn bản đồ "${state.record.name}" khỏi máy tính?`,
        });
        if (!ok) return;
        try {
          const j = await fetch(`/api/maps/${state.record.id}`, { method: "DELETE" }).then(res => res.json());
          if (!j.ok) throw new Error(j.error);
          deps.tprint("Đã xóa bản đồ.", "warn");
          await loadMap(j.active_map_id || "official", false);
          await deps.onMapChanged();
        } catch (e) {
          deps.tprint("Lỗi xóa bản đồ: " + e.message, "err");
        }
      });

      window.addEventListener("keydown", ev => {
        if (document.body.dataset.page !== "map" || !isEditable()) return;
        if (ev.target && /INPUT|TEXTAREA|SELECT/.test(ev.target.tagName)) return;
        if (ev.ctrlKey && ev.key.toLowerCase() === "z") { ev.preventDefault(); $("st-btn-undo").click(); }
        if (ev.ctrlKey && ev.key.toLowerCase() === "y") { ev.preventDefault(); $("st-btn-redo").click(); }
      });

      window.addEventListener("beforeunload", ev => {
        if (state.dirty) {
          ev.preventDefault();
          ev.returnValue = "";
        }
      });
    }

    bindEvents();
    return { loadMap, draw };
  }

  global.MapStudio = { createStudio };
})(window);
