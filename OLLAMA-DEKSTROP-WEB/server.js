'use strict';
/**
 * OLLAMA WEB UI - Node.js front server (no npm packages needed, Node 20+).
 * Node:  pages, security, uploads, and starting the two services below.
 * Rust:  the API (chat streaming, document search, web search)   rust-api/
 * Python: PDF/DOCX text and Gmail, started only when needed      worker.py
 */
const http = require('node:http');
const os = require('node:os');
const fs = require('node:fs');
const path = require('node:path');
const net = require('node:net');
const crypto = require('node:crypto');
const { spawn } = require('node:child_process');
const { loadEnv } = require('./lib/env');

const ROOT = __dirname;
const ENV_FILE = path.join(ROOT, '.env');
loadEnv(ENV_FILE);

const PORT = Number(process.env.PORT) || 5000;
const CREDENTIALS = path.resolve(ROOT, process.env.GMAIL_CLIENT_FILE || 'credentials.json');
const TOKEN = path.resolve(ROOT, process.env.GMAIL_TOKEN_FILE || 'token.json');

const MAX_UPLOAD = 16 * 1024 * 1024;
const TEXT_EXTS = new Set(('.txt .md .markdown .rst .py .js .jsx .ts .tsx .html .htm .css .scss .sass .c .cpp .cc .cxx .h .hpp ' +
    '.java .kt .go .rs .swift .rb .php .pl .sh .bash .zsh .fish .ps1 .json .xml .yaml .yml .toml .ini .cfg .conf .sql .r .m ' +
    '.lua .dart .scala .groovy .clj .cs .vb .fs .fsx .pas .dpr .log .csv .tsv .tex .bib .dockerfile .makefile .cmake .gradle .podfile').split(' '));

/* ───────────── small helpers ───────────── */

class HttpError extends Error {
    constructor(status, message) { super(message); this.status = status; }
}

function sendJson(res, status, obj) {
    res.writeHead(status, { 'Content-Type': 'application/json; charset=utf-8' });
    res.end(JSON.stringify(obj));
}

async function readBody(req, limit) {
    const parts = [];
    let size = 0;
    for await (const chunk of req) {
        size += chunk.length;
        if (size > limit) throw new HttpError(413, 'REQUEST TOO LARGE');
        parts.push(chunk);
    }
    return Buffer.concat(parts);
}

async function readJson(req, limit = 1024 * 1024) {
    try { return JSON.parse((await readBody(req, limit)).toString('utf8') || '{}'); }
    catch (e) { throw e instanceof HttpError ? e : new HttpError(400, 'INVALID JSON'); }
}

/* ───────────── child services (Rust API, Python worker) ───────────── */

const WORKER_TOKEN = crypto.randomBytes(24).toString('hex');
const RUST_BIN = path.join(ROOT, 'rust-api', 'target', 'release', process.platform === 'win32' ? 'ollama-api.exe' : 'ollama-api');

function pythonPath() {
    if (process.env.PYTHON) return process.env.PYTHON;
    const venv = path.join(ROOT, '.venv', process.platform === 'win32' ? 'Scripts/python.exe' : 'bin/python');
    return fs.existsSync(venv) ? venv : (process.platform === 'win32' ? 'python' : 'python3');
}

function freePort() {
    return new Promise((resolve, reject) => {
        const s = net.createServer();
        s.on('error', reject);
        s.listen(0, '127.0.0.1', () => { const { port } = s.address(); s.close(() => resolve(port)); });
    });
}

/** Returns a function that starts the process once and restarts it on next use if it died. */
function service({ command, args, portVar, failure }) {
    let ready = null, child = null;
    const start = () => {
        if (ready) return ready;
        ready = (async () => {
            const port = await freePort();
            const proc = spawn(command(), args, {
                cwd: ROOT,
                env: { ...process.env, [portVar]: String(port), WORKER_TOKEN, PARENT_PID: String(process.pid), ENV_FILE },
                stdio: ['ignore', 'inherit', 'inherit'],
            });
            child = proc;
            let dead = false;
            const onDead = () => { dead = true; if (child === proc) { ready = null; child = null; } };
            proc.on('exit', onDead);
            proc.on('error', onDead);
            for (let i = 0; i < 500 && !dead; i++) {
                try {
                    const r = await fetch(`http://127.0.0.1:${port}/health`, { headers: { 'X-Worker-Token': WORKER_TOKEN } });
                    if (r.ok) return port;
                } catch { /* not listening yet */ }
                await new Promise(r => setTimeout(r, 20));
            }
            proc.kill();
            onDead();
            throw new HttpError(503, failure);
        })();
        ready.catch(() => { ready = null; });
        return ready;
    };
    start.kill = () => child?.kill();
    start.running = () => child !== null;
    return start;
}

const rustApi = service({
    command: () => RUST_BIN, args: [], portVar: 'API_PORT',
    failure: 'RUST API DID NOT START. RUN: ./start.sh (it builds it)',
});
const python = service({
    command: pythonPath, args: [path.join(ROOT, 'worker.py')], portVar: 'WORKER_PORT',
    failure: 'PYTHON WORKER DID NOT START. RUN: ./start.sh (see terminal)',
});

/** Send a request to a child service; resolves with its (streaming) response. */
async function call(target, route, { method = 'GET', body, signal } = {}) {
    const port = await target();
    return new Promise((resolve, reject) => {
        const headers = { 'X-Worker-Token': WORKER_TOKEN };
        if (body) Object.assign(headers, { 'Content-Type': 'application/json', 'Content-Length': Buffer.byteLength(body) });
        http.request({ host: '127.0.0.1', port, path: route, method, headers, signal }, resolve)
            .on('error', reject)
            .end(body);
    });
}

async function readReply(r) {
    const parts = [];
    for await (const chunk of r) parts.push(chunk);
    return JSON.parse(Buffer.concat(parts).toString('utf8'));
}

/** Stream a child's reply straight to the browser. */
async function proxy(req, res, target, route) {
    const body = req.method === 'POST' ? await readBody(req, 1024 * 1024) : undefined;
    // If the browser goes away (STOP button), the child stops too, which stops Ollama.
    const abort = new AbortController();
    res.on('close', () => abort.abort());
    let r;
    try { r = await call(target, route, { method: req.method, body, signal: abort.signal }); }
    catch (e) { if (abort.signal.aborted) return; throw e; }
    res.writeHead(r.statusCode, { 'Content-Type': r.headers['content-type'] || 'application/json', 'Cache-Control': 'no-store' });
    res.flushHeaders();
    r.on('error', () => res.destroy()).pipe(res);
}

/* ───────────── routes ───────────── */

async function handleUpload(req, res) {
    let name;
    try { name = path.basename(decodeURIComponent(req.headers['x-filename'] || '')); }
    catch { name = ''; }
    if (!name) throw new HttpError(400, 'NO FILE');
    const ext = (path.extname(name) || (name.startsWith('.') ? name : `.${name}`)).toLowerCase();
    const binary = ext === '.pdf' || ext === '.docx';
    if (!binary && !TEXT_EXTS.has(ext)) throw new HttpError(400, `UNSUPPORTED FILE TYPE: ${ext}`);

    const bytes = await readBody(req, MAX_UPLOAD);
    let pages;
    if (binary) {
        const r = await call(python, `/extract?type=${ext.slice(1)}`, { method: 'POST', body: bytes });
        const out = await readReply(r);
        if (r.statusCode !== 200) throw new HttpError(400, out.error || 'COULD NOT READ FILE');
        pages = out.pages;
    } else {
        if (bytes.includes(0)) throw new HttpError(400, 'THIS LOOKS LIKE A BINARY FILE');
        let text;
        try { text = new TextDecoder('utf-8', { fatal: true }).decode(bytes); }
        catch { text = bytes.toString('latin1'); }
        pages = [{ page: null, text }];
    }

    const r = await call(rustApi, '/index', { method: 'POST', body: JSON.stringify({ name, pages }) });
    sendJson(res, r.statusCode, await readReply(r));
}

async function saveGmailCredentials(req, res) {
    const { credentials } = await readJson(req, 64 * 1024);
    let parsed;
    try { parsed = JSON.parse(credentials); } catch { throw new HttpError(400, 'THAT IS NOT VALID JSON'); }
    if (parsed?.web) throw new HttpError(400, 'THIS IS A "WEB APPLICATION" CLIENT. CREATE A "DESKTOP APP" CLIENT INSTEAD.');
    if (!parsed?.installed?.client_id || !parsed.installed.client_secret) {
        throw new HttpError(400, 'NOT A DESKTOP APP CREDENTIALS FILE. SEE /GMAILHELP');
    }
    fs.writeFileSync(CREDENTIALS, JSON.stringify(parsed), { mode: 0o600 });
    fs.chmodSync(CREDENTIALS, 0o600);
    fs.rmSync(TOKEN, { force: true });   // an old sign-in belongs to the old client
    sendJson(res, 200, { ok: true, message: 'CREDENTIALS SAVED' });
}

const STATIC = {
    '/static/script.js': ['static/script.js', 'text/javascript'],
    '/static/status.js': ['static/status.js', 'text/javascript'],
    '/static/commands.js': ['static/commands.js', 'text/javascript'],
    '/static/style.css': ['static/style.css', 'text/css'],
    '/logo.png': ['templates/logo.png', 'image/png'],
    '/': ['templates/index.html', 'text/html'],
};

/* ───────────── status ───────────── */

const apis = [
    ['POST', '/api/chat', 'Rust'], ['POST', '/api/upload', 'Node + Rust'], ['POST', '/api/warm', 'Rust'],
    ['GET', '/api/models', 'Rust'], ['GET', '/api/settings', 'Node + Rust'],
    ['POST', '/api/settings/web-key', 'Rust'], ['POST', '/api/settings/gmail-credentials', 'Node'],
    ['GET', '/api/gmail/status', 'Node / Python'], ['POST', '/api/gmail/connect', 'Python'],
    ['POST', '/api/gmail/read', 'Python'], ['POST', '/api/gmail/analyze', 'Python'], ['POST', '/api/gmail/draft', 'Python'],
].map(([method, path, service]) => ({ method, path, service, calls: 0, errors: 0, last_status: null, last_ms: null }));

/** Count every API request, including how long it took. */
function track(method, p, res) {
    const api = apis.find(a => a.method === method && a.path === p);
    if (!api) return;
    const started = Date.now();
    res.on('close', () => {
        api.calls++;
        if (res.statusCode >= 400) api.errors++;
        api.last_status = res.statusCode;
        api.last_ms = Date.now() - started;
    });
}

function memory() {
    const out = { total: os.totalmem(), available: os.freemem(), swap_total: 0, swap_free: 0 };
    try {
        const info = fs.readFileSync('/proc/meminfo', 'utf8');
        const bytes = key => Number(info.match(new RegExp(`^${key}:\\s+(\\d+)`, 'm'))?.[1] || 0) * 1024;
        out.available = bytes('MemAvailable');
        out.swap_total = bytes('SwapTotal');
        out.swap_free = bytes('SwapFree');
    } catch { /* not Linux */ }
    return out;
}

async function status(res) {
    let rust = null, rust_ms = null;
    try {
        const started = Date.now();
        const r = await call(rustApi, '/status', { signal: AbortSignal.timeout(6000) });
        if (r.statusCode === 200) { rust = await readReply(r); rust_ms = Date.now() - started; }
        else r.resume();
    } catch { /* shown as not responding */ }
    sendJson(res, 200, {
        node: { uptime: process.uptime(), version: process.version },
        rust, rust_ms,
        python_running: python.running(),
        gmail: { credentials: fs.existsSync(CREDENTIALS), token: fs.existsSync(TOKEN) },
        memory: memory(),
        apis,
    });
}

async function route(req, res) {
    // Only this computer's browser may use the app (blocks other sites and DNS rebinding)
    const host = req.headers.host;
    if (host !== `localhost:${PORT}` && host !== `127.0.0.1:${PORT}`) throw new HttpError(403, 'FORBIDDEN HOST');
    const url = new URL(req.url, `http://${host}`);
    const p = url.pathname;
    if (req.method === 'POST' && req.headers['x-ollama-ui'] !== '1') throw new HttpError(403, 'FORBIDDEN');

    track(req.method, p, res);

    if (req.method === 'GET') {
        if (p === '/api/status') return status(res);
        if (Object.hasOwn(STATIC, p)) {
            const [file, type] = STATIC[p];
            res.writeHead(200, { 'Content-Type': `${type}; charset=utf-8`, 'Cache-Control': 'no-cache' });
            return fs.createReadStream(path.join(ROOT, file)).pipe(res);
        }
        if (p === '/api/models') return proxy(req, res, rustApi, '/models');
        if (p === '/api/settings') {
            const reply = await readReply(await call(rustApi, '/settings'));
            return sendJson(res, 200, { ...reply, gmail_credentials: fs.existsSync(CREDENTIALS) });
        }
        if (p === '/api/gmail/status') {
            // Never signed in: answer here, so Python does not have to start
            if (!fs.existsSync(TOKEN)) return sendJson(res, 200, { connected: false, message: 'GMAIL NOT CONNECTED' });
            return proxy(req, res, python, '/gmail/status');
        }
    }

    if (req.method === 'POST') {
        if (p === '/api/chat') return proxy(req, res, rustApi, '/chat');
        if (p === '/api/warm') return proxy(req, res, rustApi, '/warm');
        if (p === '/api/upload') return handleUpload(req, res);
        if (p === '/api/settings/web-key') return proxy(req, res, rustApi, '/web-key');
        if (p === '/api/settings/gmail-credentials') return saveGmailCredentials(req, res);
        const gmail = p.match(/^\/api\/gmail\/(connect|read|analyze|draft)$/);
        if (gmail) return proxy(req, res, python, `/gmail/${gmail[1]}`);
    }
    throw new HttpError(404, 'NOT FOUND');
}

const server = http.createServer((req, res) => {
    route(req, res).catch(e => {
        const status = e instanceof HttpError ? e.status : 500;
        if (status === 500) console.error(e);
        if (res.headersSent) return res.destroy();
        sendJson(res, status, { ok: false, error: e.message, message: e.message });
    });
});
server.requestTimeout = 0;   // Gmail sign-in and analysis can take minutes

const stopAll = () => { rustApi.kill(); python.kill(); };
for (const sig of ['SIGINT', 'SIGTERM']) {
    process.on(sig, () => { stopAll(); process.exit(0); });
}
process.on('exit', stopAll);

server.listen(PORT, '127.0.0.1', () => {
    console.log(`OLLAMA WEB UI running at http://127.0.0.1:${PORT}`);
    console.log('Type /help in the chat for setup commands.');
    rustApi().catch(e => console.log(`[rust] ${e.message}`));
});
