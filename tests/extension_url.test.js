// Relative-URL download normalization tests.
// Run: node tests/extension_url.test.js
const assert = require("assert");
const path = require("path");
const { normalizeDownloadUrl, resolveAbsoluteUrl } =
  require(path.join(__dirname, "..", "extension", "url-utils.js"));

const page = "https://ai-open.kr/programs/";

// Relative href from the programs page
assert.strictEqual(
  normalizeDownloadUrl("downloads/TailRemote-2.5.4-windows-x64-setup.exe", page),
  "https://ai-open.kr/programs/downloads/TailRemote-2.5.4-windows-x64-setup.exe");

// Absolute path href
assert.strictEqual(
  normalizeDownloadUrl("/programs/downloads/File.exe", page),
  "https://ai-open.kr/programs/downloads/File.exe");

// Already-absolute URL stays unchanged
assert.strictEqual(
  normalizeDownloadUrl("https://ai-open.kr/programs/downloads/File.exe", page),
  "https://ai-open.kr/programs/downloads/File.exe");

// Accumulated segments from repeated retries collapse back
assert.strictEqual(
  normalizeDownloadUrl(
    "https://ai-open.kr/programs/downloads/downloads/downloads/downloads/downloads/downloads/TailRemote-2.5.4-windows-x64-setup.exe",
    page),
  "https://ai-open.kr/programs/downloads/TailRemote-2.5.4-windows-x64-setup.exe");

// Relative href resolved against a file-page base must not accumulate when
// the result is normalized again (idempotent)
const once = normalizeDownloadUrl("downloads/File.exe", page);
assert.strictEqual(normalizeDownloadUrl(once, page), once);

// Query and hash preserved
assert.strictEqual(
  normalizeDownloadUrl("downloads/File.zip?token=abc#frag", page),
  "https://ai-open.kr/programs/downloads/File.zip?token=abc#frag");
assert.strictEqual(
  normalizeDownloadUrl("https://example.com/a/b/File.zip?x=1&y=2", page),
  "https://example.com/a/b/File.zip?x=1&y=2");

// Protocol-relative and dot-segment hrefs
assert.strictEqual(
  resolveAbsoluteUrl("//cdn.example.com/File.zip", page),
  "https://cdn.example.com/File.zip");
assert.strictEqual(
  normalizeDownloadUrl("../downloads/File.exe", "https://ai-open.kr/programs/sub/"),
  "https://ai-open.kr/programs/downloads/File.exe");

// Empty / invalid input passes through safely
assert.strictEqual(normalizeDownloadUrl("", page), "");
assert.strictEqual(normalizeDownloadUrl(null, page), "");

console.log("extension_url.test.js: all tests passed");
