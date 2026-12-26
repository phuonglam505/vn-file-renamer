(() => {
  "use strict";

  const INITIAL_ITEMS = [
    { type: "dir", name: "Thư mục #1 (Chính thức)" },
    { type: "dir", name: "Ảnh Du Lịch Đà Nẵng - 2026" },
    { type: "file", name: "Báo cáo tài chính @2026 (Bản #1).PDF" },
    { type: "file", name: "Báo cáo.txt" },
    { type: "file", name: "Bao cao.txt" },
    { type: "file", name: "Hình ảnh kỷ niệm Đắk Lắk!!.JPG" },
    { type: "file", name: "Hợp đồng [Mới] & Phụ lục.DOCX" },
    { type: "file", name: "README_clean.txt" }
  ];

  let items = INITIAL_ITEMS.map((x) => ({ ...x }));

  const RESERVED = new Set([
    "CON", "PRN", "AUX", "NUL",
    "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
    "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"
  ]);

  function stripVietnamese(str) {
    return str
      .normalize("NFD")
      .replace(/[\u0300-\u036f]/g, "")
      .replace(/đ/g, "d")
      .replace(/Đ/g, "D")
      .normalize("NFC");
  }

  function applyCase(str, mode) {
    if (mode === "lower") return str.toLocaleLowerCase("vi-VN");
    if (mode === "upper") return str.toLocaleUpperCase("vi-VN");
    if (mode === "title") {
      return str
        .toLocaleLowerCase("vi-VN")
        .replace(/(^|[\s_-])(\p{L})/gu, (_, sep, ch) => sep + ch.toLocaleUpperCase("vi-VN"));
    }
    if (mode === "sentence") {
      const lower = str.toLocaleLowerCase("vi-VN");
      return lower.replace(/^(\s*)(\p{L})/u, (_, sp, ch) => sp + ch.toLocaleUpperCase("vi-VN"));
    }
    return str;
  }

  function transformOne(item, opts) {
    let base = item.name;
    let ext = "";
    if (item.type === "file") {
      const dot = item.name.lastIndexOf(".");
      if (dot > 0) {
        base = item.name.slice(0, dot);
        ext = item.name.slice(dot);
      }
    }

    if (opts.stripVn) base = stripVietnamese(base);

    if (opts.stripSpec) {
      const sep = opts.sep;
      base = base.replace(/[^\p{L}\p{N}]+/gu, sep || " ");
      if (sep) {
        const esc = sep.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");
        base = base.replace(new RegExp(`${esc}+`, "g"), sep).replace(new RegExp(`^${esc}|${esc}$`, "g"), "");
      } else {
        base = base.replace(/\s+/g, "");
      }
    } else {
      base = base.trim().replace(/\s+/g, " ");
    }

    base = applyCase(base, opts.caseMode);

    if (opts.trunc && opts.maxLen > 0 && base.length > opts.maxLen) {
      let cut = base.slice(0, opts.maxLen);
      const lastSep = Math.max(cut.lastIndexOf(" "), cut.lastIndexOf("_"), cut.lastIndexOf("-"));
      if (lastSep > Math.floor(opts.maxLen * 0.55)) {
        cut = cut.slice(0, lastSep);
      }
      base = cut.replace(/[\s_-]+$/, "");
    }

    if (!base) base = "unnamed";
    if (RESERVED.has(base.toUpperCase())) base = `${base}_file`;

    if (opts.lowerExt && ext) ext = ext.toLowerCase();
    return { base, ext, full: base + ext };
  }

  function renderSim() {
    const opts = {
      stripVn: document.getElementById("optStripVn").checked,
      stripSpec: document.getElementById("optStripSpec").checked,
      lowerExt: document.getElementById("optLowerExt").checked,
      sep: document.getElementById("optSep").value,
      caseMode: document.getElementById("optCase").value,
      trunc: document.getElementById("optTrunc").checked,
      maxLen: Math.max(8, Number(document.getElementById("optMaxLen").value) || 32)
    };

    const used = new Map();
    const rows = items.map((item) => {
      const res = transformOne(item, opts);
      let finalName = res.full;
      let dup = false;
      const key = `${item.type}:${finalName.toLowerCase()}`;
      if (used.has(key)) {
        dup = true;
        let idx = 1;
        while (used.has(`${item.type}:${(res.base + "_" + idx + res.ext).toLowerCase()}`)) {
          idx++;
        }
        finalName = `${res.base}_${idx}${res.ext}`;
      }
      used.set(`${item.type}:${finalName.toLowerCase()}`, true);
      const changed = finalName !== item.name;
      return { item, finalName, changed, dup };
    });

    const tbody = document.getElementById("simBody");
    tbody.innerHTML = rows
      .map(({ item, finalName, changed, dup }) => {
        const typeHtml = item.type === "dir"
          ? `<span class="type-badge">Thư mục</span>`
          : `<span class="type-badge type-file">Tệp</span>`;
        const nameCls = dup ? "new-dup" : changed ? "new-changed" : "new-same";
        const statusHtml = dup
          ? `<span class="status-dup">Trùng tên → thêm số</span>`
          : changed
            ? `<span class="status-ok">Sẵn sàng</span>`
            : `<span class="status-same">Không đổi</span>`;
        return `
          <tr>
            <td>${typeHtml}</td>
            <td class="mono">${escapeHtml(item.name)}</td>
            <td class="mono ${nameCls}">${escapeHtml(finalName)}</td>
            <td>${statusHtml}</td>
          </tr>`;
      })
      .join("");
  }

  function escapeHtml(s) {
    return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
  }

  ["optStripVn", "optStripSpec", "optLowerExt", "optSep", "optCase", "optTrunc", "optMaxLen"].forEach((id) => {
    document.getElementById(id).addEventListener("input", renderSim);
    document.getElementById(id).addEventListener("change", renderSim);
  });

  const customInput = document.getElementById("customNameInput");
  function addCustom() {
    const val = customInput.value.trim();
    if (!val) return;
    const isFile = /\.[a-zA-Z0-9]{1,6}$/.test(val);
    items.unshift({ type: isFile ? "file" : "dir", name: val });
    customInput.value = "";
    renderSim();
  }

  document.getElementById("addCustomBtn").addEventListener("click", addCustom);
  customInput.addEventListener("keydown", (e) => {
    if (e.key === "Enter") {
      e.preventDefault();
      addCustom();
    }
  });
  document.getElementById("resetSampleBtn").addEventListener("click", () => {
    items = INITIAL_ITEMS.map((x) => ({ ...x }));
    renderSim();
  });

  renderSim();

  // Lightbox
  const lightbox = document.getElementById("lightbox");
  document.getElementById("heroPreviewCard").addEventListener("click", () => {
    lightbox.hidden = false;
    document.body.style.overflow = "hidden";
  });
  function closeLightbox() {
    lightbox.hidden = true;
    document.body.style.overflow = "";
  }
  document.getElementById("lightboxClose").addEventListener("click", closeLightbox);
  lightbox.addEventListener("click", (e) => { if (e.target === lightbox) closeLightbox(); });
  document.addEventListener("keydown", (e) => { if (e.key === "Escape" && !lightbox.hidden) closeLightbox(); });

  // Mobile menu
  const menuToggle = document.getElementById("menuToggle");
  const mobileMenu = document.getElementById("mobileMenu");
  menuToggle.addEventListener("click", () => {
    const open = !mobileMenu.hidden;
    mobileMenu.hidden = open;
    menuToggle.setAttribute("aria-expanded", String(!open));
  });
  mobileMenu.querySelectorAll("a").forEach((a) => {
    a.addEventListener("click", () => {
      mobileMenu.hidden = true;
      menuToggle.setAttribute("aria-expanded", "false");
    });
  });
})();
