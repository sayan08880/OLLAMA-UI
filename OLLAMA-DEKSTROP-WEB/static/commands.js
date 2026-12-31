/* Chat commands: /help /webhelp /webconnect /gmailhelp /gmailconnect */

const link = url => `<a href="${url}" target="_blank" rel="noopener noreferrer">${url}</a>`;

const COMMANDS = {
    '/help': () => `<h3>Commands</h3><ul>
        <li><code>/webhelp</code> how to get a free web search key</li>
        <li><code>/webconnect</code> paste the key and connect</li>
        <li><code>/gmailhelp</code> how to set up Gmail access</li>
        <li><code>/gmailconnect</code> connect your Gmail account</li></ul>`,

    '/webhelp': () => `<h3>Get a free web search key (Tavily)</h3><ol>
        <li>Open ${link('https://app.tavily.com')}</li>
        <li>Sign up or log in. The free plan gives 1,000 credits a month and needs no credit card.</li>
        <li>Copy the API key from the dashboard. It starts with <code>tvly-</code>.</li>
        <li>Come back here, type <code>/webconnect</code> and paste it.</li>
        <li>Click the globe button to turn web search on.</li></ol>
        <p>A normal search uses 1 credit. Keep the key private.</p>`,

    '/webconnect': () => `<h3>Connect web search</h3>
        <form class="cmd-form" onsubmit="saveWebKey(event)">
            <input type="password" class="gmail-input" placeholder="tvly-..." autocomplete="off" required>
            <button class="cmd-btn">CONNECT</button>
            <div class="cmd-result" role="status"></div>
        </form>
        <p>The key is saved in <code>.env</code> on this computer. No restart needed.</p>`,

    '/gmailhelp': () => `<h3>Set up Gmail (one time, free)</h3><ol>
        <li>Open ${link('https://console.cloud.google.com/')} and create or pick a project.</li>
        <li>Enable the Gmail API: ${link('https://console.cloud.google.com/apis/library/gmail.googleapis.com')}</li>
        <li>Open <b>Google Auth platform</b>. Click <b>Get started</b>, enter an app name and your email, and choose <b>External</b> audience.</li>
        <li>Under <b>Audience</b>, add your own Gmail address as a <b>Test user</b>.</li>
        <li>Under <b>Clients</b>, click <b>Create client</b>, choose <b>Desktop app</b>, and download the JSON file.</li>
        <li>Type <code>/gmailconnect</code>, choose that file and click connect.</li></ol>
        <p>While the app is in <b>Testing</b> status, Google ends the sign-in after 7 days. Just run <code>/gmailconnect</code> again.</p>`,

    '/gmailconnect': () => `<h3>Connect Gmail</h3>
        <form class="cmd-form" onsubmit="connectGmail(event)">
            <label>CREDENTIALS JSON (from /gmailhelp). Skip this if you added it before.</label>
            <input type="file" class="gmail-input" accept=".json,application/json">
            <button class="cmd-btn">SIGN IN WITH GOOGLE</button>
            <div class="cmd-result" role="status"></div>
        </form>`
};

/** Returns true when the text was a command (so it is never sent to the model). */
function runCommand(text) {
    if (!/^\/[a-z]+(\s|$)/i.test(text)) return false;
    const name = text.split(/\s+/)[0].toLowerCase();
    const view = COMMANDS[name];
    if (!view && text.includes(' ')) return false;   // e.g. a path-like question
    welcome.style.display = 'none';
    msgs.style.display = 'block';
    msgs.classList.add('on');
    addMsg('user', name);                            // never echo anything typed after it
    addMsg('ai', view ? view() : `Unknown command <code>${esc(name)}</code>. Type <code>/help</code>.`);
    return true;
}

function showResult(form, ok, message) {
    const box = form.querySelector('.cmd-result');
    box.className = 'cmd-result ' + (ok ? 'ok' : 'bad');
    box.textContent = message;
    scroll();
}

async function postJson(url, data) {
    const r = await fetch(url, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json', 'X-Ollama-UI': '1' },
        body: JSON.stringify(data || {})
    });
    return r.json();
}

async function saveWebKey(event) {
    event.preventDefault();
    const form = event.target;
    const field = form.querySelector('input');
    showResult(form, true, 'CHECKING KEY...');
    try {
        const d = await postJson('/api/settings/web-key', { key: field.value });
        showResult(form, d.ok, d.message);
        if (d.ok) field.value = '';
    } catch (e) {
        showResult(form, false, e.message);
    }
}

async function connectGmail(event) {
    event.preventDefault();
    const form = event.target;
    const button = form.querySelector('button');
    const file = form.querySelector('input[type=file]').files[0];
    button.disabled = true;
    try {
        if (file) {
            const saved = await postJson('/api/settings/gmail-credentials', { credentials: await file.text() });
            if (!saved.ok) return showResult(form, false, saved.message);
        }
        showResult(form, true, 'FINISH SIGN-IN IN THE GOOGLE BROWSER TAB (5 MINUTE LIMIT)...');
        const d = await postJson('/api/gmail/connect');
        showResult(form, d.ok, d.message);
        checkGmailStatus();
    } catch (e) {
        showResult(form, false, e.message);
    } finally {
        button.disabled = false;
    }
}
