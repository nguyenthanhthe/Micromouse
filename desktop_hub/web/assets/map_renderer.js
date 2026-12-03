/* Trình kết xuất Sa bàn HiDPI 180 × 120 cm (Team 16 · UET Pit-Wall Drafting Table). */
(function (global) {
  "use strict";

  const ARENA_W = 180;
  const ARENA_H = 120;
  const TOF_ANG = [40, 10, -10, -40];
  const TOF_OFX = [4.95, 5.56, 5.78, 5.84];
  const TOF_OFY = [3.86, 1.98, -0.65, -3.00];

  function arenaZoneAndPart(x, y) {
    if (x < 0 || x > ARENA_W || y < 0 || y > ARENA_H) {
      return { zone: "Ngoài biên", part: null };
    }
    if (x >= 60 && x <= 120 && y <= 60) {
      return { zone: "Vùng cấm", part: null };
    }
    if (x < 60 && y < 60) {
      return { zone: "Ô 1", part: Math.min(6, Math.max(1, Math.floor(y / 10) + 1)) };
    }
    if (x < 60 && y >= 60) {
      const ang = Math.atan2(y - 60, x - 60) * 180 / Math.PI;
      const p = 7 + Math.min(2, Math.max(0, Math.floor((180 - ang) / 30)));
      return { zone: "Ô 2", part: p };
    }
    if (x >= 60 && x < 120) {
      return { zone: "Ô 3", part: 10 + Math.min(5, Math.max(0, Math.floor((x - 60) / 10))) };
    }
    if (y >= 60) {
      const ang = Math.atan2(y - 60, x - 120) * 180 / Math.PI;
      const p = 16 + Math.min(2, Math.max(0, Math.floor((90 - ang) / 30)));
      return { zone: "Ô 4", part: p };
    }
    return { zone: "Ô 5", part: 19 + Math.min(5, Math.max(0, Math.floor((60 - y) / 10))) };
  }

  function createViewState() {
    return { zoom: 1.0, panX: 0.0, panY: 0.0 };
  }

  function computeTransform(W, H, view) {
    const padL = 36;
    const padR = 16;
    const padT = 22;
    const padB = 34;
    const baseScale = Math.min((W - padL - padR) / ARENA_W, (H - padT - padB) / (ARENA_H + 20));
    const sc = baseScale * (view ? view.zoom : 1.0);
    const ox = (W - ARENA_W * sc) / 2 + (view ? view.panX : 0) + (padL - padR) * 0.25;
    const oy = padT + ARENA_H * sc + (H - padT - padB - (ARENA_H + 20) * sc) * 0.45 + (view ? view.panY : 0);
    return {
      sc,
      ox,
      oy,
      X: x => ox + x * sc,
      Y: y => oy - y * sc,
      invX: px => (px - ox) / sc,
      invY: py => (oy - py) / sc,
    };
  }

  function drawPath(ctx, pts, X, Y, color, width, dash) {
    if (!pts || pts.length < 2) return;
    ctx.save();
    ctx.strokeStyle = color;
    ctx.lineWidth = width;
    ctx.lineCap = "round";
    ctx.lineJoin = "round";
    ctx.setLineDash(dash || []);
    ctx.beginPath();
    ctx.moveTo(X(pts[0][0]), Y(pts[0][1]));
    for (let i = 1; i < pts.length; i++) {
      ctx.lineTo(X(pts[i][0]), Y(pts[i][1]));
    }
    ctx.stroke();
    ctx.restore();
  }

  function drawCrosshair(ctx, px, py, r) {
    ctx.beginPath();
    ctx.moveTo(px - r, py); ctx.lineTo(px + r, py);
    ctx.moveTo(px, py - r); ctx.lineTo(px, py + r);
    ctx.stroke();
  }

  function drawArena(canvas, opts) {
    const wrap = canvas.parentElement;
    if (!wrap) return null;
    const W = wrap.clientWidth;
    const H = wrap.clientHeight;
    if (!W || !H) return null;

    const dpr = Math.min(window.devicePixelRatio || 1, 2.5);
    if (canvas.width !== Math.round(W * dpr) || canvas.height !== Math.round(H * dpr)) {
      canvas.width = Math.round(W * dpr);
      canvas.height = Math.round(H * dpr);
    }

    const ctx = canvas.getContext("2d");
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.clearRect(0, 0, W, H);

    const COL = opts.colors;
    const tf = computeTransform(W, H, opts.view);
    const { sc, X, Y } = tf;
    const layers = opts.layers || {};
    const mapData = opts.mapData;

    /* 1. Nền 5 tấm sàn 60×60 cm */
    const tileLabels = [
      [56, 6, "Ô 1", "right"],
      [56, 65, "Ô 2", "right"],
      [64, 114, "Ô 3", "left"],
      [176, 114, "Ô 4", "right"],
      [176, 54, "Ô 5", "right"],
    ];
    ctx.fillStyle = COL.panel;
    ctx.fillRect(X(0), Y(ARENA_H), ARENA_W * sc, ARENA_H * sc);

    /* 2. Lưới tọa độ 10 cm chuẩn bản vẽ kỹ thuật */
    if (layers.grid !== false) {
      ctx.save();
      ctx.strokeStyle = COL.border;
      ctx.globalAlpha = 0.48;
      ctx.lineWidth = 0.8;
      ctx.beginPath();
      for (let x = 10; x < ARENA_W; x += 10) {
        const yMin = (x > 60 && x < 120) ? 60 : 0;
        ctx.moveTo(X(x), Y(yMin));
        ctx.lineTo(X(x), Y(ARENA_H));
      }
      for (let y = 10; y < ARENA_H; y += 10) {
        if (y < 60) {
          ctx.moveTo(X(0), Y(y)); ctx.lineTo(X(60), Y(y));
          ctx.moveTo(X(120), Y(y)); ctx.lineTo(X(180), Y(y));
        } else {
          ctx.moveTo(X(0), Y(y)); ctx.lineTo(X(180), Y(y));
        }
      }
      ctx.stroke();
      ctx.restore();
    }

    /* 3. Ranh giới 60×60, dấu căn (+) bản vẽ & nhãn Ô 1..Ô 5 */
    ctx.save();
    ctx.strokeStyle = COL.border;
    ctx.lineWidth = 1.2;
    ctx.strokeRect(X(0), Y(60), 60 * sc, 60 * sc);
    ctx.strokeRect(X(0), Y(120), 60 * sc, 60 * sc);
    ctx.strokeRect(X(60), Y(120), 60 * sc, 60 * sc);
    ctx.strokeRect(X(120), Y(120), 60 * sc, 60 * sc);
    ctx.strokeRect(X(120), Y(60), 60 * sc, 60 * sc);

    ctx.strokeStyle = COL.primary;
    ctx.globalAlpha = 0.65;
    ctx.lineWidth = 1.2;
    for (const [fx, fy] of [[60, 60], [60, 120], [120, 60], [120, 120]]) {
      drawCrosshair(ctx, X(fx), Y(fy), 5);
    }
    ctx.globalAlpha = 1;

    ctx.font = "600 12px 'Be Vietnam Pro', system-ui, sans-serif";
    ctx.fillStyle = COL.dim2;
    for (const [lx, ly, label, align] of tileLabels) {
      ctx.textAlign = align;
      ctx.fillText(label, X(lx), Y(ly));
    }
    ctx.restore();

    /* 4. Vùng cấm đi tắt [60..120] × [0..60] kèm gạch chéo nhận diện */
    ctx.save();
    ctx.fillStyle = COL.zone;
    ctx.fillRect(X(60), Y(60), 60 * sc, 60 * sc);
    ctx.beginPath();
    ctx.rect(X(60), Y(60), 60 * sc, 60 * sc);
    ctx.clip();
    ctx.strokeStyle = COL.danger;
    ctx.globalAlpha = 0.24;
    ctx.lineWidth = 1.5;
    for (let d = -60; d <= 120; d += 8) {
      ctx.beginPath();
      ctx.moveTo(X(60 + d), Y(0));
      ctx.lineTo(X(60 + d + 60), Y(60));
      ctx.stroke();
    }
    ctx.restore();

    ctx.save();
    ctx.strokeStyle = COL.danger;
    ctx.lineWidth = 1.5;
    ctx.setLineDash([5, 4]);
    ctx.strokeRect(X(60), Y(60), 60 * sc, 60 * sc);
    ctx.setLineDash([]);
    ctx.fillStyle = COL.danger;
    ctx.font = "700 12px 'Be Vietnam Pro', system-ui, sans-serif";
    ctx.textAlign = "center";
    ctx.fillText("CẤM ĐI TẮT", X(90), Y(32));
    ctx.font = "500 12px 'JetBrains Mono', monospace";
    ctx.fillStyle = COL.dim;
    ctx.fillText("60 × 60 cm", X(90), Y(23));
    ctx.restore();

    /* 5. Vạch chia phần */
    if (mapData && layers.parts && mapData.part_lines) {
      ctx.save();
      ctx.strokeStyle = COL.primary;
      ctx.globalAlpha = 0.5;
      ctx.setLineDash([3, 4]);
      ctx.lineWidth = 1;
      ctx.beginPath();
      for (const [a, b] of mapData.part_lines) {
        ctx.moveTo(X(a[0]), Y(a[1]));
        ctx.lineTo(X(b[0]), Y(b[1]));
      }
      ctx.stroke();
      ctx.restore();
    }

    /* 6. Băng dính đen ngoài biên chữ U (độ dày chuẩn 2 cm) */
    ctx.save();
    ctx.strokeStyle = COL.edge;
    ctx.lineWidth = Math.max(2.5, 2.0 * sc);
    ctx.lineCap = "square";
    ctx.beginPath();
    ctx.moveTo(X(0), Y(0));
    ctx.lineTo(X(0), Y(ARENA_H));
    ctx.lineTo(X(ARENA_W), Y(ARENA_H));
    ctx.lineTo(X(ARENA_W), Y(0));
    ctx.moveTo(X(60), Y(0));
    ctx.lineTo(X(60), Y(60));
    ctx.lineTo(X(120), Y(60));
    ctx.lineTo(X(120), Y(0));
    ctx.stroke();
    ctx.restore();

    /* 7. Vạch Xuất phát (xanh nét đứt) & Vạch Đích (ô ca-rô) */
    ctx.save();
    ctx.lineWidth = Math.max(3, 1.5 * sc);
    ctx.strokeStyle = COL.ok;
    ctx.setLineDash([Math.max(6, 3 * sc), Math.max(4, 2 * sc)]);
    ctx.beginPath();
    ctx.moveTo(X(0), Y(0));
    ctx.lineTo(X(60), Y(0));
    ctx.stroke();
    ctx.setLineDash([]);

    const segs = 12;
    const cw = (60 * sc) / segs;
    const ch = Math.max(3, 1.4 * sc);
    for (let i = 0; i < segs; i++) {
      ctx.fillStyle = i % 2 === 0 ? COL.warn : COL.panel;
      ctx.fillRect(X(120) + i * cw, Y(0) - ch, cw, ch);
      ctx.fillStyle = i % 2 === 1 ? COL.warn : COL.panel;
      ctx.fillRect(X(120) + i * cw, Y(0), cw, ch);
    }
    ctx.strokeStyle = COL.warn;
    ctx.lineWidth = 1;
    ctx.strokeRect(X(120), Y(0) - ch, 60 * sc, ch * 2);

    ctx.font = "700 12px 'Be Vietnam Pro', system-ui, sans-serif";
    ctx.textAlign = "center";
    ctx.fillStyle = COL.ok;
    ctx.fillText("XUẤT PHÁT", X(30), Y(-17));
    ctx.fillStyle = COL.warn;
    ctx.fillText("ĐÍCH", X(150), Y(-17));
    ctx.restore();

    /* 8. Thước đo mét khắc vạch quanh mép trái & mép trên */
    ctx.save();
    ctx.strokeStyle = COL.dim2;
    ctx.lineWidth = 1;
    ctx.beginPath();
    for (let x = 10; x <= ARENA_W; x += 10) {
      const len = (x % 30 === 0) ? 5 : 2.5;
      ctx.moveTo(X(x), Y(ARENA_H));
      ctx.lineTo(X(x), Y(ARENA_H) - len);
    }
    for (let y = 0; y <= ARENA_H; y += 10) {
      const len = (y % 30 === 0) ? 5 : 2.5;
      ctx.moveTo(X(0), Y(y));
      ctx.lineTo(X(0) - len, Y(y));
    }
    ctx.stroke();

    ctx.font = "500 12px 'JetBrains Mono', monospace";
    ctx.fillStyle = COL.dim2;
    ctx.textAlign = "center";
    for (let x = 30; x <= ARENA_W; x += 30) {
      ctx.fillText(String(x), X(x), Y(ARENA_H) - 8);
    }
    ctx.textAlign = "right";
    ctx.textBaseline = "middle";
    for (let y = 0; y <= ARENA_H; y += 30) {
      ctx.fillText(String(y), X(0) - 8, Y(y));
    }
    ctx.restore();

    /* 9. Các khối vật cản 10×10 cm & quỹ đạo */
    const riskyLookup = new Map();
    if (mapData && mapData.clearance && Array.isArray(mapData.clearance.risky_cubes)) {
      for (const rk of mapData.clearance.risky_cubes) {
        riskyLookup.set(`${rk.x},${rk.y}`, rk.level);
      }
    }

    if (mapData) {
      if (layers.cubes !== false && Array.isArray(mapData.cubes)) {
        mapData.cubes.forEach(([cx, cy], idx) => {
          const risk = riskyLookup.get(`${cx},${cy}`);
          const rx = X(cx - 5);
          const ry = Y(cy + 5);
          const rw = 10 * sc;
          ctx.save();
          ctx.fillStyle = COL.cube;
          ctx.fillRect(rx, ry, rw, rw);
          if (rw >= 12) {
            ctx.fillStyle = COL["cube-top"] || COL.cube;
            ctx.fillRect(rx + 1.5, ry + 1.5, Math.max(0, rw - 3), Math.max(0, rw * 0.28));
          }
          ctx.strokeStyle = risk === "collision" ? COL.danger : risk === "tight" ? COL.warn : COL["cube-line"];
          ctx.lineWidth = risk ? 2.0 : 1.2;
          ctx.strokeRect(rx, ry, rw, rw);
          if (rw >= 14) {
            ctx.fillStyle = risk === "collision" ? COL.danger : COL.text;
            ctx.font = "600 12px 'JetBrains Mono', monospace";
            ctx.textAlign = "center";
            ctx.textBaseline = "middle";
            ctx.fillText(String(idx + 1), X(cx), Y(cy));
          }
          ctx.restore();
        });
      }

      /* 4 vị trí bốc thăm ứng viên Lượt 2 */
      if (layers.random !== false && Array.isArray(mapData.random)) {
        ctx.save();
        ctx.font = "600 12px 'JetBrains Mono', monospace";
        ctx.textAlign = "center";
        ctx.textBaseline = "middle";
        mapData.random.forEach(([cx, cy], idx) => {
          ctx.strokeStyle = COL.warn;
          ctx.lineWidth = 1.4;
          ctx.setLineDash([4, 3]);
          ctx.strokeRect(X(cx - 5), Y(cy + 5), 10 * sc, 10 * sc);
          ctx.setLineDash([]);
          ctx.fillStyle = COL.warn;
          ctx.fillText(`?${idx + 1}`, X(cx), Y(cy));
        });
        ctx.restore();
      }

      /* Khối ngẫu nhiên đã chọn cho Lượt 2 */
      if (layers.random !== false && mapData.random_placed) {
        const [rx0, ry0] = mapData.random_placed;
        const rk = riskyLookup.get(`${rx0},${ry0}`);
        ctx.save();
        ctx.fillStyle = rk === "collision" ? COL.danger : COL.warn;
        ctx.globalAlpha = 0.28;
        ctx.fillRect(X(rx0 - 5), Y(ry0 + 5), 10 * sc, 10 * sc);
        ctx.globalAlpha = 1;
        ctx.strokeStyle = rk === "collision" ? COL.danger : COL.warn;
        ctx.lineWidth = 2.4;
        ctx.strokeRect(X(rx0 - 5), Y(ry0 + 5), 10 * sc, 10 * sc);
        ctx.fillStyle = rk === "collision" ? COL.danger : COL.warn;
        ctx.font = "700 12px 'JetBrains Mono', monospace";
        ctx.textAlign = "center";
        ctx.textBaseline = "middle";
        ctx.fillText("RND", X(rx0), Y(ry0));
        ctx.restore();
      }

      if (layers.golden) {
        drawPath(ctx, mapData.golden, X, Y, COL.dim2, 2.0, [6, 4]);
      }
      if (layers.taught !== false && mapData.taught && mapData.taught.points) {
        drawPath(ctx, mapData.taught.points, X, Y, COL.ok, 2.4, null);
      }
    }

    /* 10. Vệt chạy thực tế */
    if (opts.trail && opts.trail.length > 1) {
      drawPath(ctx, opts.trail, X, Y, COL.primary, 2.2, null);
    }

    /* 11. Thân xe, nón tia ToF & nhãn số đo cm ngay đầu tia */
    const tlm = opts.telemetry;
    const pose = opts.pose;
    if (tlm && pose) {
      const { x, y, th } = pose;
      const c = Math.cos(th);
      const s = Math.sin(th);
      const R = (lx, ly) => [X(x + lx * c - ly * s), Y(y + lx * s + ly * c)];

      if (layers.tof !== false && Array.isArray(tlm.tof_cm)) {
        tlm.tof_cm.forEach((cm, i) => {
          const a = th + TOF_ANG[i] * Math.PI / 180;
          const [sx, sy] = R(TOF_OFX[i], TOF_OFY[i]);
          const len = (cm >= 255 ? 140 : cm) * sc;
          const ex = sx + Math.cos(a) * len;
          const ey = sy - Math.sin(a) * len;
          const a1 = a - 0.22;
          const a2 = a + 0.22;
          const col = opts.tofColor ? opts.tofColor(cm) : COL.ok;

          ctx.save();
          ctx.strokeStyle = col;
          ctx.globalAlpha = 0.85;
          ctx.lineWidth = 1.6;
          ctx.beginPath();
          ctx.moveTo(sx, sy);
          ctx.lineTo(ex, ey);
          ctx.stroke();

          ctx.globalAlpha = 0.14;
          ctx.beginPath();
          ctx.moveTo(sx, sy);
          ctx.lineTo(sx + Math.cos(a1) * len, sy - Math.sin(a1) * len);
          ctx.arc(sx, sy, len, -a1, -a2, true);
          ctx.closePath();
          ctx.fillStyle = col;
          ctx.fill();

          if (cm < 255 && len >= 18) {
            ctx.globalAlpha = 0.96;
            ctx.fillStyle = col;
            ctx.beginPath();
            ctx.arc(ex, ey, 2.5, 0, Math.PI * 2);
            ctx.fill();

            const tag = `${cm}`;
            ctx.font = "600 12px 'JetBrains Mono', monospace";
            const tw = Math.ceil(ctx.measureText(tag).width) + 8;
            const thPx = 17;
            const lx = Math.max(tw / 2 + 4, Math.min(W - tw / 2 - 4, ex));
            const ly = Math.max(thPx / 2 + 4, Math.min(H - thPx / 2 - 4, ey));
            ctx.fillStyle = COL.panel;
            ctx.fillRect(lx - tw / 2, ly - thPx / 2, tw, thPx);
            ctx.strokeStyle = col;
            ctx.lineWidth = 1;
            ctx.strokeRect(lx - tw / 2, ly - thPx / 2, tw, thPx);
            ctx.fillStyle = col;
            ctx.textAlign = "center";
            ctx.textBaseline = "middle";
            ctx.fillText(tag, lx, ly + 0.5);
          }
          ctx.restore();
        });
      }

      /* Thân xe 10×14 cm Team 16 */
      const body = [[7, 0], [5, -4], [-6, -4], [-6, 4], [5, 4]].map(p => R(p[0], p[1]));
      ctx.save();
      ctx.fillStyle = COL.primary;
      ctx.beginPath();
      ctx.moveTo(body[0][0], body[0][1]);
      for (let i = 1; i < body.length; i++) ctx.lineTo(body[i][0], body[i][1]);
      ctx.closePath();
      ctx.fill();
      ctx.strokeStyle = COL.bg;
      ctx.lineWidth = 1.6;
      ctx.stroke();

      /* Mắt vạch SENS1 (PB0 hoạt động) & SENS2 (PB1 đóng) */
      const [s1x, s1y] = R(4.87, 3.27);
      const [s2x, s2y] = R(4.87, -3.27);
      const s1Tape = !!(opts.line && opts.line.left_tape);
      ctx.fillStyle = opts.line ? (s1Tape ? COL.danger : COL.ok) : COL.dim;
      ctx.beginPath();
      ctx.arc(s1x, s1y, Math.max(2.8, 0.55 * sc), 0, Math.PI * 2);
      ctx.fill();
      ctx.strokeStyle = COL.bg;
      ctx.stroke();

      ctx.strokeStyle = COL.dim2;
      ctx.lineWidth = 1.4;
      ctx.beginPath();
      ctx.moveTo(s2x - 2.8, s2y - 2.8); ctx.lineTo(s2x + 2.8, s2y + 2.8);
      ctx.moveTo(s2x + 2.8, s2y - 2.8); ctx.lineTo(s2x - 2.8, s2y + 2.8);
      ctx.stroke();
      ctx.restore();
    }

    return tf;
  }

  function attachPanZoom(canvas, view, onRedraw) {
    let panning = false;
    let startX = 0;
    let startY = 0;
    let basePanX = 0;
    let basePanY = 0;

    canvas.addEventListener("wheel", e => {
      e.preventDefault();
      const factor = e.deltaY < 0 ? 1.12 : 0.89;
      view.zoom = Math.max(0.75, Math.min(4.0, view.zoom * factor));
      if (onRedraw) onRedraw();
    }, { passive: false });

    canvas.addEventListener("pointerdown", e => {
      if (e.button === 1 || e.button === 0) {
        panning = true;
        startX = e.clientX;
        startY = e.clientY;
        basePanX = view.panX;
        basePanY = view.panY;
        canvas.setPointerCapture(e.pointerId);
      }
    });
    canvas.addEventListener("pointermove", e => {
      if (!panning) return;
      view.panX = basePanX + (e.clientX - startX);
      view.panY = basePanY + (e.clientY - startY);
      if (onRedraw) onRedraw();
    });
    const endPan = () => { panning = false; };
    canvas.addEventListener("pointerup", endPan);
    canvas.addEventListener("pointercancel", endPan);
  }

  global.MapRenderer = {
    ARENA_W,
    ARENA_H,
    arenaZoneAndPart,
    createViewState,
    computeTransform,
    drawArena,
    attachPanZoom,
  };
})(window);
