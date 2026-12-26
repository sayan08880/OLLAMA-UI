'use strict';
/** Tiny .env reader/writer, shared format with python-dotenv. */
const fs = require('node:fs');

function loadEnv(file) {
    let text;
    try { text = fs.readFileSync(file, 'utf8'); } catch { return; }
    for (const line of text.split(/\r?\n/)) {
        const m = line.match(/^\s*(?:export\s+)?([A-Z0-9_]+)\s*=\s*(.*?)\s*$/i);
        if (!m || line.trim().startsWith('#')) continue;
        const value = m[2].replace(/^(['"])(.*)\1$/, '$2');
        if (process.env[m[1]] === undefined) process.env[m[1]] = value;
    }
}

/** Insert or replace KEY=value, keeping every other line. File is owner-only. */
function saveEnv(file, key, value) {
    let lines = [];
    try { lines = fs.readFileSync(file, 'utf8').split(/\r?\n/); } catch { /* new file */ }
    while (lines.length && lines[lines.length - 1] === '') lines.pop();
    const at = lines.findIndex(l => l.startsWith(`${key}=`));
    if (at >= 0) lines[at] = `${key}=${value}`;
    else lines.push(`${key}=${value}`);
    fs.writeFileSync(file, lines.join('\n') + '\n', { mode: 0o600 });
    fs.chmodSync(file, 0o600);
    process.env[key] = value;
}

module.exports = { loadEnv, saveEnv };
