// URL normalization for download interception.
//
// A relative href (e.g. "downloads/File.exe" on https://ai-open.kr/programs/)
// must be resolved against the page URL with the standard URL parser, never
// by string concatenation. Concatenating onto an already-absolute download
// URL accumulated path segments on every retry:
//   /programs/downloads/downloads/downloads/.../File.exe
// collapseAccumulatedPathSegments also repairs URLs that already picked up
// such a repeated segment run before reaching the extension.
(function (global) {
  "use strict";

  function resolveAbsoluteUrl(rawUrl, baseUrl) {
    if (!rawUrl || typeof rawUrl !== "string") return "";
    const raw = rawUrl.trim();
    if (!raw) return "";
    try {
      if (baseUrl) return new URL(raw, baseUrl).href;
      return new URL(raw).href;
    } catch (e) {
      return raw;
    }
  }

  function collapseAccumulatedPathSegments(urlStr) {
    if (!urlStr || typeof urlStr !== "string") return urlStr || "";
    let u;
    try {
      u = new URL(urlStr);
    } catch (e) {
      return urlStr;
    }
    if (u.protocol !== "http:" && u.protocol !== "https:") return urlStr;
    const segments = u.pathname.split("/");
    const out = [];
    for (const seg of segments) {
      const prev = out.length ? out[out.length - 1] : null;
      // Drop a segment that repeats the previous one (case-insensitive).
      // Empty segments (leading/trailing slash) are kept as-is.
      if (seg && prev && seg.toLowerCase() === prev.toLowerCase()) continue;
      out.push(seg);
    }
    const collapsed = out.join("/");
    if (collapsed !== u.pathname) {
      u.pathname = collapsed;
      return u.href;
    }
    return urlStr;
  }

  function normalizeDownloadUrl(rawUrl, baseUrl) {
    return collapseAccumulatedPathSegments(resolveAbsoluteUrl(rawUrl, baseUrl));
  }

  global.EasyDownloadUrl = {
    resolveAbsoluteUrl,
    collapseAccumulatedPathSegments,
    normalizeDownloadUrl
  };

  if (typeof module !== "undefined" && module.exports) {
    module.exports = global.EasyDownloadUrl;
  }
})(typeof self !== "undefined" ? self : globalThis);
