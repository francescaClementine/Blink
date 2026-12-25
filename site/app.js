(() => {
  const DURATION_MS = 20_000;
  const RADIUS = 120;
  const CIRCUMFERENCE = 2 * Math.PI * RADIUS;

  const dialog = document.getElementById("break-dialog");
  const openBtn = document.getElementById("try-break-btn");
  const closeBtn = document.getElementById("close-break-btn");
  const closeX = document.getElementById("close-break-x");
  const restartBtn = document.getElementById("restart-break-btn");
  const arc = document.getElementById("dialog-ring-arc");
  const countdownEl = document.getElementById("dialog-countdown");
  const statusEl = document.getElementById("dialog-status");

  const reducedMotionQuery = window.matchMedia("(prefers-reduced-motion: reduce)");

  let rafId = 0;
  let intervalId = 0;
  let startedAt = 0;

  if (arc) {
    arc.style.strokeDasharray = String(CIRCUMFERENCE);
    arc.style.strokeDashoffset = "0";
  }

  function stopTimers() {
    if (rafId) {
      cancelAnimationFrame(rafId);
      rafId = 0;
    }
    if (intervalId) {
      clearInterval(intervalId);
      intervalId = 0;
    }
  }

  function renderFrame(elapsedMs) {
    const safeElapsedMs = Math.max(0, elapsedMs);
    const remainingMs = Math.min(DURATION_MS, Math.max(0, DURATION_MS - safeElapsedMs));
    const ratio = remainingMs / DURATION_MS;
    const seconds = Math.ceil(remainingMs / 1000);

    if (arc) {
      arc.style.strokeDashoffset = String(CIRCUMFERENCE * (1 - ratio));
    }
    if (countdownEl) {
      countdownEl.textContent = String(seconds);
    }

    if (remainingMs <= 0) {
      stopTimers();
      if (statusEl) {
        statusEl.textContent = "Break complete. Welcome back.";
      }
      if (restartBtn) {
        restartBtn.hidden = false;
      }
      return true;
    }
    return false;
  }

  function startCountdown() {
    stopTimers();
    if (statusEl) {
      statusEl.textContent = "Look far away and blink.";
    }
    if (restartBtn) {
      restartBtn.hidden = true;
    }

    startedAt = performance.now();
    renderFrame(0);

    if (reducedMotionQuery.matches) {
      intervalId = window.setInterval(() => {
        renderFrame(performance.now() - startedAt);
      }, 1000);
    } else {
      const step = (now) => {
        if (!renderFrame(now - startedAt)) {
          rafId = requestAnimationFrame(step);
        }
      };
      rafId = requestAnimationFrame(step);
    }
  }

  if (dialog && openBtn) {
    openBtn.addEventListener("click", () => {
      if (!dialog.open) {
        dialog.showModal();
      }
      startCountdown();
    });

    if (closeBtn) {
      closeBtn.addEventListener("click", () => dialog.close());
    }
    if (closeX) {
      closeX.addEventListener("click", () => dialog.close());
    }
    if (restartBtn) {
      restartBtn.addEventListener("click", () => startCountdown());
    }

    dialog.addEventListener("close", () => {
      stopTimers();
      dialog.returnValue = "";
    });
  }

  // Platform tabs in Download section
  const tabs = Array.from(document.querySelectorAll(".platform-tab"));
  const panels = Array.from(document.querySelectorAll(".download-panel"));

  function activateTab(activeTab) {
    const targetId = activeTab.getAttribute("aria-controls");
    for (const tab of tabs) {
      const selected = tab === activeTab;
      tab.classList.toggle("is-active", selected);
      tab.setAttribute("aria-selected", String(selected));
    }
    for (const panel of panels) {
      panel.hidden = panel.id !== targetId;
    }
  }

  for (const tab of tabs) {
    tab.addEventListener("click", () => activateTab(tab));
    tab.addEventListener("keydown", (event) => {
      const idx = tabs.indexOf(tab);
      if (event.key === "ArrowRight" || event.key === "ArrowLeft") {
        event.preventDefault();
        const next = tabs[(idx + (event.key === "ArrowRight" ? 1 : -1) + tabs.length) % tabs.length];
        activateTab(next);
        next.focus();
      }
    });
  }

  // Copy install command
  function fallbackCopy(text) {
    const area = document.createElement("textarea");
    area.value = text;
    area.setAttribute("readonly", "");
    area.style.position = "fixed";
    area.style.opacity = "0";
    document.body.appendChild(area);
    area.select();
    let ok = false;
    try {
      ok = document.execCommand("copy");
    } catch {
      ok = false;
    }
    area.remove();
    return ok;
  }

  for (const btn of document.querySelectorAll(".copy-btn")) {
    let resetTimer = 0;
    btn.addEventListener("click", async () => {
      const text = btn.getAttribute("data-copy") || "";
      if (!text) return;
      let copied = false;
      if (navigator.clipboard && navigator.clipboard.writeText) {
        try {
          await navigator.clipboard.writeText(text);
          copied = true;
        } catch {
          copied = fallbackCopy(text);
        }
      } else {
        copied = fallbackCopy(text);
      }

      btn.textContent = copied ? "Copied" : "Failed";
      if (resetTimer) {
        clearTimeout(resetTimer);
      }
      resetTimer = window.setTimeout(() => {
        btn.textContent = "Copy";
      }, 1600);
    });
  }
})();
