importScripts("url-utils.js");

const BRIDGE_URL = "http://127.0.0.1:18989";
const tabVideos = new Map(); // tabId -> Array of detected videos
const recentDownloads = new Map(); // url -> timestamp

// ---------------------------------------------------------------
// Filecrypt container sequential download
// The content script extracts the /Link/... URLs from a filecrypt.cc
// container page. We open one link at a time in a background tab; the
// filekeeper.net page counts down 5s and the content script clicks
// "Free download". The resulting browser download is intercepted by
// handleDownloadIntercept below, tagged with the container group, and
// forwarded to EasyDownload, which chains same-group tasks via
// dependsOnId so the whole container downloads one file at a time.
// NOTE: filecrypt.cc blocks non-browser clients (Cloudflare 403 even
// from the PC), so the container can only be read through the browser.
// ---------------------------------------------------------------
const filecryptState = {
  active: false,
  containerId: "",
  group: "",
  links: [],        // [{url, filename, size}]
  index: 0,
  tabId: null,
  timer: null,
  popups: []        // tab ids opened by the filecrypt tab (ad popups)
};

function filecryptGroupFor(containerId) {
  return "filecrypt:" + containerId;
}

function filecryptClearTimer() {
  if (filecryptState.timer) { clearTimeout(filecryptState.timer); filecryptState.timer = null; }
}

function filecryptClosePopups() {
  const popups = filecryptState.popups || [];
  filecryptState.popups = [];
  for (const pid of popups) {
    chrome.tabs.remove(pid).catch(() => {});
  }
}

function filecryptFinish(reason) {
  filecryptClearTimer();
  filecryptClosePopups();
  const tabId = filecryptState.tabId;
  console.log("[EasyDownload] Filecrypt done:", reason, "group:", filecryptState.group);
  filecryptState.active = false;
  filecryptState.containerId = "";
  filecryptState.group = "";
  filecryptState.links = [];
  filecryptState.index = 0;
  filecryptState.tabId = null;
  if (tabId) chrome.tabs.remove(tabId).catch(() => {});
}

async function filecryptOpenNext() {
  filecryptClearTimer();
  if (!filecryptState.active) return;
  if (!(await isAppRunning(true))) {
    filecryptFinish("desktop app not running");
    return;
  }
  if (filecryptState.index >= filecryptState.links.length) {
    filecryptFinish("all links resolved");
    return;
  }
  const link = filecryptState.links[filecryptState.index];
  try {
    // MUST open in the foreground (active: true). The filekeeper countdown
    // is driven by requestAnimationFrame, which never fires in a background
    // tab -- so the countdown never finishes, the "Free download" button is
    // never created, and the content script has nothing to click. A manual
    // click in a foreground tab works (POST -> redirect -> GET, intercepted
    // by handleDownloadIntercept), so the tab has to be visible for the
    // same flow to run automatically.
    const tab = await chrome.tabs.create({ url: link.url, active: true });
    filecryptState.tabId = tab.id;
    console.log("[EasyDownload] Filecrypt", (filecryptState.index + 1) + "/" + filecryptState.links.length, "opened:", link.url);
    // Safety net: if no download is intercepted within 90s (button missing,
    // page changed, ...), skip to the next link instead of stalling forever.
    filecryptState.timer = setTimeout(() => {
      console.warn("[EasyDownload] Filecrypt timeout, skipping link:", link.url);
      filecryptAdvance();
    }, 90000);
  } catch (e) {
    console.error("[EasyDownload] Filecrypt tab open failed:", e);
    filecryptAdvance();
  }
}

function filecryptAdvance() {
  if (!filecryptState.active) return;
  filecryptClearTimer();
  filecryptClosePopups();
  const tabId = filecryptState.tabId;
  filecryptState.tabId = null;
  filecryptState.index++;
  if (tabId) chrome.tabs.remove(tabId).catch(() => {});
  filecryptOpenNext();
}

async function filecryptStart(containerId, links) {
  if (!links || links.length === 0) return false;
  if (!(await isAppRunning(true))) {
    console.log("[EasyDownload] Desktop app not running, ignoring filecrypt container.");
    return false;
  }
  if (filecryptState.active) {
    console.warn("[EasyDownload] Filecrypt already running, ignoring new container:", containerId);
    return false;
  }
  filecryptState.active = true;
  filecryptState.containerId = containerId;
  filecryptState.group = filecryptGroupFor(containerId);
  filecryptState.links = links;
  filecryptState.index = 0;
  filecryptState.tabId = null;
  filecryptState.popups = [];
  console.log("[EasyDownload] Filecrypt container:", containerId, "links:", links.length);
  filecryptOpenNext();
  return true;
}

function formatBytes(bytes) {
  if (!bytes || bytes <= 0) return "";
  const KB = 1024;
  const MB = KB * 1024;
  const GB = MB * 1024;
  if (bytes >= GB) return (bytes / GB).toFixed(1) + " GB";
  if (bytes >= MB) return (bytes / MB).toFixed(1) + " MB";
  if (bytes >= KB) return (bytes / KB).toFixed(1) + " KB";
  return bytes + " B";
}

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

function cleanPageTitle(rawTitle, maxLen = 50) {
  if (!rawTitle || typeof rawTitle !== "string") return "";
  let title = rawTitle.trim();
  // Strip trailing extension if any (.html, .m3u8, .mp4, .ts)
  title = title.replace(/\.(html?|m3u8|mp4|ts|mkv|webm)$/i, "");
  // Strip site branding suffixes only at the end (e.g. " - SupJav", " | YouTube", " — 123AV", " | PikPak Cloud")
  title = title.replace(/\s*[-|_|–—|\|]\s*(SupJav|JavDB|MissAV|123AV|YouTube|FC2|Dailymotion|Vimeo|Twitch|Bilibili|XVIDEOS|Pornhub|SpankBang|AV01\.tv|AV01\.media|AV01|PikPak(?:\s+Cloud)?)\s*$/i, "");
  title = title.replace(/^(AV01\.tv|AV01\.media|AV01|123AV)\s*[-|_|–—|\|]\s*/i, "");
  // Replace illegal filename characters
  title = title.replace(/[\\/:*?"<>|]/g, "_");
  // Collapse whitespace
  title = title.replace(/\s+/g, " ").trim();
  // Limit title length to maxLen (default 50)
  if (title.length > maxLen) {
    title = title.substring(0, maxLen).trim();
  }
  return title;
}

function isGenericStreamTitle(title) {
  if (!title || typeof title !== "string") return true;
  let t = title.trim().toLowerCase();
  t = t.replace(/\[[^\]]*\]/g, "").trim();
  t = t.replace(/\.(m3u8|mp4|ts)$/i, "").trim();
  if (!t) return true;
  const genericList = [
    "웹 비디오", "웹 동영상", "동영상 스트림", "video", "video_stream",
    "video_download", "stream", "player", "embed", "index", "master",
    "playlist", "chunklist", "download_file", "동영상", "download",
    "recently saved", "pikpak cloud", "pikpak", "최근 저장", "내 파일", "my files",
    "高品質な無料av動画のストリーミング"
  ];
  if (genericList.includes(t)) return true;
  if (/^(index|master|playlist|chunklist|stream|seg|segment)[-_0-9a-z]*/i.test(t) ||
      /^(recently saved|shared by\b|pikpak)/i.test(t)) {
    return true;
  }
  return false;
}

function extractSlugFromUrl(urlStr) {
  if (!urlStr) return "";
  try {
    const u = new URL(urlStr);
    let host = u.hostname.replace(/^www\./, "");
    let siteName = host.split(".")[0];
    let pathname = u.pathname.replace(/\/$/, "");
    let lastSegment = pathname.split("/").pop() || "";
    lastSegment = lastSegment.replace(/\.(html?|php|jsp|asp|aspx)$/i, "");
    if (lastSegment && !/^(index|watch|video|play)$/i.test(lastSegment)) {
      return `${siteName}_${lastSegment}`.replace(/[\\/:*?"<>|]/g, "_");
    }
    return siteName ? `${siteName}_video` : "";
  } catch (e) {
    return "";
  }
}

async function getBestTitleForTab(tabId, fallbackTitle, streamUrl, preferFallback = false) {
  let title = "";
  let tabUrl = "";
  if (tabId && tabId > 0) {
    try {
      const tab = await chrome.tabs.get(tabId);
      if (tab) {
        if (tab.title) title = cleanPageTitle(tab.title);
        if (tab.url) tabUrl = tab.url;
      }
    } catch (e) {}
  }
  if (preferFallback && fallbackTitle && !isGenericStreamTitle(fallbackTitle)) {
    return cleanPageTitle(fallbackTitle);
  }
  if (!title || isGenericStreamTitle(title)) {
    if (fallbackTitle && !isGenericStreamTitle(fallbackTitle)) {
      title = cleanPageTitle(fallbackTitle);
    }
  }
  if (!title || isGenericStreamTitle(title)) {
    const slug = extractSlugFromUrl(tabUrl);
    if (slug) title = slug;
  }
  if (!title && streamUrl) {
    const slug = extractSlugFromUrl(streamUrl);
    if (slug && !isGenericStreamTitle(slug)) title = slug;
  }
  if (!title) {
    title = "웹_동영상";
  }
  return title;
}

// Extract cookies for YouTube and Google domains in standard Netscape format for yt-dlp
async function getYouTubeNetscapeCookies() {
  try {
    const domains = [".youtube.com", "youtube.com", ".google.com", "google.com"];
    const allCookiePromises = domains.map(d => chrome.cookies.getAll({ domain: d }).catch(() => []));
    const results = await Promise.all(allCookiePromises);

    const cookieMap = new Map();
    results.flat().forEach(c => {
      if (!c || !c.name) return;
      const key = `${c.domain}|${c.path}|${c.name}`;
      if (!cookieMap.has(key)) {
        cookieMap.set(key, c);
      }
    });

    if (cookieMap.size === 0) return "";

    const lines = [
      "# Netscape HTTP Cookie File",
      "# https://curl.se/docs/http-cookies.html",
      "# This file is generated by EasyDownload Chrome Extension",
      ""
    ];

    const nowSec = Math.floor(Date.now() / 1000);
    const oneYearLater = nowSec + 86400 * 365;

    for (const c of cookieMap.values()) {
      let domain = c.domain || "";
      let includeSub = domain.startsWith(".") ? "TRUE" : "FALSE";
      let path = c.path || "/";
      let secure = c.secure ? "TRUE" : "FALSE";
      let expiry = (c.expirationDate && !c.session && c.expirationDate > nowSec)
        ? Math.round(c.expirationDate)
        : oneYearLater;
      let name = c.name;
      let val = c.value || "";

      lines.push(`${domain}\t${includeSub}\t${path}\t${secure}\t${expiry}\t${name}\t${val}`);
    }

    return lines.join("\n");
  } catch (err) {
    console.warn("[EasyDownload] Failed to get YouTube Netscape cookies:", err);
    return "";
  }
}

// Initialize settings
chrome.runtime.onInstalled.addListener(() => {
  chrome.storage.local.set({
    interceptDownloads: true,
    videoSnifferEnabled: true
  });

  // Create context menu (remove first: onInstalled also fires on update,
  // and creating an existing id logs "duplicate id" in the error list)
  chrome.contextMenus.removeAll(() => {
    void chrome.runtime.lastError;
    chrome.contextMenus.create({
      id: "easydownload-link",
      title: "EasyDownload로 다운로드",
      contexts: ["link", "video", "audio"]
    }, () => { void chrome.runtime.lastError; });
  });
});

// Check if desktop app is running. Cached briefly so high-frequency
// callers (webRequest sniffer, bridge logs) do not ping per event;
// pass force=true at decision points that must not act on stale state
// (download intercept, context menu, explicit download requests).
// When the app is off the extension must stay completely out of the
// way: no cancelling, no forwarding, no UI -- the browser downloads
// on its own exactly as if the extension were not installed.
let appRunningCache = { value: null, at: 0 };
let appRunningPromise = null;
async function isAppRunning(force) {
  const now = Date.now();
  if (!force && appRunningCache.value !== null && now - appRunningCache.at < 3000) {
    return appRunningCache.value;
  }
  if (appRunningPromise) return appRunningPromise;
  appRunningPromise = (async () => {
    let value = false;
    try {
      const res = await fetch(`${BRIDGE_URL}/ping`, { method: "GET", signal: AbortSignal.timeout(1000) });
      value = res.ok;
    } catch (e) {
      value = false;
    }
    appRunningCache = { value, at: Date.now() };
    return value;
  })();
  try {
    return await appRunningPromise;
  } finally {
    appRunningPromise = null;
  }
}

// Intercept Chrome Downloads accurately using onDeterminingFilename
async function handleDownloadIntercept(item) {
  const settings = await chrome.storage.local.get(["interceptDownloads"]);
  if (settings.interceptDownloads === false) return;

  // Ignore downloads initiated by extensions or internal
  if (item.byExtensionId) return;

  // Only handle http / https
  const targetUrl = cleanYouTubeUrl(EasyDownloadUrl.normalizeDownloadUrl(item.finalUrl || item.url, item.referrer || ""));
  if (!targetUrl || (!targetUrl.startsWith("http://") && !targetUrl.startsWith("https://"))) {
    return;
  }

  // 1. Bypass non-GET requests (e.g. POST form submissions, 2FA recovery codes, dynamic report exports)
  // WinHttp GET requests cannot replay browser POST form bodies or CSRF authenticity tokens!
  if (item.method && item.method.toUpperCase() !== "GET") {
    console.log("[EasyDownload] Bypassing non-GET download:", item.method, targetUrl);
    return;
  }

  // 2. Bypass sensitive account/session-bound internal endpoints that require browser context (e.g. GitHub 2FA recovery codes)
  const lowerUrl = targetUrl.toLowerCase();
  if (lowerUrl.includes("/two_factor_authentication/") ||
      lowerUrl.includes("/recovery_download") ||
      lowerUrl.includes("/password_reset") ||
      lowerUrl.includes("/sessions") ||
      lowerUrl.includes("/login")) {
    console.log("[EasyDownload] Bypassing sensitive browser-only endpoint:", targetUrl);
    return;
  }

  // Deduplicate: ignore if same url intercepted within 5s
  const now = Date.now();
  if (recentDownloads.has(targetUrl) && (now - recentDownloads.get(targetUrl) < 5000)) {
    return;
  }

  // Desktop app off: do not touch the download at all. Chrome keeps
  // downloading exactly as if the extension were not installed.
  const running = await isAppRunning(true);
  if (!running) {
    console.log("[EasyDownload] Desktop app not running, ignoring download.");
    return;
  }
  recentDownloads.set(targetUrl, now);
  if (recentDownloads.size > 100) {
    for (const [k, v] of recentDownloads) {
      if (now - v > 30000) recentDownloads.delete(k);
    }
  }

  // Cancel Chrome's slow single-thread download
  try {
    await chrome.downloads.cancel(item.id);
    await chrome.downloads.erase({ id: item.id });
  } catch (e) {
    console.warn("[EasyDownload] Cancel error:", e);
  }

  // Extract all matching cookies (target URL, parent root domain, referrer URL)
  let cookiesStr = "";
  try {
    const isYouTube = targetUrl.includes("youtube.com") || targetUrl.includes("youtu.be");
    if (isYouTube) {
      cookiesStr = await getYouTubeNetscapeCookies();
    } else {
      const urlObj = new URL(targetUrl);
      const hostParts = urlObj.hostname.split(".");
      let baseDomain = hostParts.length >= 2 ? hostParts.slice(-2).join(".") : urlObj.hostname;

      const cookiePromises = [
        chrome.cookies.getAll({ url: targetUrl }).catch(() => []),
        chrome.cookies.getAll({ domain: baseDomain }).catch(() => [])
      ];
      if (item.referrer) {
        cookiePromises.push(chrome.cookies.getAll({ url: item.referrer }).catch(() => []));
      }

      const cookieLists = await Promise.all(cookiePromises);
      const cookieMap = new Map();
      cookieLists.flat().forEach(c => {
        if (c && c.name) cookieMap.set(c.name, c.value);
      });
      cookiesStr = Array.from(cookieMap.entries()).map(([k, v]) => `${k}=${v}`).join("; ");
    }
  } catch (e) {
    console.warn("[EasyDownload] Cookie extraction warning:", e);
  }

  // Ensure Referer is present and capture the current webpage URL for revisiting later
  let referer = item.referrer || "";
  let pageUrl = "";
  try {
    const [activeTab] = await chrome.tabs.query({ active: true, lastFocusedWindow: true });
    if (activeTab && activeTab.url && /^https?:\/\//i.test(activeTab.url)) {
      // If the active tab itself sits on the download URL (e.g. a fallback
      // page served for the file path), it is not the originating page;
      // keeping it as pageUrl makes relative links accumulate segments.
      let tabIsDownloadUrl = false;
      try {
        tabIsDownloadUrl = new URL(activeTab.url).pathname === new URL(targetUrl).pathname;
      } catch (e) {}
      if (!tabIsDownloadUrl) {
        pageUrl = cleanYouTubeUrl(activeTab.url);
      }
    }
  } catch (e) {}
  if (!pageUrl && item.referrer && /^https?:\/\//i.test(item.referrer)) {
    pageUrl = item.referrer;
  }
  if (!referer) {
    try {
      const u = new URL(targetUrl);
      referer = `${u.protocol}//${u.hostname}/`;
    } catch (e) {}
  }

  let resolvedFilename = item.filename ? item.filename.split(/[\\/]/).pop() : "";

  // Detect M3U8 video stream and resolve proper filename and extension (.mp4)
  const isM3u8 = targetUrl.toLowerCase().includes(".m3u8") ||
                 (resolvedFilename && resolvedFilename.toLowerCase().endsWith(".m3u8"));

  if (isM3u8) {
    let topTitle = "";
    try {
      const [activeTab] = await chrome.tabs.query({ active: true, currentWindow: true });
      if (activeTab && activeTab.title) {
        topTitle = cleanPageTitle(activeTab.title, 50);
      }
    } catch (e) {}

    if ((!resolvedFilename || isGenericStreamTitle(resolvedFilename)) && topTitle) {
      resolvedFilename = topTitle;
    }

    if (resolvedFilename.toLowerCase().endsWith(".m3u8")) {
      resolvedFilename = resolvedFilename.substring(0, resolvedFilename.length - 5);
    }
    if (!resolvedFilename.toLowerCase().endsWith(".mp4") && !resolvedFilename.toLowerCase().endsWith(".ts")) {
      resolvedFilename += ".mp4";
    }
  }

  // Filecrypt sequential group: if a filecrypt resolution is in progress and
  // this download came from filekeeper.net, tag it so EasyDownload chains it
  // after the previous file of the same container.
  const isFilecryptDownload = filecryptState.active &&
    ((item.referrer && item.referrer.includes("filekeeper.net")) ||
     targetUrl.includes("filekeeper.net"));

  // Forward to EasyDownload desktop core
  try {
    const origUrl = EasyDownloadUrl.normalizeDownloadUrl(item.url || item.referrer || targetUrl, item.referrer || "");
    const payload = {
      url: targetUrl,
      originalUrl: origUrl,
      pageUrl: pageUrl || origUrl,
      filename: resolvedFilename,
      referer: referer,
      cookies: cookiesStr,
      userAgent: navigator.userAgent,
      isVideo: isM3u8
    };
    if (isFilecryptDownload) {
      payload.group = filecryptState.group;
    }

    const fwdRes = await fetch(`${BRIDGE_URL}/download`, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(payload)
    });
    if (!fwdRes.ok) throw new Error("bridge HTTP " + fwdRes.status);
    console.log("[EasyDownload] Download forwarded successfully:", payload.url, "Filename:", payload.filename);
    if (isFilecryptDownload) {
      // Resolved one filecrypt link: close its tab and open the next link.
      filecryptAdvance();
    }
  } catch (err) {
    // The app vanished between the ping and the forward, after Chrome's
    // download was already cancelled. Hand the file back to Chrome so
    // the browser finishes it instead of losing the download. The
    // refreshed dedup stamp keeps this restart from being re-intercepted.
    console.error("[EasyDownload] Forward failed, returning download to Chrome:", err);
    recentDownloads.set(targetUrl, Date.now());
    try {
      await chrome.downloads.download({ url: targetUrl });
    } catch (e) {
      console.warn("[EasyDownload] Chrome fallback download failed:", e);
    }
  }
}

// Safety net for ad popups: if the filekeeper/filecrypt tab opens a new tab
// (an ad popup that slipped past the content-script window.open block),
// remember it so it can be closed when the file is forwarded.
chrome.tabs.onCreated.addListener((tab) => {
  if (!filecryptState.active) return;
  if (tab.openerTabId && tab.openerTabId === filecryptState.tabId) {
    // Ad popup spawned by the filekeeper/filecrypt tab. Close it right away
    // (1s grace so a download triggered from it can be intercepted first).
    // The real download runs in the filekeeper tab, never in the popup.
    const pid = tab.id;
    filecryptState.popups.push(pid);
    console.log("[EasyDownload] Filecrypt popup tab, closing:", pid);
    setTimeout(() => {
      chrome.tabs.remove(pid).catch(() => {});
      filecryptState.popups = filecryptState.popups.filter(id => id !== pid);
    }, 1000);
  }
});

chrome.downloads.onDeterminingFilename.addListener((item, suggest) => {
  // 1. Immediately invoke suggest synchronously so Chrome's 60-second wait is ELIMINATED!
  if (typeof suggest === "function") {
    try {
      if (item.filename) {
        suggest({ filename: item.filename, conflictAction: "uniquify" });
      } else {
        suggest();
      }
    } catch (e) {
      console.warn("[EasyDownload] suggest error:", e);
    }
  }

  // 2. Intercept and forward download immediately to desktop core
  handleDownloadIntercept(item);
});

// Parse M3U8 / Disguised Master Playlist into multiple quality choices (1080p, 720p, etc.)
async function parseM3u8Variants(url, baseTitle, tabId, refererUrl) {
  try {
    const headers = {};
    if (refererUrl) {
      headers["Referer"] = refererUrl;
    }
    if (url.includes("f4s")) {
      headers["Origin"] = "https://f4scdn.com";
      if (!headers["Referer"]) headers["Referer"] = "https://f4scdn.com/";
    }
    if (url.includes("iw01.xyz") || (refererUrl && refererUrl.includes("av01."))) {
      headers["Origin"] = "https://www.av01.media";
      if (!headers["Referer"]) headers["Referer"] = "https://www.av01.media/";
    }
    // javideo.net: manifest fetch needs cookies (cf_clearance) to pass Cloudflare
    const fetchOpts = { headers };
    if (url.includes("play.javideo.net/v/")) fetchOpts.credentials = "include";
    const res = await fetch(url, fetchOpts);
    if (!res.ok) return;
    const text = await res.text();
    if (!text.includes("#EXT-X-STREAM-INF")) {
      // If direct single-variant media playlist with media segments (#EXTINF)
      if (text.includes("#EXTINF:")) {
        let cleanBase = cleanPageTitle(baseTitle, 50) || "동영상_스트림";
        let totalDuration = 0;
        const vLines = text.split("\n");
        for (const vl of vLines) {
          if (vl.startsWith("#EXTINF:")) {
            const dur = parseFloat(vl.substring(8));
            if (!isNaN(dur)) totalDuration += dur;
          }
        }
        let estSize = "";
        let durationStr = "";
        if (totalDuration > 0) {
          durationStr = formatDuration(totalDuration);
          estSize = "~" + formatBytes(Math.round((2500000 * totalDuration) / 8));
        }
        const singleVariant = {
          url: url,
          referer: refererUrl,
          type: "HLS Stream",
          title: cleanBase,
          quality: "HLS 고화질",
          resolution: "HD",
          duration: totalDuration,
          durationStr: durationStr,
          bandwidth: 2500000,
          bitrate: "2.5 Mbps",
          size: estSize,
          detectedAt: new Date().toLocaleTimeString()
        };
        if (!tabVideos.has(tabId)) tabVideos.set(tabId, []);
        const list = tabVideos.get(tabId);
        if (!list.some(existing => existing.url === url)) {
          list.push(singleVariant);
          chrome.tabs.sendMessage(tabId, {
            action: "streamDetected",
            stream: singleVariant,
            count: list.length
          }).catch(() => {});
          chrome.action.setBadgeText({ text: String(list.length), tabId: tabId });
          chrome.action.setBadgeBackgroundColor({ color: "#0284C7", tabId: tabId });
        }
        return;
      }

      // If sub-variant like index-f3-v1-a1.m3u8 or index90-sv3-v1-a1.m3u8, probe parent master (master.m3u8 or index.m3u8)
      if ((url.includes("-f") || url.includes("-sv")) && !url.includes("master.m3u8")) {
        const baseSlash = url.lastIndexOf("/");
        if (baseSlash !== -1) {
          const prefix = url.substring(0, baseSlash + 1);
          const qIdx = url.indexOf("?");
          const query = qIdx !== -1 ? url.substring(qIdx) : "";
          return parseM3u8Variants(prefix + "master.m3u8" + query, baseTitle, tabId, refererUrl);
        }
      }
      return;
    }

    const lines = text.split("\n");
    const variants = [];
    let firstVariantUrl = "";

    for (let i = 0; i < lines.length; ++i) {
      const line = lines[i].trim();
      if (line.startsWith("#EXT-X-STREAM-INF:")) {
        let resMatch = line.match(/RESOLUTION=(\d+x\d+)/i);
        let bwMatch = line.match(/BANDWIDTH=(\d+)/i);
        let resolution = resMatch ? resMatch[1] : "";
        let bandwidth = bwMatch ? parseInt(bwMatch[1]) : 0;

        let height = "";
        if (resolution) {
          const parts = resolution.split("x");
          height = parts[1] + "p";
        }

        let variantUrl = "";
        for (let j = i + 1; j < lines.length; ++j) {
          const next = lines[j].trim();
          if (next && !next.startsWith("#")) {
            variantUrl = new URL(next, url).href;
            break;
          }
        }

        if (variantUrl) {
          // If parent playlist had auth query params (e.g. access_token), propagate them to variantUrl
          try {
            const parentObj = new URL(url);
            if (parentObj.search) {
              const childObj = new URL(variantUrl);
              parentObj.searchParams.forEach((val, key) => {
                if (!childObj.searchParams.has(key)) {
                  childObj.searchParams.set(key, val);
                }
              });
              variantUrl = childObj.href;
            }
          } catch (e) {}

          if (!firstVariantUrl) firstVariantUrl = variantUrl;
          let compactQuality = height ? height : (bandwidth ? `${Math.round(bandwidth / 1000)}k` : "HLS");
          let label = height ? `${height} (${resolution})` : (bandwidth ? `${Math.round(bandwidth / 1000)} kbps` : "스트림");
          let bitrateStr = (bandwidth >= 1000000) ? (bandwidth / 1000000).toFixed(1) + " Mbps" : Math.round(bandwidth / 1000) + " kbps";
          let cleanBase = cleanPageTitle(baseTitle, 50) || "동영상_스트림";
          variants.push({
            url: variantUrl,
            referer: refererUrl,
            type: `HLS ${label}`,
            title: `${cleanBase} [${compactQuality}]`,
            quality: compactQuality,
            resolution: resolution || height,
            bandwidth: bandwidth,
            bitrate: bitrateStr,
            size: "",
            detectedAt: new Date().toLocaleTimeString()
          });
        }
      }
    }

    // Attempt to calculate total duration from first variant to compute estimated file size
    let totalDuration = 0;
    if (firstVariantUrl) {
      try {
        const vRes = await fetch(firstVariantUrl, { headers });
        if (vRes.ok) {
          const vText = await vRes.text();
          const vLines = vText.split("\n");
          for (const vl of vLines) {
            if (vl.startsWith("#EXTINF:")) {
              const dur = parseFloat(vl.substring(8));
              if (!isNaN(dur)) totalDuration += dur;
            }
          }
        }
      } catch (e) {}
    }

    // Estimate file sizes and attach duration
    variants.forEach(v => {
      if (totalDuration > 0) {
        v.duration = totalDuration;
        v.durationStr = formatDuration(totalDuration);
      }
      if (v.bandwidth > 0 && totalDuration > 0) {
        const estBytes = Math.round((v.bandwidth * totalDuration) / 8);
        v.size = "~" + formatBytes(estBytes);
      } else if (v.bandwidth > 0) {
        v.size = v.bitrate;
      }
    });

    if (variants.length > 0) {
      if (!tabVideos.has(tabId)) tabVideos.set(tabId, []);
      const list = tabVideos.get(tabId);
      for (const v of variants) {
        const existingIdx = list.findIndex(existing => existing.url === v.url);
        if (existingIdx === -1) {
          list.push(v);
          chrome.tabs.sendMessage(tabId, {
            action: "streamDetected",
            stream: v,
            count: list.length
          }).catch(() => {});
        } else if (!list[existingIdx].resolution && v.resolution) {
          list[existingIdx] = { ...list[existingIdx], ...v };
          chrome.tabs.sendMessage(tabId, {
            action: "streamDetected",
            stream: list[existingIdx],
            count: list.length
          }).catch(() => {});
        }
      }
      chrome.action.setBadgeText({ text: String(list.length), tabId: tabId });
      chrome.action.setBadgeBackgroundColor({ color: "#0284C7", tabId: tabId });
    }
  } catch (e) {
    console.debug("[EasyDownload] M3U8 parse failed:", e);
  }
}

// Track actual Referer header sent for requests (crucial for cross-origin embed iframes
// such as 123av -> sadie-shop.site -> freebold*.site where CDN 403s top-level tab URL)
const requestReferers = new Map(); // requestId -> referer
try {
  chrome.webRequest.onSendHeaders.addListener(
    (details) => {
      if (details.tabId < 0 || !details.requestHeaders) return;
      for (const h of details.requestHeaders) {
        if (h.name.toLowerCase() === "referer" && h.value) {
          requestReferers.set(details.requestId, h.value);
          if (requestReferers.size > 500) {
            const firstKey = requestReferers.keys().next().value;
            requestReferers.delete(firstKey);
          }
          break;
        }
      }
    },
    { urls: ["<all_urls>"] },
    ["requestHeaders", "extraHeaders"]
  );
} catch (e) {
  console.warn("[EasyDownload] onSendHeaders extraHeaders unavailable:", e);
}

// Unwrap & classify PikPak direct / transcoded stream URLs
function extractPikPakStreamInfo(rawUrl) {
  if (!rawUrl || typeof rawUrl !== "string") return null;
  try {
    let target = rawUrl;
    const parsed = new URL(rawUrl);
    if (parsed.hostname.includes("mypikpak.com") && parsed.pathname.includes("/ts_downloader")) {
      const inner = parsed.searchParams.get("url");
      if (inner && /^https?:\/\//i.test(inner)) {
        target = inner;
      }
    }
    const targetUrl = new URL(target);
    if (/^dl-[^.]+\.mypikpak\.com$/i.test(targetUrl.hostname) && targetUrl.pathname.startsWith("/download")) {
      const category = (targetUrl.searchParams.get("category") || "").toLowerCase();
      const fileId = targetUrl.searchParams.get("fileid") || "";
      const fBytes = parseInt(targetUrl.searchParams.get("f") || "0", 10);
      const isOriginal = category === "original";
      return {
        resolvedUrl: target,
        dedupKey: fileId ? `pikpak:${fileId}:${category || "default"}` : "",
        quality: isOriginal ? "원본 MP4" : "고화질 MP4",
        size: fBytes > 0 ? formatBytes(fBytes) : ""
      };
    }
  } catch (e) {}
  return null;
}

// Video Stream Sniffer via WebRequest
chrome.webRequest.onResponseStarted.addListener(
  async (details) => {
    if (details.tabId < 0) return;

    const settings = await chrome.storage.local.get(["videoSnifferEnabled"]);
    if (settings.videoSnifferEnabled === false) return;
    if (!(await isAppRunning())) return;

    const url = details.url.toLowerCase();

    // 1. Completely ignore YouTube / GoogleVideo streaming chunks (handled by dedicated YouTube tab detector)
    if (url.includes("googlevideo.com") || url.includes("youtube.com") || url.includes("youtu.be") || url.includes("videoplayback")) {
      return;
    }

    // 1b. Ignore related-video preview clips (missav: d.surrit.com/<id>/preview.mp4
    // for every related card) - they flooded the menu with 30+ entries that
    // are not the playing video.
    if (/\/preview\.(mp4|webm|m4v)(\?|#|$)/.test(url)) {
      return;
    }

    // 2. Ignore fragment chunks (.m4s, .ts, or byte-range requests) to prevent endless counter increase
    if (url.includes(".m4s") || url.includes(".ts") || url.includes("range=") || url.includes("sq=")) {
      return;
    }

    // 3. Intercept player APIs that supply the real stream (e.g. f4stream / f4scdn / sextb)
    if (url.includes("/api/play/") || url.includes("/player/api/")) {
      (async () => {
        try {
          let tabReferer = "";
          try {
            const tab = await chrome.tabs.get(details.tabId);
            if (tab && tab.url) tabReferer = tab.url;
          } catch (e) {}

          const headers = { "Accept": "application/json" };
          if (tabReferer) headers["Referer"] = tabReferer;
          if (details.url.includes("f4s")) {
            headers["Origin"] = "https://f4scdn.com";
            headers["Referer"] = details.url;
          }

          const resp = await fetch(details.url, { headers });
          if (resp.ok) {
            const data = await resp.json();
            const streamUrl = data.src || data.url;
            if (streamUrl && typeof streamUrl === "string") {
              let fullStreamUrl = streamUrl.startsWith("http") ? streamUrl : new URL(streamUrl, details.url).href;
              let title = await getBestTitleForTab(details.tabId, "", fullStreamUrl);
              parseM3u8Variants(fullStreamUrl, title, details.tabId, details.url);
            }
          }
        } catch (e) {}
      })();
      return;
    }

    let isVideo = false;
    let isAudio = false;
    let type = "video";
    let detectedAudioFormat = "mp3";
    let targetStreamUrl = details.url;
    let pikPakInfo = extractPikPakStreamInfo(details.url);
    let clen = 0;
    let rangeTotalLen = 0;

    if (details.responseHeaders) {
      for (const h of details.responseHeaders) {
        const hname = h.name.toLowerCase();
        if (hname === "content-length") {
          clen = parseInt(h.value, 10) || 0;
        } else if (hname === "content-range") {
          const m = String(h.value || "").match(/\/(\d+)\s*$/);
          if (m) rangeTotalLen = parseInt(m[1], 10) || 0;
        }
      }
    }
    const effectiveLen = Math.max(clen, rangeTotalLen);

    const isPlaylist = url.includes(".m3u8") ||
                       url.includes("/playlist.txt") ||
                       url.includes("/index.txt") ||
                       url.includes("/master.txt") ||
                       (url.includes(".txt") && (url.includes("/hls/") || url.includes("/stream/"))) ||
                       // javideo.net: HLS manifest at extension-less /v/{token} (play.javideo.net)
                       url.includes("play.javideo.net/v/") ||
                       // javhd.today: manifest at embed_serverNN.php?pl=HASH
                       (url.includes("embed_server") && url.includes("pl="));

    if (pikPakInfo) {
      isVideo = true;
      type = "MP4 Video";
      targetStreamUrl = pikPakInfo.resolvedUrl;
    } else if (isPlaylist) {
      isVideo = true;
      type = "HLS Stream (M3U8)";
    } else if (url.includes(".mpd")) {
      isVideo = true;
      type = "DASH Stream (MPD)";
    } else if (url.includes(".mp4") || url.includes(".webm") || url.includes(".m4v") || url.includes(".flv")) {
      isVideo = true;
      type = url.includes(".mp4") ? "MP4 Video" : (url.includes(".webm") ? "WebM Video" : "FLV Video");
    } else if (url.includes(".mp3") || url.includes(".m4a") || url.includes(".aac") ||
               url.includes(".flac") || url.includes(".wav") || url.includes(".ogg") || url.includes(".opus")) {
      isAudio = true;
      const m = url.match(/\.(mp3|m4a|aac|flac|wav|ogg|opus)(\?|$)/i);
      detectedAudioFormat = m ? m[1].toLowerCase() : "mp3";
      type = `${detectedAudioFormat.toUpperCase()} Audio`;
    } else if (details.responseHeaders) {
      let ctype = "";
      for (const h of details.responseHeaders) {
        if (h.name.toLowerCase() === "content-type") {
          ctype = h.value.toLowerCase();
          break;
        }
      }

      if (ctype.includes("application/vnd.apple.mpegurl") || ctype.includes("application/x-mpegurl")) {
        isVideo = true;
        type = "HLS Stream (M3U8)";
      } else if (ctype.startsWith("video/") && effectiveLen > 500 * 1024) {
        isVideo = true;
        type = ctype.replace("video/", "").split(";")[0].trim().toUpperCase() + " Video";
      } else if (ctype.startsWith("audio/")) {
        isAudio = true;
        let sub = ctype.replace("audio/", "").split(";")[0].trim().toLowerCase();
        if (sub.includes("mpeg") || sub.includes("mp3")) detectedAudioFormat = "mp3";
        else if (sub.includes("mp4") || sub.includes("m4a") || sub.includes("aac")) detectedAudioFormat = "m4a";
        else if (sub.includes("flac")) detectedAudioFormat = "flac";
        else if (sub.includes("wav")) detectedAudioFormat = "wav";
        else if (sub.includes("ogg") || sub.includes("opus")) detectedAudioFormat = "ogg";
        else detectedAudioFormat = "mp3";
        type = `${detectedAudioFormat.toUpperCase()} Audio`;
      } else if (effectiveLen > 5 * 1024 * 1024 && (ctype.includes("octet-stream") || ctype.includes("binary")) &&
                 (url.includes("video") || url.includes("stream") || url.includes("media") || url.includes("play"))) {
        isVideo = true;
        type = "Media Stream";
      }
    }

    if (isVideo || isAudio) {
      const capturedReqReferer = requestReferers.get(details.requestId) || "";
      requestReferers.delete(details.requestId);

      if (!tabVideos.has(details.tabId)) {
        tabVideos.set(details.tabId, []);
      }
      const list = tabVideos.get(details.tabId);
      const pikPakKey = pikPakInfo ? pikPakInfo.dedupKey : "";
      // Avoid duplicates (same URL or same PikPak fileId+category)
      if (!list.some(v => v.url === targetStreamUrl || (pikPakKey && v.dedupKey === pikPakKey))) {
        let title = isAudio ? "오디오 스트림" : "동영상 스트림";
        let tabUrl = "";
        try {
          const tab = await chrome.tabs.get(details.tabId);
          if (tab && tab.title) title = cleanPageTitle(tab.title);
          if (tab && tab.url) tabUrl = tab.url;
        } catch (e) {}

        // For cross-origin embed iframes (details.frameId !== 0), prefer actual request Referer
        // or details.initiator origin over top-level tab.url (e.g. 123av iframe referer).
        let streamReferer = capturedReqReferer;
        if (!streamReferer && details.frameId !== 0 && details.initiator && details.initiator !== "null") {
          streamReferer = details.initiator.endsWith("/") ? details.initiator : `${details.initiator}/`;
        }
        if (!streamReferer) {
          streamReferer = details.documentUrl || tabUrl;
        }

        if (!title || isGenericStreamTitle(title)) {
          const slug = extractSlugFromUrl(tabUrl || streamReferer);
          if (slug) title = slug;
        }
        if (!title) title = isAudio ? "오디오 스트림" : "동영상 스트림";

        let fileSizeStr = (pikPakInfo && pikPakInfo.size) ? pikPakInfo.size : "";
        if (!fileSizeStr && effectiveLen > 0) {
          fileSizeStr = formatBytes(effectiveLen);
        }

        const qualityLabel = pikPakInfo
          ? pikPakInfo.quality
          : (isAudio ? `🎵 ${detectedAudioFormat.toUpperCase()} 오디오` : type.replace(" Video", "").replace(" Stream", ""));

        const streamInfo = {
          url: targetStreamUrl,
          dedupKey: pikPakKey,
          referer: streamReferer,
          type: type,
          title: title,
          quality: qualityLabel,
          size: fileSizeStr,
          bitrate: "",
          isAudioOnly: isAudio,
          audioFormat: detectedAudioFormat,
          detectedAt: new Date().toLocaleTimeString()
        };
        list.push(streamInfo);

        // Update badge
        chrome.action.setBadgeText({ text: String(list.length), tabId: details.tabId });
        chrome.action.setBadgeBackgroundColor({ color: isAudio ? "#EC4899" : "#0284C7", tabId: details.tabId });

        // Notify tab content script to display floating download button
        chrome.tabs.sendMessage(details.tabId, {
          action: "streamDetected",
          stream: streamInfo,
          count: list.length
        }).catch(() => {});

        // If HLS playlist, automatically parse sub-qualities (1080p, 720p, etc.)
        if (isPlaylist) {
          parseM3u8Variants(targetStreamUrl, title, details.tabId, streamReferer);
        }
      }
    } else {
      requestReferers.delete(details.requestId);
    }
  },
  { urls: ["<all_urls>"] },
  ["responseHeaders"]
);

// Clear videos on tab navigation, SPA URL change, or removal
chrome.tabs.onUpdated.addListener((tabId, changeInfo) => {
  if (changeInfo.status === "loading" || changeInfo.url) {
    tabVideos.delete(tabId);
    chrome.action.setBadgeText({ text: "", tabId: tabId });
  }
});

chrome.tabs.onRemoved.addListener((tabId) => {
  tabVideos.delete(tabId);
  // If the user closed the filekeeper tab in the middle of a filecrypt
  // container run, STOP the whole run. Without this, the 90s safety timer
  // keeps firing filecryptAdvance() and opens the next /Link/ even though
  // the user already closed the window. (The extension's own tab closes
  // via filecryptAdvance/filecryptFinish clear filecryptState.tabId first,
  // so they do not trigger this.)
  if (filecryptState.active && tabId === filecryptState.tabId) {
    console.log("[EasyDownload] Filecrypt tab closed by user, stopping container run");
    filecryptFinish("user closed the filekeeper tab");
  }
});

// Context Menu Action
chrome.contextMenus.onClicked.addListener(async (info, tab) => {
  if (info.menuItemId === "easydownload-link") {
    const targetUrl = EasyDownloadUrl.normalizeDownloadUrl(info.srcUrl || info.linkUrl, tab ? tab.url : "");
    if (!targetUrl) return;

    if (!(await isAppRunning(true))) {
      // App off: stay out of the way, let Chrome download it directly.
      try { await chrome.downloads.download({ url: targetUrl }); } catch (e) {}
      return;
    }

    let cookiesStr = "";
    try {
      const isYouTube = targetUrl.includes("youtube.com") || targetUrl.includes("youtu.be");
      if (isYouTube) {
        cookiesStr = await getYouTubeNetscapeCookies();
      } else {
        const cookies = await chrome.cookies.getAll({ url: targetUrl });
        cookiesStr = cookies.map(c => `${c.name}=${c.value}`).join("; ");
      }
    } catch (e) {}

    try {
      const cmRes = await fetch(`${BRIDGE_URL}/download`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({
          url: targetUrl,
          originalUrl: targetUrl,
          pageUrl: (tab && tab.url) ? cleanYouTubeUrl(tab.url) : "",
          filename: "",
          referer: tab ? tab.url : "",
          cookies: cookiesStr,
          userAgent: navigator.userAgent,
          isVideo: info.mediaType === "video"
        })
      });
      if (!cmRes.ok) throw new Error("bridge HTTP " + cmRes.status);
    } catch (e) {
      console.error("[EasyDownload] Context menu download error, falling back to Chrome:", e);
      try { await chrome.downloads.download({ url: targetUrl }); } catch (e2) {}
    }
  }
});

// Messages from popup or content script
chrome.runtime.onMessage.addListener((msg, sender, sendResponse) => {
  const currentTabId = (sender && sender.tab && sender.tab.id) ? sender.tab.id : msg.tabId;
  if (msg.action === "resetTabVideos") {
    if (currentTabId) {
      tabVideos.set(currentTabId, []);
      chrome.action.setBadgeText({ text: "", tabId: currentTabId });
    }
    sendResponse({ status: "ok" });
    return true;
  }
  if (msg.action === "getVideos") {
    const list = tabVideos.get(currentTabId) || [];
    sendResponse({ videos: list });
    return true;
  } else if (msg.action === "videoDetected") {
    if (appRunningCache.value === false && Date.now() - appRunningCache.at < 3000) {
      sendResponse({ success: false, appOff: true });
      return true;
    }
    if (msg.stream && msg.stream.url) {
      if (!tabVideos.has(currentTabId)) tabVideos.set(currentTabId, []);
      const list = tabVideos.get(currentTabId);
      const dedupKey = msg.stream.dedupKey || "";
      const existing = list.find(s => s.url === msg.stream.url || (dedupKey && s.dedupKey === dedupKey));
      if (existing) {
        let changed = false;
        if (msg.stream.preferTitle && msg.stream.title && existing.title !== msg.stream.title) {
          existing.title = msg.stream.title;
          existing.preferTitle = true;
          changed = true;
        } else if (msg.stream.title && !existing.preferTitle && isGenericStreamTitle(existing.title) && !isGenericStreamTitle(msg.stream.title)) {
          existing.title = msg.stream.title;
          changed = true;
        }
        if (msg.stream.duration && !existing.duration) {
          existing.duration = msg.stream.duration;
          existing.durationStr = msg.stream.durationStr || formatDuration(msg.stream.duration);
          changed = true;
        }
        if (msg.stream.resolution && !existing.resolution) {
          existing.resolution = msg.stream.resolution;
          changed = true;
        }
        if (msg.stream.size && !existing.size) {
          existing.size = msg.stream.size;
          changed = true;
        }
        if (msg.stream.playlistContent && !existing.playlistContent) {
          existing.playlistContent = msg.stream.playlistContent;
          changed = true;
        }
        if (msg.stream.playlistBaseUrl && !existing.playlistBaseUrl) {
          existing.playlistBaseUrl = msg.stream.playlistBaseUrl;
          changed = true;
        }
        if (changed) {
          chrome.tabs.sendMessage(currentTabId, {
            action: "streamDetected",
            stream: existing,
            count: list.length
          }).catch(() => {});
        }
        sendResponse({ success: true });
        return true;
      }
      if (!list.some(s => s.url === msg.stream.url || (dedupKey && s.dedupKey === dedupKey))) {
        (async () => {
          let bestTitle = await getBestTitleForTab(currentTabId, msg.stream.title, msg.stream.url, !!msg.stream.preferTitle);
          msg.stream.title = bestTitle;
          if (!msg.stream.referer && sender) {
            if (sender.origin && sender.origin !== "null") {
              msg.stream.referer = `${sender.origin}/`;
            } else if (sender.url) {
              msg.stream.referer = sender.url;
            }
          }
          if (msg.stream.duration && !msg.stream.durationStr) {
            msg.stream.durationStr = formatDuration(msg.stream.duration);
          }

          list.push(msg.stream);
          chrome.action.setBadgeText({ text: String(list.length), tabId: currentTabId });
          chrome.action.setBadgeBackgroundColor({ color: "#0284C7", tabId: currentTabId });

          // Forward to top frame so in-page UI updates immediately
          chrome.tabs.sendMessage(currentTabId, {
            action: "streamDetected",
            stream: msg.stream,
            count: list.length
          }).catch(() => {});

          if (msg.stream.url.includes(".m3u8") || msg.stream.url.includes("play.javideo.net/v/")) {
            const frameReferer = msg.stream.referer || ((sender && sender.url) ? sender.url : "");
            parseM3u8Variants(msg.stream.url, bestTitle, currentTabId, frameReferer);
          }
        })();
      }
    }
    sendResponse({ success: true });
    return true;
  } else if (msg.action === "downloadVideo") {
    (async () => {
      if (!(await isAppRunning(true))) {
        sendResponse({ success: false, appOff: true });
        return;
      }
      let videoUrl = cleanYouTubeUrl(msg.videoUrl || "");
      let pageUrl = cleanYouTubeUrl(msg.pageUrl || (sender && sender.tab ? sender.tab.url : ""));

      let cookiesStr = "";
      const isYouTube = (videoUrl && (videoUrl.includes("youtube.com") || videoUrl.includes("youtu.be"))) ||
                        (pageUrl && (pageUrl.includes("youtube.com") || pageUrl.includes("youtu.be")));
      if (isYouTube) {
        cookiesStr = await getYouTubeNetscapeCookies();
      } else {
        try {
          const cookies = await chrome.cookies.getAll({ url: videoUrl });
          cookiesStr = cookies.map(c => `${c.name}=${c.value}`).join("; ");
        } catch (e) {}
      }

      let referer = msg.referer || "";
      if (!referer) {
        for (const list of tabVideos.values()) {
          const v = list.find(s => s.url === videoUrl && s.referer);
          if (v) { referer = v.referer; break; }
        }
      }
      if (!referer) referer = pageUrl;
      if (!referer) {
        try {
          const u = new URL(videoUrl);
          referer = `${u.protocol}//${u.hostname}/`;
        } catch (e) {}
      }

      // javideo.net: only a fetch from inside the embed page can read the
      // manifest (the edge 403s direct navigation, yt-dlp, curl, WinHTTP,
      // and even the background worker's cross-site fetch). The content
      // script fetches it in-page and stores it on the video object;
      // prefer that stored text. The background fetch below is only a
      // fallback for videos detected before this change.
      let playlistContent = "";
      let playlistBaseUrl = "";
      let videoTabId = currentTabId || 0;
      for (const [tid, list] of tabVideos.entries()) {
        const v = list.find(s => s.url === videoUrl);
        if (v) {
          videoTabId = tid;
          if (v.playlistContent) playlistContent = v.playlistContent;
          if (v.playlistBaseUrl) playlistBaseUrl = v.playlistBaseUrl;
          if (playlistContent) break;
        }
      }
      if (!playlistContent && videoUrl.includes("play.javideo.net/v/")) {
        try {
          const pr = await fetch(videoUrl, {
            credentials: "include",
            signal: AbortSignal.timeout(15000),
            headers: referer ? { Referer: referer } : {}
          });
          if (pr.ok) {
            const pt = await pr.text();
            if (pt.includes("#EXTM3U")) playlistContent = pt;
          }
        } catch (e) { /* fall through without content */ }
      }

      // 1. Prioritize title from UI card (msg.title)
      let title = (msg.title || "").trim();
      if (!title || isGenericStreamTitle(title)) {
        title = await getBestTitleForTab(currentTabId, title, videoUrl);
      }

      // 2. Separate quality suffix like [1080p] if present
      let qSuffix = "";
      const qMatch = title.match(/(\s*\[[^\]]+\])/);
      if (qMatch) {
        qSuffix = qMatch[1];
        title = title.replace(qMatch[1], "").trim();
      }

      // 3. Clean and enforce 50-character limit on base title
      title = cleanPageTitle(title, 50);
      if (!title) title = "웹_동영상";

      // 4. Reattach quality suffix and ensure proper extension
      title = `${title}${qSuffix}`;
      if (msg.isAudioOnly) {
        const ext = msg.audioFormat || "mp3";
        title = title.replace(/\.(html?|m3u8|mp4|ts|mkv|webm|mp3|m4a|aac|flac|wav|ogg|opus)$/i, "");
        if (!title.toLowerCase().endsWith(`.${ext}`)) {
          title += `.${ext}`;
        }
      } else {
        if (title.toLowerCase().endsWith(".m3u8")) {
          title = title.substring(0, title.length - 5);
        }
        if (!title.toLowerCase().endsWith(".mp4") && !title.toLowerCase().endsWith(".ts") &&
            !title.toLowerCase().endsWith(".mkv") && !title.toLowerCase().endsWith(".webm")) {
          title += ".mp4";
        }
      }

      try {
        const res = await fetch(`${BRIDGE_URL}/video`, {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({
            videoUrl: videoUrl,
            title: title,
            pageUrl: pageUrl,
            referer: referer,
            cookies: cookiesStr,
            type: msg.type || "hls",
            isAudioOnly: !!msg.isAudioOnly,
            audioFormat: msg.audioFormat || "mp3",
            playlistContent: playlistContent,
            playlistBaseUrl: playlistBaseUrl
          })
        });
        const data = await res.json();
        sendResponse({ success: true, data });

        // javideo: the edge 403s any non-browser segment fetch, so the
        // content script in the embed iframe fetches the segments and
        // relays them via background.js to the app. Trigger it now that
        // the app has created the task.
        if (videoUrl.includes("play.javideo.net/v/")) {
          fetch(`${BRIDGE_URL}/bridge-log`, {
            method: "POST",
            headers: { "Content-Type": "text/plain; charset=utf-8" },
            body: `bg downloadVideo tab=${videoTabId} playlistLen=${playlistContent.length} base=${playlistBaseUrl}`
          }).catch(() => {});
          if (playlistContent && videoTabId) {
            // Ask the app where to start: on resume it already has the
            // cached prefix and only needs segments from the first
            // missing index. Poll briefly while the task starts and
            // scans its cache; fall back to 0 (the app drops the
            // already-cached prefix itself, so this is only an
            // optimization, never a correctness requirement).
            let startIndex = 0;
            for (let i = 0; i < 30; i++) {
              try {
                const wr = await fetch(`${BRIDGE_URL}/hls-wanted`, {
                  method: "POST",
                  headers: { "Content-Type": "application/json" },
                  body: JSON.stringify({ videoUrl: videoUrl })
                });
                const wd = await wr.json();
                if (wd && typeof wd.wanted === "number" && wd.wanted >= 0) {
                  startIndex = wd.wanted;
                  break;
                }
              } catch (e) { break; }
              await new Promise(r => setTimeout(r, 500));
            }
            chrome.tabs.sendMessage(videoTabId, {
              action: "fetchSegments",
              videoUrl: videoUrl,
              playlistContent: playlistContent,
              playlistBaseUrl: playlistBaseUrl,
              startIndex: startIndex
            }).catch((e) => {
              fetch(`${BRIDGE_URL}/bridge-log`, {
                method: "POST",
                headers: { "Content-Type": "text/plain; charset=utf-8" },
                body: `bg sendMessage fetchSegments err=${String(e)}`
              }).catch(() => {});
            });
          }
        }
      } catch (err) {
        sendResponse({ success: false, error: err.toString() });
      }
    })();
    return true; // Keep message channel open for async response
  } else if (msg.action === "downloadUrl") {
    (async () => {
      if (!(await isAppRunning(true))) {
        sendResponse({ success: false, appOff: true });
        return;
      }
      let url = cleanYouTubeUrl(EasyDownloadUrl.normalizeDownloadUrl(msg.url || "", msg.referer || (sender && sender.tab ? sender.tab.url : "")));
      let originalUrl = cleanYouTubeUrl(EasyDownloadUrl.normalizeDownloadUrl(msg.originalUrl || url, msg.referer || (sender && sender.tab ? sender.tab.url : "")));
      let cookiesStr = msg.cookies || "";
      const isYouTube = (url && (url.includes("youtube.com") || url.includes("youtu.be")));
      if (!cookiesStr && isYouTube) {
        cookiesStr = await getYouTubeNetscapeCookies();
      }

      fetch(`${BRIDGE_URL}/download`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({
          url: url,
          originalUrl: originalUrl,
          filename: msg.filename || "",
          referer: msg.referer || (sender && sender.tab ? sender.tab.url : ""),
          cookies: cookiesStr,
          userAgent: navigator.userAgent,
          isVideo: !!msg.isVideo
        })
      }).then(res => {
        if (!res.ok) throw new Error("bridge HTTP " + res.status);
        return res.json();
      }).then(data => {
        sendResponse({ success: true, data });
      }).catch(err => {
        sendResponse({ success: false, error: err.toString() });
      });
    })();
    return true;
  } else if (msg.action === "bridgeLog" && msg.msg) {
    if (appRunningCache.value === false) {
      sendResponse({ ok: false, appOff: true });
      return true;
    }
    fetch(`${BRIDGE_URL}/bridge-log`, {
      method: "POST",
      headers: { "Content-Type": "text/plain; charset=utf-8" },
      body: String(msg.msg)
    }).catch(() => {});
    sendResponse({ ok: true });
    return true;
  } else if (msg.action === "relayHlsSegment" && msg.videoUrl && msg.b64) {
    (async () => {
      if (!(await isAppRunning())) {
        sendResponse({ ok: false, appOff: true });
        return;
      }
      try {
        const binStr = atob(msg.b64);
        const bytes = new Uint8Array(binStr.length);
        for (let i = 0; i < binStr.length; i++) {
          bytes[i] = binStr.charCodeAt(i);
        }
        const pr = await fetch(`${BRIDGE_URL}/hls-segment`, {
          method: "POST",
          headers: {
            "Content-Type": "application/octet-stream",
            "X-Video-Url": msg.videoUrl,
            "X-Segment-Index": String(msg.idx)
          },
          body: bytes
        });
        sendResponse({ ok: pr.ok });
      } catch (e) {
        sendResponse({ ok: false, error: String(e) });
      }
    })();
    return true;
  } else if (msg.action === "checkStatus") {
    isAppRunning().then(running => sendResponse({ running }));
    return true;
  } else if (msg.action === "filecrypt-container") {
    // From content.js on a filecrypt.cc/Container/ page.
    if (msg.containerId && Array.isArray(msg.links) && msg.links.length > 0) {
      filecryptStart(msg.containerId, msg.links).then(started => {
        sendResponse(started
          ? { success: true, count: msg.links.length }
          : { success: false, appOff: true });
      });
    } else {
      sendResponse({ success: false, error: "no links" });
    }
    return true;
  }
});

// Toolbar icon click: directly download the video detected in the active tab
chrome.action.onClicked.addListener(async (tab) => {
  if (!tab || !tab.id) return;
  if (!(await isAppRunning(true))) return;
  const list = tabVideos.get(tab.id) || [];
  if (list.length > 0) {
    const stream = list[list.length - 1];
    let bestTitle = stream.title;
    if (!bestTitle || isGenericStreamTitle(bestTitle)) {
      bestTitle = await getBestTitleForTab(tab.id, bestTitle, stream.url);
    }
    if (bestTitle.toLowerCase().endsWith(".m3u8")) {
      bestTitle = bestTitle.substring(0, bestTitle.length - 5);
    }
    if (!bestTitle.toLowerCase().endsWith(".mp4") && !bestTitle.toLowerCase().endsWith(".ts")) {
      bestTitle += ".mp4";
    }

    let cookiesStr = "";
    const isYouTube = (stream.url && (stream.url.includes("youtube.com") || stream.url.includes("youtu.be"))) ||
                      (tab.url && (tab.url.includes("youtube.com") || tab.url.includes("youtu.be")));
    if (isYouTube) {
      cookiesStr = await getYouTubeNetscapeCookies();
    }

    let playlistContent = (stream.playlistContent || "");
    let playlistBaseUrl = (stream.playlistBaseUrl || "");
    if (!playlistContent && stream.url && stream.url.includes("play.javideo.net/v/")) {
      try {
        const pr = await fetch(stream.url, {
          credentials: "include",
          signal: AbortSignal.timeout(15000),
          headers: tab.url ? { Referer: tab.url } : {}
        });
        if (pr.ok) {
          const pt = await pr.text();
          if (pt.includes("#EXTM3U")) playlistContent = pt;
        }
      } catch (e) { /* fall through without content */ }
    }

    fetch(`${BRIDGE_URL}/video`, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        videoUrl: stream.url,
        title: bestTitle,
        pageUrl: tab.url || "",
        referer: stream.referer || tab.url || "",
        cookies: cookiesStr,
        type: stream.type || "video",
        playlistContent: playlistContent,
        playlistBaseUrl: playlistBaseUrl
      })
    }).catch(err => console.warn("[EasyDownload] Action click download error:", err));
  }
});

