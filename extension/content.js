// EasyDownload In-Page Video Sniffer & Floating Download Bar
// Strictly renders OUTSIDE video players (top = rect.top - 34px) in the top window only.
// Subframes/iframes perform video sniffing only and NEVER inject DOM buttons.

(function() {
  if (window.__EasyDownloadContentInjected) return;
  window.__EasyDownloadContentInjected = true;

  const isIframe = window.top !== window.self;

  // After the extension is reloaded/updated, content scripts already in
  // open pages are orphaned: chrome.runtime turns undefined and any
  // sendMessage throws "Extension context invalidated". Go silent instead.
  const runtimeAlive = () => {
    try { return !!(typeof chrome !== "undefined" && chrome.runtime && chrome.runtime.id); }
    catch (e) { return false; }
  };
  const safeSend = (msg) => {
    if (!runtimeAlive()) return Promise.resolve(undefined);
    try { return chrome.runtime.sendMessage(msg).catch(() => {}); }
    catch (e) { return Promise.resolve(undefined); }
  };

  // -------------------------------------------------------------
  // 1. SUBFRAME / IFRAME LOGIC: SNIFF ONLY, NO DOM BUTTONS
  // -------------------------------------------------------------
  if (isIframe) {
    function formatDuration(sec) {
      if (!sec || isNaN(sec) || !isFinite(sec) || sec <= 0) return "";
      sec = Math.round(sec);
      const h = Math.floor(sec / 3600);
      const m = Math.floor((sec % 3600) / 60);
      const s = sec % 60;
      if (h > 0) {
        return `${h}:${String(m).padStart(2, "0")}:${String(s).padStart(2, "0")}`;
      }
      return `${String(m).padStart(2, "0")}:${String(s).padStart(2, "0")}`;
    }

    function notifyMedia(el) {
      if (!el) return;
      const isAudio = el.tagName === "AUDIO";
      let src = el.currentSrc || el.src;
      // Players that lazy-load via hls.js (e.g. javmit.com rawx-player) keep
      // the real manifest only in data-default-src/data-src until Play is
      // pressed; currentSrc is empty or a blob: URL before that.
      if (!src || !src.startsWith("http")) {
        src = el.getAttribute("data-default-src") || el.getAttribute("data-src") || "";
        if (src && !src.startsWith("http")) {
          try { src = new URL(src, location.href).href; } catch (e) { src = ""; }
        }
      }
      if (src && src.startsWith("http")) {
        let dur = (el.duration && !isNaN(el.duration) && isFinite(el.duration) && el.duration > 0) ? el.duration : 0;
        let res = (!isAudio && el.videoWidth && el.videoHeight) ? `${el.videoWidth}x${el.videoHeight}` : "";
        let audioFmt = "mp3";
        if (src.includes(".m4a") || src.includes(".aac")) audioFmt = "m4a";
        else if (src.includes(".flac")) audioFmt = "flac";
        else if (src.includes(".wav")) audioFmt = "wav";
        else if (src.includes(".ogg") || src.includes(".opus")) audioFmt = "ogg";

        safeSend({
          action: "videoDetected",
          stream: {
            url: src,
            title: "", // Empty so background.js assigns top-level tab.title
            type: isAudio ? `${audioFmt.toUpperCase()} Audio` : (src.includes(".m3u8") ? "HLS" : "HTML5 Video"),
            quality: isAudio ? `${audioFmt.toUpperCase()} 오디오` : "기본 화질",
            duration: dur,
            durationStr: formatDuration(dur),
            resolution: res,
            isAudioOnly: isAudio,
            audioFormat: audioFmt,
            detectedAt: new Date().toLocaleTimeString()
          }
        }).catch(() => {});
      }
    }

    const mediaEvents = ["play", "playing", "loadedmetadata", "loadeddata", "canplay", "timeupdate"];
    mediaEvents.forEach(evt => {
      window.addEventListener(evt, (e) => {
        if (e.target && (e.target.tagName === "VIDEO" || e.target.tagName === "AUDIO")) {
          notifyMedia(e.target);
        }
      }, true);
    });

    document.querySelectorAll("video, audio").forEach(notifyMedia);
    const subObserver = new MutationObserver(() => {
      document.querySelectorAll("video, audio").forEach(notifyMedia);
      checkHlsJsVideo();
      checkPerfHls();
    });
    subObserver.observe(document.body || document.documentElement, { childList: true, subtree: true });

    // javideo.net (play.javideo.net embed): the <video> lives inside the
    // <hlsjs-video> custom element's shadow DOM, so querySelector("video")
    // never finds it and its currentSrc is a blob: URL (hls.js + MSE).
    // The player keeps the real HLS manifest URL on the element's `source`
    // property ({src, type}). Read it directly and report it.
    let lastHlsJsSrc = "";
    // Fetch a manifest from inside the embed page (same-origin). Only a
    // fetch from here can read it; the background worker, yt-dlp, curl
    // and WinHTTP all get 403 (cross-site / non-browser TLS).
    // The manifest is a MASTER playlist whose variant URLs are relative
    // (e.g. "1080p/video.sb") to the EDGE URL (the redirect target of
    // /v/{token}), not to /v/{token} itself. So follow the best variant
    // (highest BANDWIDTH) and return the MEDIA playlist text + its final
    // URL, which the app must use as the base for segment URLs.
    // Returns { text: "", baseUrl: url } on failure.
    async function fetchMediaPlaylist(url) {
      let curUrl = url;
      let bestRes = "";
      let bestBw = -1;
      for (let hop = 0; hop < 2; hop++) {
        try {
          const r = await fetch(curUrl, { credentials: "same-origin" });
          if (!r.ok) return { text: "", baseUrl: url, resolution: "", duration: 0, bandwidth: 0 };
          const text = await r.text();
          if (!text.includes("#EXTM3U")) return { text: "", baseUrl: url, resolution: "", duration: 0, bandwidth: 0 };
          const finalUrl = r.url || curUrl;
          if (!text.includes("#EXT-X-STREAM-INF")) {
            let totalDur = 0;
            for (const raw of text.split("\n")) {
              const ln = raw.trim();
              if (ln.indexOf("#EXTINF:") === 0) {
                const d = parseFloat(ln.substring(8));
                if (!isNaN(d)) totalDur += d;
              }
            }
            return { text: text, baseUrl: finalUrl, resolution: bestRes, duration: totalDur, bandwidth: Math.max(0, bestBw) };
          }
          // master: pick the variant with the highest BANDWIDTH
          const lines = text.split("\n");
          let bestUrl = "";
          bestBw = -1;
          for (let i = 0; i < lines.length; i++) {
            const line = lines[i].trim();
            if (line.indexOf("#EXT-X-STREAM-INF:") === 0) {
              const bwMatch = line.match(/BANDWIDTH=(\d+)/i);
              const bw = bwMatch ? parseInt(bwMatch[1], 10) : 0;
              const resMatch = line.match(/RESOLUTION=(\d+x\d+)/i);
              const res = resMatch ? resMatch[1] : "";
              let vUrl = "";
              for (let j = i + 1; j < lines.length; j++) {
                const nx = lines[j].trim();
                if (nx && nx.charAt(0) !== "#") { vUrl = nx; break; }
              }
              if (vUrl) {
                try { vUrl = new URL(vUrl, finalUrl).href; } catch (e) { vUrl = ""; }
                if (vUrl && bw >= bestBw) { bestBw = bw; bestUrl = vUrl; bestRes = res; }
              }
            }
          }
          if (!bestUrl) return { text: "", baseUrl: url, resolution: "", duration: 0, bandwidth: 0 };
          curUrl = bestUrl;
        } catch (e) {
          return { text: "", baseUrl: url, resolution: "", duration: 0, bandwidth: 0 };
        }
      }
      return { text: "", baseUrl: url, resolution: "", duration: 0, bandwidth: 0 };
    }
    function buildHlsStreamObj(src, mp) {
      const pc = mp ? mp.text : "";
      const pBase = mp ? mp.baseUrl : src;
      const res = mp && mp.resolution ? mp.resolution : "";
      const dur = mp && mp.duration ? mp.duration : 0;
      const bw = mp && mp.bandwidth ? mp.bandwidth : 0;
      let qLabel = "HLS 고화질";
      if (res && res.includes("x")) {
        qLabel = res.split("x")[1] + "p";
      }
      let sizeStr = "";
      if (bw > 0 && dur > 0) {
        const bytes = Math.round((bw * dur) / 8);
        if (bytes >= 1024 * 1024 * 1024) sizeStr = "~" + (bytes / (1024 * 1024 * 1024)).toFixed(1) + " GB";
        else if (bytes >= 1024 * 1024) sizeStr = "~" + (bytes / (1024 * 1024)).toFixed(1) + " MB";
      }
      return {
        url: src,
        title: "",
        type: res ? `HLS (${res})` : "HLS",
        quality: qLabel,
        duration: dur,
        durationStr: formatDuration(dur),
        resolution: res,
        size: sizeStr,
        isAudioOnly: false,
        audioFormat: "mp3",
        detectedAt: new Date().toLocaleTimeString(),
        playlistContent: pc,
        playlistBaseUrl: pBase
      };
    }
    async function checkHlsJsVideo() {
      for (const host of document.querySelectorAll("hlsjs-video")) {
        let src = "";
        try {
          const s = host.source;
          if (s) src = (typeof s === "string") ? s : (s.src || "");
        } catch (e) {}
        // source.src is a RELATIVE URL ('/v/{token}') - resolve to absolute
        if (src && !src.startsWith("http")) {
          try { src = new URL(src, location.href).href; } catch (e) { src = ""; }
        }
        if (src && src.startsWith("http") && src !== lastHlsJsSrc) {
          lastHlsJsSrc = src;
          let mp = null;
          if (src.includes("play.javideo.net/v/")) {
            mp = await fetchMediaPlaylist(src);
          }
          safeSend({
            action: "videoDetected",
            stream: buildHlsStreamObj(src, mp)
          }).catch(() => {});
        }
      }
    }
    // javideo.net: find the HLS manifest URL from the page's own network
    // log (Performance API). Works even when the <video> is inside a
    // shadow DOM and the player keeps the URL in a private field that
    // an isolated-world content script cannot read (host.source throws).
    let lastPerfSrc = "";
    async function checkPerfHls() {
      let entries = [];
      try { entries = performance.getEntriesByType("resource") || []; } catch (e) { return; }
      for (const ent of entries) {
        const u = ent.name || "";
        if (!u || u === lastPerfSrc) continue;
        // javideo HLS manifest: extension-less /v/{token} on play.javideo.net
        if (u.indexOf("play.javideo.net/v/") !== -1) {
          lastPerfSrc = u;
          const mp = await fetchMediaPlaylist(u);
          safeSend({
            action: "videoDetected",
            stream: buildHlsStreamObj(u, mp)
          }).catch(() => {});
          break;
        }
      }
    }
    checkHlsJsVideo();
    checkPerfHls();
    setInterval(() => { checkHlsJsVideo(); checkPerfHls(); }, 1000);

    // Fetch HLS segments inside the embed iframe (same context as hls.js) and
    // relay them via background.js to http://127.0.0.1:18989/hls-segment so Chrome's
    // Mixed Content / Private Network Access rules never block the transfer.
    function arrayBufferToBase64(buf) {
      const bytes = new Uint8Array(buf);
      let binary = "";
      const chunk = 0x8000;
      for (let i = 0; i < bytes.length; i += chunk) {
        binary += String.fromCharCode.apply(null, bytes.subarray(i, i + chunk));
      }
      return btoa(binary);
    }
    let activeBridgeVideoUrl = "";
    function logBridge(msg) {
      safeSend({ action: "bridgeLog", msg: String(msg) }).catch(() => {});
    }
    async function fetchSegmentsInIframe(videoUrl, playlistContent, playlistBaseUrl, startIndex) {
      if (location.hostname !== "play.javideo.net") return;
      if (activeBridgeVideoUrl === videoUrl) return;
      activeBridgeVideoUrl = videoUrl;
      try {
        const lines = (playlistContent || "").split("\n");
        const segUrls = [];
        for (const raw of lines) {
          const line = raw.trim();
          if (!line || line.charAt(0) === "#") continue;
          try { segUrls.push(new URL(line, playlistBaseUrl || videoUrl).href); } catch (e) {}
        }
        logBridge(`iframe fetchSegments start total=${segUrls.length} startIndex=${startIndex || 0} base=${playlistBaseUrl}`);
        if (!segUrls.length) return;
        const CONCURRENCY = 4;
        // Resume: skip the prefix the app already has cached.
        let next = Math.min(Math.max(startIndex || 0, 0), segUrls.length);
        let done = 0;
        let loggedFirstErr = false;
        // A hung fetch/relay must not stall a worker forever (ADN-165 stopped
        // after 3 segments): time out after 30s and fall into the retry loop.
        async function fetchWithTimeout(url, opts) {
          const ctrl = new AbortController();
          const timer = setTimeout(() => ctrl.abort(), 30000);
          try {
            return await fetch(url, Object.assign({}, opts, { signal: ctrl.signal }));
          } finally {
            clearTimeout(timer);
          }
        }
        function relayWithTimeout(msg) {
          return Promise.race([
            safeSend(msg),
            new Promise((_, reject) => setTimeout(() => reject(new Error("relay timeout 30s")), 30000))
          ]);
        }
        async function worker() {
          while (next < segUrls.length) {
            const idx = next++;
            const segUrl = segUrls[idx];
            let segOk = false;
            for (let attempt = 0; attempt < 3; attempt++) {
              try {
                // Cross-origin CDNs returning Access-Control-Allow-Origin: * reject
                // credentials: "include" per Fetch/CORS spec; match hls.js ("same-origin").
                let r = await fetchWithTimeout(segUrl, { credentials: "same-origin" });
                if (r.status === 401 || r.status === 403) {
                  r = await fetchWithTimeout(segUrl, { credentials: "include" });
                }
                if (!r.ok) {
                  if (!loggedFirstErr) {
                    loggedFirstErr = true;
                    logBridge(`iframe seg ${idx} HTTP ${r.status} url=${segUrl}`);
                  }
                  continue;
                }
                const buf = await r.arrayBuffer();
                const b64 = arrayBufferToBase64(buf);
                const res = await relayWithTimeout({
                  action: "relayHlsSegment",
                  videoUrl: videoUrl,
                  idx: idx,
                  b64: b64
                });
                if (res && res.ok) { segOk = true; break; }
                if (!loggedFirstErr) {
                  loggedFirstErr = true;
                  logBridge(`iframe seg ${idx} relay failed: ${res ? res.error : "no-resp"}`);
                }
              } catch (e) {
                if (!loggedFirstErr) {
                  loggedFirstErr = true;
                  logBridge(`iframe seg ${idx} fetch err: ${String(e)}`);
                }
              }
            }
            if (!segOk) {
              // Never silently skip: the app must not merge an incomplete file.
              logBridge(`iframe seg ${idx} FAILED after 3 attempts url=${segUrl}`);
            }
            done++;
            if (done % 100 === 0 || done === segUrls.length) {
              logBridge(`iframe fetchSegments progress ${done}/${segUrls.length}`);
            }
          }
        }
        await Promise.all(Array.from({ length: Math.min(CONCURRENCY, segUrls.length) }, () => worker()));
      } finally {
        if (activeBridgeVideoUrl === videoUrl) activeBridgeVideoUrl = "";
      }
    }
    if (location.hostname === "play.javideo.net") {
      chrome.runtime.onMessage.addListener((msg) => {
        if (msg && msg.action === "fetchSegments" && msg.videoUrl) {
          fetchSegmentsInIframe(msg.videoUrl, msg.playlistContent || "", msg.playlistBaseUrl || "", msg.startIndex || 0);
        }
      });
    }

    // Stop execution in subframes - NO DOM BUTTONS CREATED INSIDE IFRAMES!
    return;
  }

  // -------------------------------------------------------------
  // 2. TOP FRAME ONLY: DOM BUTTONS & QUALITY DROPDOWN MENU
  // -------------------------------------------------------------
  // -------------------------------------------------------------
  // Filecrypt container + filekeeper.net auto-download
  // filecrypt.cc blocks non-browser clients (Cloudflare 403 even from the
  // PC), so the container can only be read through the browser. The content
  // script extracts the /Link/... rows here; background.js opens one link at
  // a time in a background tab, and this script clicks "Free download" on
  // the filekeeper.net page so the existing download interceptor can forward
  // the real URL to EasyDownload (tagged with the container group).
  // -------------------------------------------------------------
  (function filecryptInit() {
    try {
      const host = location.hostname;
      const path = location.pathname;

      // --- filekeeper.net/download: wait for "Free download", click it ---
      if (host.includes("filekeeper.net") && path.includes("/download")) {
        // Block ad popups: clicking "Free download" also opens an ad window
        // via window.open. Allow only filekeeper URLs and real file downloads;
        // block everything else (ad networks / landing pages).
        try {
          const origOpen = window.open.bind(window);
          window.open = function (url, ...rest) {
            const u = String(url || "");
            const isFile = /\.(rar|zip|7z|exe|msi|dmg|iso|mp4|mkv|avi|mov|pdf|bin|pkg|001|002|003)([?#]|$)/i.test(u);
            if (u.includes("filekeeper") || isFile) {
              return origOpen(url, ...rest);
            }
            console.log("[EasyDownload] filekeeper: blocked popup:", u);
            return null;
          };
        } catch (e) {}
        let clicked = false;
        const tryClick = () => {
          if (clicked) return false;
          const btns = Array.from(document.querySelectorAll("button, a, input[type=button], input[type=submit]"));
          const btn = btns.find(b => {
            const t = (b.textContent || b.value || "").trim().toLowerCase();
            return t === "free download" || t.includes("free download");
          });
          if (btn && !btn.disabled && btn.offsetParent !== null) {
            clicked = true;
            console.log("[EasyDownload] filekeeper: clicking Free download");
            btn.click();
            return true;
          }
          return false;
        };
        if (!tryClick()) {
          const obs = new MutationObserver(() => { if (tryClick()) obs.disconnect(); });
          obs.observe(document.documentElement, { childList: true, subtree: true });
          // Poll for 120s (not 30s): the filekeeper countdown is driven by
          // requestAnimationFrame, which is paused while the tab is in the
          // background, so the button can appear much later than 30s after
          // page load (e.g. when the user brings the tab forward). The
          // filecrypt 90s per-link timeout bounds the tab lifetime anyway.
          let n = 0;
          const iv = setInterval(() => {
            if (clicked || ++n > 120) { clearInterval(iv); obs.disconnect(); return; }
            if (tryClick()) { clearInterval(iv); obs.disconnect(); }
          }, 1000);
        }
        return;
      }

      // --- filecrypt.cc/Container/: extract /Link/... rows ---
      if (host.includes("filecrypt.cc") && path.startsWith("/Container/")) {
        // Block ad popups here too: opening a /Link/... also spawns ad windows
        // via window.open. Same rule as filekeeper: allow only filekeeper URLs
        // and real file downloads.
        try {
          const origOpen = window.open.bind(window);
          window.open = function (url, ...rest) {
            const u = String(url || "");
            const isFile = /\.(rar|zip|7z|exe|msi|dmg|iso|mp4|mkv|avi|mov|pdf|bin|pkg|001|002|003)([?#]|$)/i.test(u);
            if (u.includes("filekeeper") || u.includes("filecrypt") || isFile) {
              return origOpen(url, ...rest);
            }
            console.log("[EasyDownload] filecrypt: blocked popup:", u);
            return null;
          };
        } catch (e) {}
        const containerId = path.split("/").filter(Boolean).pop().replace(/\.html?$/i, "") || "unknown";
        const extractLinks = () => {
          const links = [];
          const seen = new Set();
          document.querySelectorAll('a[href*="/Link/"]').forEach(a => {
            const href = a.getAttribute("href") || "";
            if (!/\/Link\/[A-F0-9]+\.html?$/i.test(href)) return;
            const abs = new URL(href, location.origin).href;
            if (seen.has(abs)) return;
            seen.add(abs);
            let row = a.closest("tr") || a.closest("div") || a.parentElement;
            let filename = "";
            let size = "";
            if (row) {
              const text = row.textContent || "";
              const fm = text.match(/([A-Za-z0-9._\- ]+\.(?:rar|zip|7z|iso|mkv|mp4|exe|pdf|bin|pkg|001|002|003))/i);
              if (fm) filename = fm[1].trim();
              const sm = text.match(/(\d+(?:\.\d+)?\s*(?:GB|MB|KB))/i);
              if (sm) size = sm[1].trim();
            }
            links.push({ url: abs, filename, size });
          });
          return links;
        };

        const sendLinks = () => {
          const links = extractLinks();
          if (links.length === 0) return false;
          safeSend({
            action: "filecrypt-container",
            containerId,
            links
          }).catch(() => {});
          console.log("[EasyDownload] filecrypt container:", containerId, "links:", links.length);
          return true;
        };

        // Auto-start when EasyDownload opened this page (#easydownload hash).
        if (location.hash.includes("easydownload")) {
          let tries = 0;
          const iv = setInterval(() => {
            if (sendLinks() || ++tries > 10) clearInterval(iv);
          }, 1000);
        } else {
          // Manual trigger: floating button to download all files in the container.
          const showButton = () => {
            if (document.getElementById("easydownload-filecrypt-btn")) return;
            const links = extractLinks();
            if (links.length === 0) return;
            const btn = document.createElement("button");
            btn.id = "easydownload-filecrypt-btn";
            btn.textContent = "EasyDownload로 " + links.length + "개 파일 모두 받기";
            btn.style.cssText = "position:fixed;top:12px;right:12px;z-index:999999;background:#0284C7;color:#fff;border:0;border-radius:8px;padding:10px 14px;font-size:14px;font-weight:700;cursor:pointer;box-shadow:0 2px 10px rgba(0,0,0,.3);";
            btn.addEventListener("click", () => {
              btn.disabled = true;
              btn.textContent = "EasyDownload로 전송 중...";
              sendLinks();
            });
            document.body.appendChild(btn);
          };
          if (document.readyState === "loading") {
            document.addEventListener("DOMContentLoaded", showButton);
          } else {
            showButton();
          }
        }
      }
    } catch (e) {
      console.warn("[EasyDownload] filecrypt init error:", e);
    }
  })();

  let detectedStreams = [];
  const activeTargets = []; // { targetElement, buttonEl }
  let currentDropdown = null;
  let showVideoButtons = true;
  let appRunning = true;
  function refreshAppRunning() {
    safeSend({ action: "checkStatus" }).then((res) => {
      const running = !!(res && res.running);
      if (running !== appRunning) {
        appRunning = running;
        if (!appRunning) closeDropdown();
        updatePositions();
        if (appRunning) scanPageTargets();
      }
    }).catch(() => {});
  }
  refreshAppRunning();
  setInterval(refreshAppRunning, 5000);

  // Real-time synchronization of floating video button visibility setting
  try {
    chrome.storage.local.get(["showVideoButtons"], (res) => {
      if (res && res.showVideoButtons === false) {
        showVideoButtons = false;
        closeDropdown();
        updatePositions();
      }
    });
    chrome.storage.onChanged.addListener((changes, area) => {
      if (area === "local" && changes.showVideoButtons !== undefined) {
        showVideoButtons = changes.showVideoButtons.newValue !== false;
        if (!showVideoButtons) {
          closeDropdown();
        }
        updatePositions();
      }
    });
  } catch (e) {}

  function formatDuration(sec) {
    if (!sec || isNaN(sec) || !isFinite(sec) || sec <= 0) return "";
    sec = Math.round(sec);
    const h = Math.floor(sec / 3600);
    const m = Math.floor((sec % 3600) / 60);
    const s = sec % 60;
    if (h > 0) {
      return `${h}:${String(m).padStart(2, "0")}:${String(s).padStart(2, "0")}`;
    }
    return `${String(m).padStart(2, "0")}:${String(s).padStart(2, "0")}`;
  }

  // Permanent diagnostic logging to the app debug log (via background).
  function logUi(msg) {
    try { safeSend({ action: "bridgeLog", msg: "ui " + msg }).catch(() => {}); } catch (e) {}
  }

  // Sanitize YouTube video URLs by removing playlist & tracking noise (&list=, &start_radio=, etc.)
  function cleanYouTubeUrl(url) {
    if (!url) return url;
    try {
      const u = new URL(url);
      if (u.hostname.includes("youtube.com") || u.hostname.includes("youtu.be")) {
        if (u.pathname === "/watch" && u.searchParams.has("v")) {
          const vid = u.searchParams.get("v");
          return `${u.protocol}//${u.hostname}/watch?v=${vid}`;
        }
        if (u.pathname.startsWith("/shorts/")) {
          const parts = u.pathname.split("/").filter(Boolean);
          if (parts.length >= 2) {
            return `${u.protocol}//${u.hostname}/shorts/${parts[1]}`;
          }
        }
        if (u.hostname.includes("youtu.be")) {
          const vid = u.pathname.replace(/^\//, "").split("/")[0];
          if (vid) {
            return `https://www.youtube.com/watch?v=${vid}`;
          }
        }
      }
    } catch (e) {}
    return url;
  }

  function enrichStreamsFromDOM() {
    const mediaEls = document.querySelectorAll("video, audio");
    if (!mediaEls || mediaEls.length === 0) return;
    mediaEls.forEach(v => {
      let dur = (v.duration && !isNaN(v.duration) && isFinite(v.duration) && v.duration > 0) ? v.duration : 0;
      let res = (v.videoWidth && v.videoHeight) ? `${v.videoWidth}x${v.videoHeight}` : "";
      const src = v.currentSrc || v.src;

      detectedStreams.forEach(s => {
        const isMatch = (src && s.url === src) || (detectedStreams.length === 1);
        if (isMatch) {
          if (!s.duration && dur > 0) {
            s.duration = dur;
            s.durationStr = formatDuration(dur);
          }
          if (!s.resolution && res) {
            s.resolution = res;
          }
        }
      });
    });
  }

  // Inject Modern 3D Dark Titanium Metallic & Glassmorphism CSS Styles
  function injectStyles() {
    if (document.getElementById("easydl-styles")) return;
    const style = document.createElement("style");
    style.id = "easydl-styles";
    style.textContent = `
      @keyframes easydlFadeIn {
        from { opacity: 0; transform: translateY(-4px); }
        to { opacity: 1; transform: translateY(0); }
      }

      /* 3D Dark Titanium Hardware Metallic Button */
      .easydl-video-btn {
        position: fixed !important;
        z-index: 2147483647 !important;
        visibility: visible !important;
        opacity: 1 !important;
        pointer-events: auto !important;
        width: 30px !important;
        height: 30px !important;
        border-radius: 7px !important;
        cursor: pointer !important;
        display: none;
        align-items: center !important;
        justify-content: center !important;
        padding: 0 !important;
        margin: 0 !important;
        outline: none !important;
        user-select: none !important;
        box-sizing: border-box !important;
        background: linear-gradient(145deg, #374151 0%, #1f2937 35%, #111827 75%, #0a0e17 100%) !important;
        border: 1px solid rgba(56, 189, 248, 0.72) !important;
        box-shadow: 0 4px 14px rgba(0, 0, 0, 0.8),
                    0 0 8px rgba(56, 189, 248, 0.3),
                    inset 0 1px 1px rgba(255, 255, 255, 0.45),
                    inset 0 -2px 3px rgba(0, 0, 0, 0.75) !important;
        color: #38bdf8 !important;
        transition: transform 0.15s cubic-bezier(0.4, 0, 0.2, 1), box-shadow 0.15s, background 0.2s, border-color 0.2s, color 0.15s !important;
      }
      .easydl-video-btn:hover {
        background: linear-gradient(145deg, #4b5563 0%, #283548 35%, #162030 75%, #0f172a 100%) !important;
        border-color: rgba(56, 189, 248, 0.8) !important;
        box-shadow: 0 6px 16px rgba(0, 0, 0, 0.75),
                    0 0 10px rgba(56, 189, 248, 0.35),
                    inset 0 1px 1px rgba(255, 255, 255, 0.55),
                    inset 0 -2px 3px rgba(0, 0, 0, 0.8) !important;
        transform: scale(1.08) !important;
        color: #7dd3fc !important;
      }
      .easydl-video-btn:active, .easydl-video-btn.active {
        background: linear-gradient(145deg, #111827 0%, #1f2937 60%, #374151 100%) !important;
        box-shadow: inset 0 2px 6px rgba(0, 0, 0, 0.85),
                    inset 0 1px 2px rgba(0, 0, 0, 0.9) !important;
        transform: translateY(1px) scale(0.96) !important;
      }

      /* 2. Silver Chrome (Polished Aluminum 3D Metallic) */
      .easydl-video-btn svg {
        width: 15px !important;
        height: 15px !important;
        flex-shrink: 0 !important;
        pointer-events: none !important;
        filter: drop-shadow(0 1px 1px rgba(0, 0, 0, 0.4)) !important;
      }
      .easydl-badge-count {
        background: rgba(56, 189, 248, 0.25) !important;
        color: #38bdf8 !important;
        border: 1px solid rgba(56, 189, 248, 0.5) !important;
        border-radius: 10px !important;
        padding: 1px 6px !important;
        font-size: 10px !important;
        font-weight: 700 !important;
        line-height: 1.2 !important;
      }
      .easydl-video-btn:hover .easydl-badge-count {
        background: #ffffff !important;
        color: #0284c7 !important;
        border-color: #ffffff !important;
      }
      .easydl-arrow {
        transition: transform 0.15s !important;
      }
      .easydl-video-btn.active .easydl-arrow {
        transform: rotate(180deg) !important;
      }

      /* Dropdown Menu */
      .easydl-stream-menu {
        position: fixed !important;
        z-index: 2147483647 !important;
        visibility: visible !important;
        opacity: 1 !important;
        pointer-events: auto !important;
        width: 380px !important;
        max-width: calc(100vw - 20px) !important;
        background: #0f172a !important;
        border: 1px solid rgba(56, 189, 248, 0.5) !important;
        border-radius: 10px !important;
        box-shadow: 0 16px 36px rgba(0, 0, 0, 0.75), 0 0 0 1px rgba(255, 255, 255, 0.05) !important;
        color: #f1f5f9 !important;
        font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif !important;
        font-size: 12px !important;
        overflow: hidden !important;
        display: flex !important;
        flex-direction: column !important;
        animation: easydlFadeIn 0.15s ease-out !important;
        box-sizing: border-box !important;
        user-select: none !important;
      }
      .easydl-menu-header {
        display: flex !important;
        align-items: center !important;
        justify-content: space-between !important;
        padding: 10px 14px !important;
        background: #1e293b !important;
        border-bottom: 1px solid #334155 !important;
      }
      .easydl-menu-title {
        display: flex !important;
        align-items: center !important;
        gap: 6px !important;
        font-size: 13px !important;
        font-weight: 700 !important;
        color: #38bdf8 !important;
      }
      .easydl-menu-close {
        background: transparent !important;
        border: none !important;
        color: #94a3b8 !important;
        font-size: 16px !important;
        cursor: pointer !important;
        padding: 0 4px !important;
        line-height: 1 !important;
      }
      .easydl-menu-close:hover {
        color: #f1f5f9 !important;
      }
      .easydl-menu-body {
        max-height: 280px !important;
        overflow-y: auto !important;
        padding: 8px !important;
        display: flex !important;
        flex-direction: column !important;
        gap: 6px !important;
      }
      .easydl-stream-card {
        background: #1e293b !important;
        border: 1px solid #334155 !important;
        border-radius: 6px !important;
        padding: 8px 10px !important;
        display: flex !important;
        align-items: center !important;
        justify-content: space-between !important;
        gap: 8px !important;
        transition: border-color 0.15s, background 0.15s !important;
        cursor: pointer !important;
      }
      .easydl-stream-card:hover {
        border-color: #38bdf8 !important;
        background: #243248 !important;
      }
      .easydl-stream-info {
        flex: 1 !important;
        min-width: 0 !important;
      }
      .easydl-stream-title {
        font-size: 12px !important;
        font-weight: 600 !important;
        color: #f8fafc !important;
        white-space: nowrap !important;
        overflow: hidden !important;
        text-overflow: ellipsis !important;
        margin-bottom: 3px !important;
      }
      .easydl-stream-meta {
        display: flex !important;
        align-items: center !important;
        flex-wrap: wrap !important;
        gap: 5px !important;
        font-size: 11px !important;
        color: #94a3b8 !important;
        margin-top: 2px !important;
      }
      .easydl-meta-pill {
        display: inline-flex !important;
        align-items: center !important;
        gap: 3px !important;
        background: rgba(255, 255, 255, 0.07) !important;
        padding: 1px 5px !important;
        border-radius: 4px !important;
        border: 1px solid rgba(255, 255, 255, 0.1) !important;
        color: #cbd5e1 !important;
        font-size: 10.5px !important;
        line-height: 1.2 !important;
        white-space: nowrap !important;
      }
      .easydl-badge-q {
        font-size: 10px !important;
        font-weight: 700 !important;
        padding: 2px 6px !important;
        border-radius: 4px !important;
        background: rgba(56, 189, 248, 0.15) !important;
        color: #38bdf8 !important;
        border: 1px solid rgba(56, 189, 248, 0.3) !important;
        line-height: 1 !important;
      }
      .easydl-badge-q.high {
        background: rgba(16, 185, 129, 0.15) !important;
        color: #34d399 !important;
        border-color: rgba(16, 185, 129, 0.3) !important;
      }
      .easydl-badge-q.audio {
        background: rgba(236, 72, 153, 0.18) !important;
        color: #f472b6 !important;
        border-color: rgba(236, 72, 153, 0.4) !important;
      }
      .easydl-dl-btn {
        background: #0284c7 !important;
        border: 1px solid #38bdf8 !important;
        color: #ffffff !important;
        font-size: 11px !important;
        font-weight: 600 !important;
        border-radius: 5px !important;
        padding: 5px 10px !important;
        cursor: pointer !important;
        display: flex !important;
        align-items: center !important;
        gap: 4px !important;
        white-space: nowrap !important;
        transition: background 0.15s, transform 0.1s !important;
      }
      .easydl-dl-btn:hover {
        background: #0369a1 !important;
        transform: scale(1.03) !important;
      }
      .easydl-dl-btn:disabled {
        background: #475569 !important;
        border-color: #64748b !important;
        color: #94a3b8 !important;
        cursor: not-allowed !important;
        transform: none !important;
      }
      .easydl-menu-footer {
        padding: 8px 12px !important;
        background: #0f172a !important;
        border-top: 1px solid #1e293b !important;
        font-size: 11px !important;
        color: #64748b !important;
        text-align: center !important;
      }
      .easydl-empty {
        padding: 24px 16px !important;
        text-align: center !important;
        color: #94a3b8 !important;
        font-size: 12px !important;
      }
    `;
    (document.head || document.documentElement).appendChild(style);
  }

  // Add detected stream to cache
  function addStream(stream) {
    if (!stream || !stream.url) return;
    // Related-video preview clips are not the playing video (missav).
    if (/\/preview\.(mp4|webm|m4v)(\?|#|$)/i.test(stream.url)) return;
    const dedupKey = stream.dedupKey || "";
    if (lastPikPakFileId && dedupKey.startsWith("pikpak:") && !dedupKey.startsWith(`pikpak:${lastPikPakFileId}:`)) {
      return;
    }
    if (stream.duration && !stream.durationStr) {
      stream.durationStr = formatDuration(stream.duration);
    }
    const idx = detectedStreams.findIndex(s => s.url === stream.url || (dedupKey && s.dedupKey === dedupKey));
    if (idx !== -1) {
      // Update metadata if richer (including authoritative modal title)
      if (stream.preferTitle && stream.title) {
        detectedStreams[idx].title = stream.title;
        detectedStreams[idx].preferTitle = true;
      } else if (stream.title && !detectedStreams[idx].preferTitle &&
                 (!detectedStreams[idx].title || /^(recently saved|pikpak|shared by\b|웹 비디오|웹 동영상|동영상 스트림)/i.test(detectedStreams[idx].title))) {
        detectedStreams[idx].title = stream.title;
      }
      if (stream.size && !detectedStreams[idx].size) detectedStreams[idx].size = stream.size;
      if (stream.duration && !detectedStreams[idx].duration) {
        detectedStreams[idx].duration = stream.duration;
        detectedStreams[idx].durationStr = stream.durationStr || formatDuration(stream.duration);
      }
      if (stream.resolution && !detectedStreams[idx].resolution) {
        detectedStreams[idx].resolution = stream.resolution;
      }
      return;
    }
    detectedStreams.push(stream);
    updateAllButtonsUI();
    expandMasterPlaylist(stream);
  }

  const expandedPlaylists = new Set();
  async function expandMasterPlaylist(stream) {
    const url = stream.url || "";
    const looksHls = /\.m3u8(\?|#|$)/i.test(url) || (stream.type && stream.type.includes("HLS"));
    if (!looksHls || stream.resolution || expandedPlaylists.has(url)) return;
    expandedPlaylists.add(url);
    try {
      const res = await fetch(url, { credentials: "include" });
      logUi(`expandPlaylist status=${res.status} host=${new URL(url).hostname}`);
      if (!res.ok) return;
      const text = await res.text();
      if (!text.includes("#EXT-X-STREAM-INF")) { logUi("expandPlaylist media playlist, keep"); return; }
      const lines = text.split("\n");
      const variants = [];
      for (let i = 0; i < lines.length; ++i) {
        const line = lines[i].trim();
        if (!line.startsWith("#EXT-X-STREAM-INF:")) continue;
        const resM = line.match(/RESOLUTION=(\d+x\d+)/i);
        const bwM = line.match(/BANDWIDTH=(\d+)/i);
        let vUrl = "";
        for (let j = i + 1; j < lines.length; ++j) {
          const n = lines[j].trim();
          if (n && !n.startsWith("#")) { vUrl = new URL(n, url).href; break; }
        }
        if (!vUrl) continue;
        const resolution = resM ? resM[1] : "";
        const height = resolution ? resolution.split("x")[1] + "p" : "";
        variants.push({
          url: vUrl,
          dedupKey: "",
          title: stream.title || "",
          preferTitle: !!stream.preferTitle,
          referer: stream.referer || location.href,
          type: "HLS Stream",
          quality: height || (bwM ? Math.round(parseInt(bwM[1]) / 1000) + "k" : "HLS"),
          resolution: resolution,
          duration: stream.duration || 0,
          durationStr: stream.durationStr || "",
          size: "",
          isAudioOnly: false,
          audioFormat: "mp3",
          detectedAt: new Date().toLocaleTimeString()
        });
      }
      if (!variants.length) return;
      // Replace the raw master entry with its quality variants; also drop
      // the raw media-playlist entry of the currently playing variant.
      const variantUrls = new Set(variants.map(v => v.url));
      for (let i = detectedStreams.length - 1; i >= 0; --i) {
        const u = detectedStreams[i].url;
        if (u === url || variantUrls.has(u)) detectedStreams.splice(i, 1);
      }
      variants.sort((a, b) => (parseInt(b.quality) || 0) - (parseInt(a.quality) || 0));
      variants.forEach(v => detectedStreams.push(v));
      updateAllButtonsUI();
      logUi(`expandPlaylist variants=${variants.length}`);
      if (currentDropdown) renderDropdownMenu(currentDropdown.buttonEl);
    } catch (e) { logUi("expandPlaylist error: " + String(e && e.message || e)); }
  }

  function getUiHostRoot() {
    return document.fullscreenElement || document.webkitFullscreenElement || document.body || document.documentElement;
  }

  function collectMediaElements(root = document, out = []) {
    if (!root || !root.querySelectorAll) return out;
    root.querySelectorAll("video, audio").forEach(el => out.push(el));
    root.querySelectorAll("*").forEach(el => {
      if (el.shadowRoot) collectMediaElements(el.shadowRoot, out);
    });
    return out;
  }

  function formatStreamBytes(bytes) {
    if (!bytes || bytes <= 0) return "";
    if (bytes >= 1024 * 1024 * 1024) return (bytes / (1024 * 1024 * 1024)).toFixed(2) + " GB";
    if (bytes >= 1024 * 1024) return (bytes / (1024 * 1024)).toFixed(1) + " MB";
    if (bytes >= 1024) return (bytes / 1024).toFixed(1) + " KB";
    return bytes + " B";
  }

  const reportedTopMediaUrls = new Map();
  let lastPikPakFileId = "";

  function getPikPakModalInfo() {
    const playerEl = document.querySelector('blockquote[class*="player-container-"]');
    let fileId = "";
    if (playerEl) {
      const m = (playerEl.className || "").match(/player-container-([A-Za-z0-9_-]+)/);
      if (m) fileId = m[1];
    }
    let modalTitle = "";
    const exactTitleEl = document.querySelector(".file-manager-container > .header > .title, .file-manager-container .header span.title");
    if (exactTitleEl && exactTitleEl.textContent) {
      const t = exactTitleEl.textContent.trim();
      if (t) modalTitle = t;
    }
    if (!modalTitle) {
      const altTitleEl = document.querySelector(".file-manager-container .header .name, .file-manager-container .header [class*='title']");
      if (altTitleEl && altTitleEl.textContent) {
        const t = altTitleEl.textContent.trim();
        if (t && !/저장|로그인|바로 시청/i.test(t)) modalTitle = t;
      }
    }
    return { fileId, modalTitle };
  }

  function isGenericPikPakTitle(t) {
    if (!t) return true;
    const s = t.trim();
    return /^(recently saved|pikpak|shared by\b|최근 저장|내 파일|my files)/i.test(s);
  }

  function notifyTopMedia(el) {
    if (!el) return;
    const isAudio = el.tagName === "AUDIO";
    let src = el.currentSrc || el.src || "";
    // hls.js lazy players (e.g. javmit.com rawx-player): no src at all until
    // Play (and its ad) runs; the manifest URL sits in data-default-src.
    if (!/^https?:\/\//i.test(src)) {
      src = el.getAttribute("data-default-src") || el.getAttribute("data-src") || "";
      if (src && !/^https?:\/\//i.test(src)) {
        try { src = new URL(src, location.href).href; } catch (e) { src = ""; }
      }
    }
    if (!src || !/^https?:\/\//i.test(src)) return;

    const dur = (el.duration && !isNaN(el.duration) && isFinite(el.duration) && el.duration > 0) ? el.duration : 0;
    const res = (!isAudio && el.videoWidth && el.videoHeight) ? `${el.videoWidth}x${el.videoHeight}` : "";

    let title = "";
    let preferTitle = false;
    let dedupKey = "";
    let quality = isAudio ? `${(src.includes(".m4a") || src.includes(".aac")) ? "M4A" : "MP3"} 오디오` : "원본 화질";
    let size = "";

    if (location.hostname.includes("mypikpak.com")) {
      const pp = getPikPakModalInfo();
      if (pp.modalTitle) {
        title = pp.modalTitle;
        preferTitle = true;
      }
      try {
        const u = new URL(src);
        const fid = u.searchParams.get("fileid") || pp.fileId;
        const cat = (u.searchParams.get("category") || "").toLowerCase();
        const fBytes = parseInt(u.searchParams.get("f") || "0", 10);
        if (fid) dedupKey = `pikpak:${fid}:${cat || "original"}`;
        if (cat === "original") quality = "원본 MP4";
        else if (cat) quality = "고화질 MP4";
        if (fBytes > 0) size = formatStreamBytes(fBytes);
      } catch (e) {}
    }

    const sig = `${src}|${Math.round(dur)}|${res}|${title}`;
    if (reportedTopMediaUrls.get(src) === sig) return;
    reportedTopMediaUrls.set(src, sig);

    let audioFmt = "mp3";
    if (src.includes(".m4a") || src.includes(".aac")) audioFmt = "m4a";
    else if (src.includes(".flac")) audioFmt = "flac";
    else if (src.includes(".wav")) audioFmt = "wav";
    else if (src.includes(".ogg") || src.includes(".opus")) audioFmt = "ogg";

    const streamObj = {
      url: src,
      dedupKey: dedupKey,
      title: title,
      preferTitle: preferTitle,
      referer: location.href,
      type: isAudio ? `${audioFmt.toUpperCase()} Audio` : (src.includes(".m3u8") ? "HLS" : "MP4 Video"),
      quality: quality,
      duration: dur,
      durationStr: formatDuration(dur),
      resolution: res,
      size: size,
      isAudioOnly: isAudio,
      audioFormat: audioFmt,
      detectedAt: new Date().toLocaleTimeString()
    };

    addStream(streamObj);
    safeSend({ action: "videoDetected", stream: streamObj }).catch(() => {});
  }

  function scanPikPakResources() {
    if (!location.hostname.includes("mypikpak.com")) return;
    const pp = getPikPakModalInfo();
    if (pp.fileId && pp.fileId !== lastPikPakFileId) {
      lastPikPakFileId = pp.fileId;
      for (let i = detectedStreams.length - 1; i >= 0; --i) {
        const dk = detectedStreams[i].dedupKey || "";
        if (dk.startsWith("pikpak:") && !dk.startsWith(`pikpak:${pp.fileId}:`)) {
          detectedStreams.splice(i, 1);
        }
      }
      updateAllButtonsUI();
    }

    let entries = [];
    try { entries = performance.getEntriesByType("resource") || []; } catch (e) { return; }
    const activeVideo = document.querySelector("video");
    const dur = (activeVideo && activeVideo.duration && !isNaN(activeVideo.duration) && isFinite(activeVideo.duration) && activeVideo.duration > 0) ? activeVideo.duration : 0;
    const res = (activeVideo && activeVideo.videoWidth && activeVideo.videoHeight) ? `${activeVideo.videoWidth}x${activeVideo.videoHeight}` : "";

    for (const ent of entries) {
      const rawUrl = ent.name || "";
      if (!rawUrl || (!rawUrl.includes("mypikpak.com/download") && !rawUrl.includes("mypikpak.com/ts_downloader"))) continue;

      let targetUrl = rawUrl;
      try {
        const parsed = new URL(rawUrl);
        if (parsed.pathname.includes("/ts_downloader")) {
          const inner = parsed.searchParams.get("url");
          if (inner && /^https?:\/\//i.test(inner)) targetUrl = inner;
        }
        const u = new URL(targetUrl);
        if (!/^dl-[^.]+\.mypikpak\.com$/i.test(u.hostname) || !u.pathname.startsWith("/download")) continue;
        const fid = u.searchParams.get("fileid") || "";
        if (pp.fileId && fid && fid !== pp.fileId) continue;

        const cat = (u.searchParams.get("category") || "").toLowerCase();
        const fBytes = parseInt(u.searchParams.get("f") || "0", 10);
        const dedupKey = fid ? `pikpak:${fid}:${cat || "default"}` : "";
        const sig = `${targetUrl}|${Math.round(dur)}|${res}|${pp.modalTitle || ""}`;
        if (reportedTopMediaUrls.get(targetUrl) === sig) continue;
        reportedTopMediaUrls.set(targetUrl, sig);

        const streamObj = {
          url: targetUrl,
          dedupKey: dedupKey,
          title: pp.modalTitle || "",
          preferTitle: !!pp.modalTitle,
          referer: location.href,
          type: "MP4 Video",
          quality: cat === "original" ? "원본 MP4" : "고화질 MP4",
          duration: dur,
          durationStr: formatDuration(dur),
          resolution: res,
          size: fBytes > 0 ? formatStreamBytes(fBytes) : "",
          isAudioOnly: false,
          audioFormat: "mp3",
          detectedAt: new Date().toLocaleTimeString()
        };
        addStream(streamObj);
        safeSend({ action: "videoDetected", stream: streamObj }).catch(() => {});
      } catch (e) {}
    }
  }

  // Update button text and badge count
  function updateAllButtonsUI() {
    activeTargets.forEach(({ buttonEl }) => {
      const countEl = buttonEl.querySelector(".easydl-badge-count");
      if (countEl) {
        countEl.textContent = detectedStreams.length || "1";
        countEl.style.display = detectedStreams.length > 1 ? "inline-block" : "none";
      }
    });
  }

  // Check if an iframe is likely a video player
  function isPlayerIframe(iframe) {
    try {
      const rect = iframe.getBoundingClientRect();
      if (rect.width < 250 || rect.height < 140) return false;
      const src = (iframe.src || "").toLowerCase();
      const id = (iframe.id || "").toLowerCase();
      const cls = (iframe.className || "").toLowerCase();

      if (src.includes("player") || src.includes("embed") || src.includes("video") ||
          src.includes("stream") || src.includes("recordplay") || src.includes("m3u8") ||
          src.includes("tube") || src.includes("/e/") || src.includes("/v/") ||
          id.includes("player") || cls.includes("player") ||
          src.includes("f4scdn") || src.includes("f4stream") || src.includes("streamwish") ||
          src.includes("streamtape") || src.includes("hglink") || src.includes("playmogo") ||
          src.includes("ryderjet")) {
        return true;
      }
      // If streams are already detected and this is a primary video frame on the page
      if (detectedStreams.length > 0 && rect.width >= 320 && rect.height >= 180) {
        return true;
      }
    } catch (e) {}
    return false;
  }

  // Trigger download of a specific stream
  function triggerDownload(stream, dlBtn, cardTitle) {
    if (dlBtn) {
      dlBtn.textContent = "전송 중...";
      dlBtn.disabled = true;
    }

    let pageTitle = document.title ? document.title.replace(/[\\/:*?"<>|]/g, "_").trim() : "웹_동영상";
    let streamTitle = (cardTitle || stream.title || pageTitle).trim();
    if (location.hostname.includes("mypikpak.com")) {
      const pp = getPikPakModalInfo();
      if (pp.modalTitle && (isGenericPikPakTitle(streamTitle) || isGenericPikPakTitle(stream.title))) {
        streamTitle = pp.modalTitle;
      }
    }

    // Separate quality suffix if present
    let qSuffix = "";
    const qMatch = streamTitle.match(/(\s*\[[^\]]+\])/);
    if (qMatch) {
      qSuffix = qMatch[1];
      streamTitle = streamTitle.replace(qMatch[1], "").trim();
    }

    // Strip site suffix, clean forbidden chars, and limit to 50 chars
    streamTitle = streamTitle.replace(/\s*[-|_|–—|\|]\s*(SupJav|JavDB|MissAV|123AV|YouTube|FC2|Dailymotion|Vimeo|Twitch|Bilibili|XVIDEOS|Pornhub|SpankBang|AV01\.tv|AV01\.media|AV01|PikPak(?:\s+Cloud)?)\s*$/i, "");
    streamTitle = streamTitle.replace(/^(AV01\.tv|AV01\.media|AV01|123AV)\s*[-|_|–—|\|]\s*/i, "");
    streamTitle = streamTitle.replace(/\.(html?|m3u8|mp4|ts|mkv|webm|mp3|m4a|aac|flac|wav|ogg|opus|vtt|srt|ass|ssa)$/i, "");
    streamTitle = streamTitle.replace(/[\\/:*?"<>|]/g, "_").replace(/\s+/g, " ").trim();
    if (streamTitle.length > 50) {
      streamTitle = streamTitle.substring(0, 50).trim();
    }
    const ext = stream.isSubtitleOnly
      ? `${stream.subtitleLang ? "." + stream.subtitleLang : ""}${stream.subtitleExt || ".vtt"}`
      : (stream.isAudioOnly ? `.${stream.audioFormat || "mp3"}` : ".mp4");
    streamTitle = `${streamTitle}${qSuffix}${ext}`;

    if (stream.isSubtitleOnly) {
      // Subtitles are plain files: hand them to the app's normal download
      // path (with this page as Referer) so they land next to the video.
      safeSend({
        action: "downloadUrl",
        url: stream.url,
        originalUrl: window.location.href,
        filename: streamTitle,
        referer: stream.referer || window.location.href
      }, (res) => {
        if (dlBtn) {
          if (res && res.success) {
            dlBtn.textContent = "전송 완료 ✓";
            dlBtn.style.background = "#10b981";
            dlBtn.style.borderColor = "#10b981";
            setTimeout(() => { closeDropdown(); }, 800);
          } else if (res && res.appOff) {
            appRunning = false;
            closeDropdown();
            updatePositions();
          } else {
            dlBtn.textContent = "실패";
            dlBtn.style.background = "#ef4444";
            dlBtn.style.borderColor = "#ef4444";
            setTimeout(() => {
              dlBtn.textContent = "다운로드";
              dlBtn.disabled = false;
              dlBtn.style.background = "";
              dlBtn.style.borderColor = "";
            }, 2000);
          }
        }
      });
      return;
    }

    safeSend({
      action: "downloadVideo",
      videoUrl: cleanYouTubeUrl(stream.url),
      title: streamTitle,
      pageUrl: cleanYouTubeUrl(window.location.href),
      referer: stream.referer || window.location.href,
      type: stream.type || "hls",
      isAudioOnly: !!stream.isAudioOnly,
      audioFormat: stream.audioFormat || "mp3"
    }, (res) => {
      if (dlBtn) {
        if (res && res.success) {
          dlBtn.textContent = "전송 완료 ✓";
          dlBtn.style.background = "#10b981";
          dlBtn.style.borderColor = "#10b981";
          setTimeout(() => {
            closeDropdown();
          }, 800);
        } else if (res && res.appOff) {
          appRunning = false;
          closeDropdown();
          updatePositions();
        } else {
          dlBtn.textContent = "실패";
          dlBtn.style.background = "#ef4444";
          dlBtn.style.borderColor = "#ef4444";
          setTimeout(() => {
            dlBtn.textContent = "다운로드";
            dlBtn.disabled = false;
            dlBtn.style.background = "";
            dlBtn.style.borderColor = "";
          }, 2000);
        }
      }
    });
  }

  // Close Quality Dropdown Menu
  function closeDropdown() {
    if (currentDropdown) {
      currentDropdown.menuEl.remove();
      if (currentDropdown.buttonEl) {
        currentDropdown.buttonEl.classList.remove("active");
      }
      currentDropdown = null;
    }
  }

  // Open Quality Dropdown Menu directly below button
  function openDropdown(buttonEl) {
    if (currentDropdown && currentDropdown.buttonEl === buttonEl) {
      closeDropdown();
      return;
    }
    closeDropdown();

    injectStyles();

    // If on YouTube, always ensure current active video URL is 100% synchronized!
    if (location.hostname.includes("youtube.com") || location.hostname.includes("youtu.be")) {
      const cleanUrl = cleanYouTubeUrl(location.href);
      if (cleanUrl.includes("/watch") || cleanUrl.includes("/shorts/") || location.hostname.includes("youtu.be")) {
        let ytTitle = document.title ? document.title.replace(/\s*-\s*YouTube\s*$/i, "").trim() : "YouTube 동영상";
        const ytVideo = document.querySelector("video.html5-main-video") || document.querySelector("video");
        let dur = (ytVideo && ytVideo.duration && !isNaN(ytVideo.duration) && isFinite(ytVideo.duration)) ? ytVideo.duration : 0;
        let res = (ytVideo && ytVideo.videoWidth && ytVideo.videoHeight) ? `${ytVideo.videoWidth}x${ytVideo.videoHeight}` : "";
        detectedStreams = [
          {
            url: cleanUrl,
            title: ytTitle,
            type: "YouTube 최고 화질 (1080p/4K)",
            quality: "1080p/4K 영상",
            duration: dur,
            durationStr: formatDuration(dur),
            resolution: res,
            size: "동영상 + 음원",
            isAudioOnly: false
          },
          {
            url: cleanUrl,
            title: ytTitle,
            type: "MP3 오디오 (320kbps 고음질)",
            quality: "🎵 MP3 오디오",
            duration: dur,
            durationStr: formatDuration(dur),
            resolution: "",
            size: "초고음질 320k",
            isAudioOnly: true,
            audioFormat: "mp3"
          },
          {
            url: cleanUrl,
            title: ytTitle,
            type: "M4A 오디오 (원본 무손실/고속)",
            quality: "🎵 M4A 오디오",
            duration: dur,
            durationStr: formatDuration(dur),
            resolution: "",
            size: "무손실 원본",
            isAudioOnly: true,
            audioFormat: "m4a"
          }
        ];
        renderDropdownMenu(buttonEl);
        return;
      }
    }

    logUi(`openDropdown host=${location.hostname} streams=${detectedStreams.length}`);
    // Enrich existing detectedStreams with DOM video element info
    try {
      enrichStreamsFromDOM();
      collectMediaElements().forEach(notifyTopMedia);
      scanPikPakResources();
      scanDeclaredStreams();
      scanSubtitleTracks();
    } catch (e) {
      logUi("openDropdown enrich error: " + String(e && e.message || e));
    }

    // Query latest videos from background to make sure all 1080p/720p/480p variants are loaded.
    // Render anyway if the callback never comes back (dead service worker etc.).
    let rendered = false;
    const renderOnce = () => {
      if (rendered) return;
      rendered = true;
      try { enrichStreamsFromDOM(); } catch (e) {}
      renderDropdownMenu(buttonEl);
    };
    setTimeout(() => {
      if (!rendered) logUi("openDropdown getVideos timeout, rendering local streams=" + detectedStreams.length);
      renderOnce();
    }, 800);
    safeSend({ action: "getVideos" }, (res) => {
      logUi(`openDropdown getVideos cb videos=${res && Array.isArray(res.videos) ? res.videos.length : "none"} err=${(typeof chrome !== "undefined" && chrome.runtime && chrome.runtime.lastError) ? chrome.runtime.lastError.message : ""}`);
      if (res && Array.isArray(res.videos)) {
        res.videos.forEach(s => addStream(s));
      }
      if (location.hostname.includes("mypikpak.com")) {
        const pp = getPikPakModalInfo();
        if (pp.modalTitle) {
          detectedStreams.forEach(s => {
            if (!s.preferTitle || isGenericPikPakTitle(s.title)) {
              s.title = pp.modalTitle;
              s.preferTitle = true;
            }
          });
        }
      }
      renderOnce();
    });
  }

  function renderDropdownMenu(buttonEl) {
    closeDropdown();

    const menu = document.createElement("div");
    menu.className = "easydl-stream-menu";

    // Header
    const header = document.createElement("div");
    header.className = "easydl-menu-header";
    header.innerHTML = `
      <div class="easydl-menu-title">
        <svg width="15" height="15" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round">
          <path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4"></path>
          <polyline points="7 10 12 15 17 10"></polyline>
          <line x1="12" y1="15" x2="12" y2="3"></line>
        </svg>
        <span>다운로드할 화질 선택</span>
      </div>
    `;

    const closeBtn = document.createElement("button");
    closeBtn.className = "easydl-menu-close";
    closeBtn.innerHTML = "&times;";
    closeBtn.title = "닫기";
    // handled by window capture-phase delegation
    header.appendChild(closeBtn);
    menu.appendChild(header);

    // Body
    const body = document.createElement("div");
    body.className = "easydl-menu-body";

    // Fallback stream if empty but video tag has a direct http(s) URL (skip blob:/data:)
    let streamList = [...detectedStreams];
    // Main video first: HLS playlists before plain files, longer duration
    // before shorter, subtitles last.
    if (streamList.some(s => /\.m3u8(\?|#|$)/i.test(s.url))) {
      streamList = streamList.filter(s => {
        if (/\.m3u8(\?|#|$)/i.test(s.url) || s.isSubtitleOnly) return true;
        const w = parseInt((s.resolution || "").split("x")[0]) || 0;
        const isAdClip = (s.duration && s.duration <= 30) && (w > 0 && w <= 320);
        return !isAdClip;
      });
    }
    streamList.sort((a, b) => {
      const rank = (s) => s.isSubtitleOnly ? 2 : ((s.type && s.type.includes("HLS")) || /\.m3u8(\?|#|$)/i.test(s.url) ? 0 : 1);
      const d = rank(a) - rank(b);
      if (d !== 0) return d;
      return (b.duration || 0) - (a.duration || 0);
    });
    if (streamList.length === 0) {
      const v = collectMediaElements().find(m => m.tagName === "VIDEO" && /^https?:\/\//i.test(m.currentSrc || m.src || ""));
      if (v && (v.currentSrc || v.src)) {
        streamList.push({
          url: v.currentSrc || v.src,
          title: document.title || "웹 비디오",
          type: "HTML5 Video",
          quality: "기본 화질"
        });
      }
    }

    if (streamList.length === 0) {
      body.innerHTML = `
        <div class="easydl-empty">
          <div>감지된 비디오 스트림이 없습니다.</div>
          <div style="font-size:11px; margin-top:4px; color:#64748b;">영상을 재생하면 화질 목록이 나타납니다.</div>
        </div>
      `;
    } else {
      streamList.forEach((s) => {
        const card = document.createElement("div");
        card.className = "easydl-stream-card";

        const info = document.createElement("div");
        info.className = "easydl-stream-info";

        const titleDiv = document.createElement("div");
        titleDiv.className = "easydl-stream-title";
        let displayTitle = (s.title || document.title || "웹_미디어").trim();
        let qSuffix = "";
        const qMatch = displayTitle.match(/(\s*\[[^\]]+\])/);
        if (qMatch) {
          qSuffix = qMatch[1];
          displayTitle = displayTitle.replace(qMatch[1], "").trim();
        }
        displayTitle = displayTitle.replace(/\s*[-|_|–—|\|]\s*(SupJav|JavDB|MissAV|123AV|YouTube|FC2|Dailymotion|Vimeo|Twitch|Bilibili|XVIDEOS|Pornhub|SpankBang|AV01\.tv|AV01\.media|AV01|PikPak(?:\s+Cloud)?)\s*$/i, "");
        displayTitle = displayTitle.replace(/^(AV01\.tv|AV01\.media|AV01|123AV)\s*[-|_|–—|\|]\s*/i, "");
        displayTitle = displayTitle.replace(/\.(html?|m3u8|mp4|ts|mkv|webm|mp3|m4a|aac|flac|wav|ogg|opus|vtt|srt|ass|ssa)$/i, "");
        displayTitle = displayTitle.replace(/[\\/:*?"<>|]/g, "_").replace(/\s+/g, " ").trim();
        if (displayTitle.length > 50) {
          displayTitle = displayTitle.substring(0, 50).trim();
        }
        const ext = s.isSubtitleOnly
          ? `${s.subtitleLang ? "." + s.subtitleLang : ""}${s.subtitleExt || ".vtt"}`
          : (s.isAudioOnly ? `.${s.audioFormat || "mp3"}` : ".mp4");
        displayTitle = `${displayTitle}${qSuffix}${ext}`;
        titleDiv.textContent = displayTitle;
        titleDiv.title = titleDiv.textContent;

        const metaDiv = document.createElement("div");
        metaDiv.className = "easydl-stream-meta";

        let q = s.quality || (s.type && s.type.includes("HLS") ? "HLS" : (s.isAudioOnly ? "오디오" : "VIDEO"));
        const isRawPlaylist = /HLS/.test(q) && !s.resolution;
        if (isRawPlaylist) q = "본편 영상 (최고 화질)";
        const isHigh = q.includes("1080") || q.includes("4K") || q.includes("HD");
        const isAudio = s.isAudioOnly || q.includes("오디오") || q.includes("MP3") || q.includes("M4A") || q.includes("Audio");

        const qBadge = document.createElement("span");
        qBadge.className = `easydl-badge-q ${isHigh ? "high" : ""} ${isAudio ? "audio" : ""}`.trim();
        qBadge.textContent = q;
        metaDiv.appendChild(qBadge);

        // Video Dimensions / Resolution (영상 크기)
        let resText = s.resolution || "";
        if (resText) {
          resText = resText.replace("x", "×");
          const resSpan = document.createElement("span");
          resSpan.className = "easydl-meta-pill";
          resSpan.textContent = `📐 ${resText}`;
          resSpan.title = `영상 해상도: ${resText}`;
          metaDiv.appendChild(resSpan);
        }

        // Playtime / Duration (플레이타임)
        let durText = s.durationStr || (s.duration ? formatDuration(s.duration) : "");
        if (durText) {
          const durSpan = document.createElement("span");
          durSpan.className = "easydl-meta-pill";
          durSpan.textContent = `⏱ ${durText}`;
          durSpan.title = `재생 시간: ${durText}`;
          metaDiv.appendChild(durSpan);
        }

        // File Size (용량)
        let sizeText = s.size || "";
        // Playlist file size (601 B) is not the video size; never show it.
        if (isRawPlaylist && !/^~/.test(sizeText)) sizeText = "";
        if (sizeText) {
          const sizeSpan = document.createElement("span");
          sizeSpan.className = "easydl-meta-pill";
          sizeSpan.textContent = `💾 ${sizeText}`;
          sizeSpan.title = `예상 파일 크기: ${sizeText}`;
          metaDiv.appendChild(sizeSpan);
        } else if (!resText && !durText) {
          const fallbackSpan = document.createElement("span");
          fallbackSpan.textContent = s.type || "";
          metaDiv.appendChild(fallbackSpan);
        }

        info.appendChild(titleDiv);
        info.appendChild(metaDiv);

        const dlBtn = document.createElement("button");
        dlBtn.className = "easydl-dl-btn";
        dlBtn.innerHTML = `
          <svg width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round">
            <path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4"></path>
            <polyline points="7 10 12 15 17 10"></polyline>
            <line x1="12" y1="15" x2="12" y2="3"></line>
          </svg>
          <span>다운로드</span>
        `;

        // Clicks are handled by the window capture-phase delegation below
        // (site pop-under handlers must not swallow our button clicks).
        dlBtn.__easydlStream = s;
        dlBtn.__easydlTitle = titleDiv.textContent;
        card.__easydlStream = s;
        card.__easydlBtn = dlBtn;
        card.__easydlTitle = titleDiv.textContent;

        card.appendChild(info);
        card.appendChild(dlBtn);
        body.appendChild(card);
      });
    }

    menu.appendChild(body);

    // Footer
    const footer = document.createElement("div");
    footer.className = "easydl-menu-footer";
    footer.textContent = "EasyDownload 가속기로 고속 분할 다운로드됩니다.";
    menu.appendChild(footer);

    // Inline !important display: site CSS like javmit's
    // `.single [class*="quality"]{display:none!important}` must never hide us.
    menu.style.setProperty("display", "flex", "important");
    getUiHostRoot().appendChild(menu);
    buttonEl.classList.add("active");
    currentDropdown = { menuEl: menu, buttonEl: buttonEl };

    positionDropdown(buttonEl, menu);
    try {
      const r = menu.getBoundingClientRect();
      const cs = getComputedStyle(menu);
      logUi(`menu rendered streams=${streamList.length} rect=${Math.round(r.left)},${Math.round(r.top)},${Math.round(r.width)}x${Math.round(r.height)} display=${cs.display} visibility=${cs.visibility} opacity=${cs.opacity} z=${cs.zIndex} connected=${menu.isConnected}`);
      setTimeout(() => {
        const r2 = menu.getBoundingClientRect();
        logUi(`menu after600ms connected=${menu.isConnected} rect=${Math.round(r2.left)},${Math.round(r2.top)},${Math.round(r2.width)}x${Math.round(r2.height)}`);
      }, 600);
    } catch (e) {
      logUi("menu log error: " + String(e && e.message || e));
    }
  }

  // Adjust dropdown position relative to button
  function positionDropdown(buttonEl, menu) {
    if (!buttonEl || !menu) return;
    const btnRect = buttonEl.getBoundingClientRect();
    const menuWidth = menu.offsetWidth || 380;
    const menuHeight = menu.offsetHeight || 280;

    let top = btnRect.bottom + 6;
    let left = btnRect.right - menuWidth;

    if (left + menuWidth > window.innerWidth - 10) {
      left = Math.max(10, window.innerWidth - menuWidth - 10);
    }
    if (left < 10) left = 10;
    if (top + menuHeight > window.innerHeight - 10) {
      top = Math.max(10, btnRect.top - menuHeight - 6);
    }

    menu.style.setProperty("top", Math.round(top) + "px", "important");
    menu.style.setProperty("left", Math.round(left) + "px", "important");
  }

  // Create or attach button to a target video or player iframe
  function attachButtonToTarget(target) {
    if (target.__hasEasyDlButton) return;
    target.__hasEasyDlButton = true;

    injectStyles();

    const btn = document.createElement("button");
    btn.className = "easydl-video-btn";
    btn.title = "EasyDownload 동영상 화질별 다운로드";
    btn.innerHTML = `
      <svg width="15" height="15" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round">
        <path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4"></path>
        <polyline points="7 10 12 15 17 10"></polyline>
        <line x1="12" y1="15" x2="12" y2="3"></line>
      </svg>
    `;

    // handled by window capture-phase delegation

    getUiHostRoot().appendChild(btn);
    activeTargets.push({ targetElement: target, buttonEl: btn });
    updateAllButtonsUI();
  }

  // Some players declare every quality in the DOM before playback starts
  // (javmit.com: quality buttons carry data-src=".../1080p/index.m3u8" and
  // data-label="1080P", plus og:video = master.m3u8). The manifest itself
  // is only fetched after Play/ad, so webRequest sniffing sees nothing
  // until then. Report the declared media URLs directly; the app resolves
  // a master playlist to its best variant and sends this page as Referer
  // (javmit's CDN 403s playlist/segments without it).
  const reportedDeclaredUrls = new Set();
  function scanDeclaredStreams() {
    const mediaExtRe = /\.(m3u8|mpd|mp4|webm|m4v)(\?|#|$)/i;
    const candidates = [];
    document.querySelectorAll("[data-default-src], [data-src]").forEach(el => {
      if (el.tagName === "VIDEO" || el.tagName === "AUDIO") return; // notifyTopMedia covers these
      const raw = el.getAttribute("data-default-src") || el.getAttribute("data-src") || "";
      if (raw && mediaExtRe.test(raw)) {
        candidates.push({ raw: raw, label: (el.getAttribute("data-label") || "").trim() });
      }
    });
    // javhd.today: each server button (Tubormax/Mangocloud/Myserver/...)
    // carries base64 data-embeds (JSON list of embed_serverNN.php?p=TOKEN);
    // the manifest only loads after Play in a cross-origin iframe. Report
    // every server by name so the user can pick; the app resolves the
    // chosen embed to its playlist/file and keeps that server on resume.
    document.querySelectorAll("[data-embeds]").forEach(el => {
      try {
        const urls = JSON.parse(atob(el.getAttribute("data-embeds") || ""));
        if (Array.isArray(urls)) {
          const u = urls.find(x => typeof x === "string" && x.includes("embed_server"));
          const name = (el.getAttribute("data-name") || "HLS").trim();
          if (u) candidates.push({ raw: u, label: name });
        }
      } catch (e) {}
    });
    document.querySelectorAll('meta[property="og:video"], meta[property="og:video:url"], meta[name="twitter:player:stream"]').forEach(el => {
      const raw = el.getAttribute("content") || "";
      if (raw && mediaExtRe.test(raw)) candidates.push({ raw: raw, label: "" });
    });
    if (!candidates.length) return;

    const v = document.querySelector("video");
    const dur = (v && v.duration && !isNaN(v.duration) && isFinite(v.duration) && v.duration > 0) ? v.duration : 0;
    const res = (v && v.videoWidth && v.videoHeight) ? `${v.videoWidth}x${v.videoHeight}` : "";

    for (const c of candidates) {
      let url = c.raw;
      if (!/^https?:\/\//i.test(url)) {
        try { url = new URL(url, location.href).href; } catch (e) { continue; }
      }
      if (reportedDeclaredUrls.has(url)) continue;
      reportedDeclaredUrls.add(url);

      const isHls = /\.m3u8(\?|#|$)/i.test(url) || url.includes("embed_server");
      let quality = isHls ? "HLS" : "원본 화질";
      if (c.label) {
        quality = /^auto$/i.test(c.label) ? "AUTO (최고 화질)" : c.label.replace(/P$/i, "p");
      }
      const streamObj = {
        url: url,
        dedupKey: "",
        title: "",
        preferTitle: false,
        referer: location.href,
        type: isHls ? "HLS" : "MP4 Video",
        quality: quality,
        duration: dur,
        durationStr: formatDuration(dur),
        resolution: res,
        size: "",
        isAudioOnly: false,
        audioFormat: "mp3",
        detectedAt: new Date().toLocaleTimeString()
      };
      addStream(streamObj);
      safeSend({ action: "videoDetected", stream: streamObj }).catch(() => {});
    }
  }

  // Subtitle tracks declared on the <video> (javmit.com ships 13 languages
  // as <track kind="subtitles" srclang="ko" src=".../subs/ko.vtt">).
  // Report each as a downloadable entry so the dropdown/popup can save the
  // .vtt next to the video file (same base name + ".ko.vtt").
  const reportedSubtitleUrls = new Set();
  function scanSubtitleTracks() {
    const tracks = document.querySelectorAll('video track[kind="subtitles"], video track[kind="captions"]');
    if (!tracks.length) return;
    const pageLang = (document.documentElement.lang || "").toLowerCase();
    const items = [];
    tracks.forEach(tr => {
      const raw = tr.getAttribute("src") || "";
      if (!raw) return;
      let url = raw;
      if (!/^https?:\/\//i.test(url)) {
        try { url = new URL(url, location.href).href; } catch (e) { return; }
      }
      if (reportedSubtitleUrls.has(url)) return;
      const lang = (tr.getAttribute("srclang") || "").trim().toLowerCase();
      const label = (tr.getAttribute("label") || "").trim();
      const extMatch = url.match(/\.(vtt|srt|ass|ssa)(\?|#|$)/i);
      items.push({
        url: url,
        lang: lang,
        label: label,
        ext: extMatch ? "." + extMatch[1].toLowerCase() : ".vtt",
        // Korean / page language first, then the rest in page order
        rank: (lang === "ko" || (pageLang && lang === pageLang)) ? 0 : 1
      });
    });
    items.sort((a, b) => a.rank - b.rank);
    for (const it of items) {
      reportedSubtitleUrls.add(it.url);
      const streamObj = {
        url: it.url,
        dedupKey: "",
        title: "",
        preferTitle: false,
        referer: location.href,
        type: "자막",
        quality: `${it.label || it.lang || "자막"} 자막`,
        duration: 0,
        durationStr: "",
        resolution: "",
        size: "",
        isAudioOnly: false,
        audioFormat: "mp3",
        isSubtitleOnly: true,
        subtitleLang: it.lang,
        subtitleExt: it.ext,
        detectedAt: new Date().toLocaleTimeString()
      };
      addStream(streamObj);
      safeSend({ action: "videoDetected", stream: streamObj }).catch(() => {});
    }
  }

  // Scan Top Window for <video>, <audio> and Player <iframe> elements
  function scanPageTargets() {
    // 1. Direct videos & audio elements (including open Shadow DOM)
    const mediaEls = collectMediaElements();
    mediaEls.forEach(m => {
      attachButtonToTarget(m);
      notifyTopMedia(m);
    });
    scanPikPakResources();
    scanDeclaredStreams();
    scanSubtitleTracks();

    // 2. Player Iframes (e.g., embed, recordplay, player)
    const iframes = document.querySelectorAll("iframe");
    iframes.forEach(f => {
      if (isPlayerIframe(f)) {
        attachButtonToTarget(f);
      }
    });

    updatePositions();
  }

  // Update position of all buttons to stay visible near the video / iframe / audio
  function updatePositions() {
    // Fullscreen: hide the floating buttons (and any open menu) so
    // they don't sit over the video.
    if (!appRunning || document.fullscreenElement || document.webkitFullscreenElement) {
      if (currentDropdown) closeDropdown();
      for (const { buttonEl } of activeTargets) buttonEl.style.display = "none";
      return;
    }
    const hostRoot = getUiHostRoot();
    for (let i = activeTargets.length - 1; i >= 0; --i) {
      const { targetElement, buttonEl } = activeTargets[i];
      if (!targetElement.isConnected) {
        buttonEl.remove();
        activeTargets.splice(i, 1);
        continue;
      }

      if (!showVideoButtons) {
        buttonEl.style.display = "none";
        continue;
      }

      if (buttonEl.parentElement !== hostRoot) {
        hostRoot.appendChild(buttonEl);
      }

      const rect = targetElement.getBoundingClientRect();
      const isAudio = targetElement.tagName === "AUDIO";
      const minW = isAudio ? 120 : 160;
      const minH = isAudio ? 24 : 90;
      // If element is not displayed, too small, or completely scrolled off screen
      if (rect.width < minW || rect.height < minH || rect.bottom <= 30 || rect.top >= window.innerHeight) {
        buttonEl.style.display = "none";
        continue;
      }

      buttonEl.style.display = "inline-flex";

      // Positioning:
      // Prefer placing strictly ABOVE the player (rect.top - 34px).
      // For full-viewport / fullscreen players whose top edge sits near y=0 (e.g., PikPak modal),
      // place slightly below top overlay headers (y >= 70) so it does not collide with close (X) buttons.
      const isFullViewportPlayer = !isAudio && rect.width >= window.innerWidth * 0.85 && rect.height >= window.innerHeight * 0.6;
      let top = rect.top - 34;
      let left = rect.right - 36; // 30px width + 6px right margin
      if (top < 4 && rect.bottom > 50) {
        if (isFullViewportPlayer) {
          top = Math.max(70, Math.round(rect.top) + 18);
          left = rect.right - 44;
        } else {
          top = 4;
        }
      }
      if (left < 6) left = 6;

      buttonEl.style.top = Math.round(top) + "px";
      buttonEl.style.left = Math.round(left) + "px";

      if (currentDropdown && currentDropdown.buttonEl === buttonEl) {
        if (currentDropdown.menuEl.parentElement !== hostRoot) {
          hostRoot.appendChild(currentDropdown.menuEl);
        }
        positionDropdown(buttonEl, currentDropdown.menuEl);
      }
    }
  }

  // Event Listeners for smooth positioning and dismissal
  window.addEventListener("scroll", updatePositions, { passive: true });
  window.addEventListener("resize", updatePositions, { passive: true });
  document.addEventListener("fullscreenchange", updatePositions);
  document.addEventListener("webkitfullscreenchange", updatePositions);
  setInterval(() => {
    scanPikPakResources();
    updatePositions();
  }, 400);

  // Capture-phase click delegation for our own UI. Sites like javmit.com
  // bind capture click handlers on the player (pop-under ads) and other
  // overlays can swallow clicks before a plain onclick on our button ever
  // fires; handling the click at window capture (the earliest point) and
  // stopping propagation keeps our button/dropdown working everywhere and
  // also keeps the site's pop-under from firing on our clicks.
  window.addEventListener("click", (e) => {
    const t = e.target;
    if (t && t.closest) {
      const floatBtn = t.closest(".easydl-video-btn");
      if (floatBtn) {
        logUi("floatBtn click");
        e.preventDefault();
        e.stopImmediatePropagation();
        openDropdown(floatBtn);
        return;
      }
      if (t.closest(".easydl-menu-close")) {
        e.preventDefault();
        e.stopImmediatePropagation();
        closeDropdown();
        return;
      }
      const dlBtn = t.closest(".easydl-dl-btn");
      if (dlBtn && dlBtn.__easydlStream) {
        e.preventDefault();
        e.stopImmediatePropagation();
        if (!dlBtn.disabled) triggerDownload(dlBtn.__easydlStream, dlBtn, dlBtn.__easydlTitle);
        return;
      }
      const card = t.closest(".easydl-stream-card");
      if (card && card.__easydlStream) {
        e.preventDefault();
        e.stopImmediatePropagation();
        if (card.__easydlBtn && !card.__easydlBtn.disabled) {
          triggerDownload(card.__easydlStream, card.__easydlBtn, card.__easydlTitle);
        }
        return;
      }
    }
    // Close dropdown on click outside
    if (currentDropdown) {
      if (!currentDropdown.menuEl.contains(e.target) && !currentDropdown.buttonEl.contains(e.target)) {
        closeDropdown();
      }
    }
  }, true);

  // Close on Escape key
  window.addEventListener("keydown", (e) => {
    if (e.key === "Escape" && currentDropdown) {
      closeDropdown();
    }
  });

  // Listen for detected streams from background.js
  chrome.runtime.onMessage.addListener((msg, sender, sendResponse) => {
    if (msg.action === "streamDetected" && msg.stream) {
      addStream(msg.stream);
      scanPageTargets();
      updatePositions();
    }
  });

  // Listen for media events to enrich streams from DOM in real time
  const topMediaEvents = ["play", "playing", "loadedmetadata", "loadeddata", "canplay", "timeupdate"];
  topMediaEvents.forEach(evt => {
    window.addEventListener(evt, (e) => {
      if (e.target && (e.target.tagName === "VIDEO" || e.target.tagName === "AUDIO")) {
        enrichStreamsFromDOM();
        notifyTopMedia(e.target);
        scanPikPakResources();
      }
    }, true);
  });

  // Initial query from background
  safeSend({ action: "getVideos" }, (res) => {
    if (res && Array.isArray(res.videos)) {
      res.videos.forEach(s => addStream(s));
    }
    scanPageTargets();
  });

  // YouTube in-page video detection & real-time SPA navigation tracking
  if (location.hostname.includes("youtube.com") || location.hostname.includes("youtu.be")) {
    let lastYouTubeUrl = "";

    function checkYouTubeVideo() {
      const rawUrl = location.href;
      const currentUrl = cleanYouTubeUrl(rawUrl);
      const isVideoPage = currentUrl.includes("/watch") || currentUrl.includes("/shorts/") || location.hostname.includes("youtu.be");

      if (!isVideoPage) {
        lastYouTubeUrl = rawUrl;
        return;
      }

      // If URL changed to a different video clip, completely reset previous cached streams!
      if (rawUrl !== lastYouTubeUrl) {
        detectedStreams = [];
        lastYouTubeUrl = rawUrl;
        safeSend({ action: "resetTabVideos", url: currentUrl }).catch(() => {});
      }

      let ytTitle = document.title ? document.title.replace(/\s*-\s*YouTube\s*$/i, "").trim() : "YouTube 동영상";
      const ytVideo = document.querySelector("video.html5-main-video") || document.querySelector("video");
      let dur = (ytVideo && ytVideo.duration && !isNaN(ytVideo.duration) && isFinite(ytVideo.duration)) ? ytVideo.duration : 0;
      let res = (ytVideo && ytVideo.videoWidth && ytVideo.videoHeight) ? `${ytVideo.videoWidth}x${ytVideo.videoHeight}` : "";

      // Re-register only the current active video
      detectedStreams = [{
        url: currentUrl,
        title: ytTitle,
        type: "YouTube 최고 화질 (1080p/4K)",
        quality: "YouTube",
        duration: dur,
        durationStr: formatDuration(dur),
        resolution: res,
        size: "최고 화질"
      }];

      updateAllButtonsUI();
      scanPageTargets();
      updatePositions();

      // YouTube titles & video dimensions often update 200~500ms after SPA navigation
      setTimeout(() => {
        if (location.href === rawUrl) {
          if (document.title) {
            let updatedTitle = document.title.replace(/\s*-\s*YouTube\s*$/i, "").trim();
            if (updatedTitle && detectedStreams.length > 0 && detectedStreams[0].url === currentUrl) {
              detectedStreams[0].title = updatedTitle;
            }
          }
          const v = document.querySelector("video.html5-main-video") || document.querySelector("video");
          if (v && detectedStreams.length > 0 && detectedStreams[0].url === currentUrl) {
            if (v.duration && !detectedStreams[0].duration) {
              detectedStreams[0].duration = v.duration;
              detectedStreams[0].durationStr = formatDuration(v.duration);
            }
            if (v.videoWidth && !detectedStreams[0].resolution) {
              detectedStreams[0].resolution = `${v.videoWidth}x${v.videoHeight}`;
            }
          }
        }
      }, 500);
    }

    checkYouTubeVideo();
    window.addEventListener("yt-navigate-finish", checkYouTubeVideo);
    window.addEventListener("yt-page-data-updated", checkYouTubeVideo);
    window.addEventListener("popstate", checkYouTubeVideo);

    // Reliable fallback poll every 500ms in case YouTube SPA events are missed
    setInterval(() => {
      if (location.href !== lastYouTubeUrl) {
        checkYouTubeVideo();
      }
    }, 500);
  }

  // Boot DOM scan
  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", scanPageTargets);
  } else {
    scanPageTargets();
  }

  const observer = new MutationObserver(() => {
    scanPageTargets();
  });
  observer.observe(document.body || document.documentElement, {
    childList: true,
    subtree: true
  });
})();
