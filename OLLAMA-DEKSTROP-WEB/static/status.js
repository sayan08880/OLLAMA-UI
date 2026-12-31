/* Status panel behind the processor icon. Refreshes only while open. */
(() => {
    const panel = document.getElementById('statusPanel');
    const content = document.getElementById('statusContent');
    let tab = 'overview', data = null, timer = null;

    const secs = v => `${Number(v || 0).toFixed(1)} s`;
    const gb = bytes => `${(bytes / 1073741824).toFixed(1)} GB`;
    const row = (name, value, state) =>
        `<div class="st-row">${state ? `<i class="st-dot ${state}"></i>` : ''}<span>${esc(name)}</span><b>${esc(value)}</b></div>`;
    const title = text => `<h4>${text}</h4>`;
    const table = (head, rows, empty) => rows.length
        ? `<div class="st-scroll"><table><tr>${head.map(h => `<th>${h}</th>`).join('')}</tr>${rows.map(r =>
            `<tr>${r.map(c => `<td>${esc(c)}</td>`).join('')}</tr>`).join('')}</table></div>`
        : `<p class="st-note">${empty}</p>`;

    const views = {
        overview(d) {
            const r = d.rust, last = r?.responses?.[0];
            const used = d.memory.swap_total - d.memory.swap_free;
            return title('HEALTH')
                + row('Node.js server', `up ${Math.floor(d.node.uptime / 60)} min`, 'ok')
                + row('Rust API', r ? `${d.rust_ms} ms` : 'not responding', r ? 'ok' : 'bad')
                + row('Ollama', r?.ollama.ok ? `v${r.ollama.version} · ${r.ollama.ms} ms` : 'offline', r?.ollama.ok ? 'ok' : 'bad')
                + row('Python (PDF, Gmail)', d.python_running ? 'running' : 'idle, starts when needed', d.python_running ? 'ok' : 'off')
                + row('Web search', r?.web.key ? r.web.last || 'key saved' : 'no key: /webconnect', r?.web.key ? (r.web.ok === false ? 'bad' : 'ok') : 'off')
                + row('Gmail', d.gmail.token ? 'sign-in saved' : 'not connected: /gmailconnect', d.gmail.token ? 'ok' : 'off')
                + (r?.last_error ? row('Last chat error', r.last_error, 'bad') : '')
                + title('LAST RESPONSE')
                + (last ? row('First word', secs(last.first_word)) + row('Total time', secs(last.total))
                    + row('Speed', `${last.tokens_per_sec.toFixed(1)} tokens/s`)
                    : '<p class="st-note">Ask something first.</p>')
                + title('MEMORY')
                + row('RAM available', `${gb(d.memory.available)} of ${gb(d.memory.total)}`, d.memory.available < 1.5 * 1073741824 ? 'warn' : 'ok')
                + (d.memory.swap_total ? row('Swap used', `${gb(used)} of ${gb(d.memory.swap_total)}`, used > 1073741824 ? 'warn' : 'ok') : '');
        },
        model(d) {
            const r = d.rust;
            if (!r) return '<p class="st-note">Rust API is not responding.</p>';
            return title('LOADED IN OLLAMA')
                + table(['Model', 'Size', 'GPU', 'Context'], r.ollama.loaded.map(m =>
                    [m.name, gb(m.size), `${m.size ? Math.round(100 * m.size_vram / m.size) : 0}%`, m.context_length || '-']),
                    'No model is loaded right now.')
                + title('RESPONSE TIMES (newest first)')
                + table(['Model', 'First word', 'Load', 'Prompt', 'Answer', 'Total', 'tok/s'], r.responses.map(x =>
                    [x.model, secs(x.first_word), secs(x.load), `${secs(x.prompt)} (${x.prompt_tokens})`,
                        `${secs(x.write)} (${x.tokens})`, secs(x.total), x.tokens_per_sec.toFixed(1)]),
                    'No finished responses yet.');
        },
        api(d) {
            const r = d.rust;
            return title('REQUESTS SINCE START')
                + table(['API', 'Service', 'Calls', 'Errors', 'Last', 'Last time'], d.apis.map(a =>
                    [`${a.method} ${a.path}`, a.service, a.calls, a.errors, a.last_status ?? '-',
                        a.last_ms == null ? '-' : `${a.last_ms} ms`]), 'No API list.')
                + (r ? title('SETTINGS')
                    + row('Chat model', r.config.model) + row('Ollama address', r.config.ollama)
                    + row('Context size', r.config.num_ctx) + row('Keep model loaded', r.config.keep_alive)
                    + row('Document text per question', `${r.config.rag_chars} characters`)
                    + row('Meaning-based search', r.config.semantic ? 'on' : 'off')
                    + row('Documents in memory', r.config.documents) : '');
        }
    };

    function render() {
        panel.querySelectorAll('[data-tab]').forEach(b => b.classList.toggle('on', b.dataset.tab === tab));
        if (data) content.innerHTML = views[tab](data);
    }

    async function refresh() {
        try {
            const r = await fetch('/api/status', { signal: AbortSignal.timeout(8000) });
            if (!r.ok) throw 0;
            data = await r.json();
            render();
        } catch {
            data = null;
            content.innerHTML = row('Node.js server', 'not reachable', 'bad');
        }
        clearTimeout(timer);
        if (panel.classList.contains('open')) timer = setTimeout(refresh, 3000);
    }

    window.toggleStatus = () => {
        const open = panel.classList.toggle('open');
        clearTimeout(timer);
        if (open) refresh();
    };
    panel.querySelectorAll('[data-tab]').forEach(b => b.onclick = () => { tab = b.dataset.tab; render(); });
    // ESC closes the panel without also stopping a reply
    document.addEventListener('keydown', e => {
        if (e.key === 'Escape' && panel.classList.contains('open')) {
            e.stopImmediatePropagation();
            toggleStatus();
        }
    }, true);
})();
