"""Talks to the Rust engine (QProcess) and runs slow Python work in threads."""
import json
import os
import threading
import time

from PySide6.QtCore import QObject, QProcess, Signal

from . import settings


class Tracker:
    """Request counters shown in the status window."""
    NAMES = [("chat", "Rust"), ("upload", "Python + Rust"), ("warm", "Rust"), ("models", "Rust"),
             ("web connect", "Rust"), ("gmail credentials", "Python"), ("gmail status", "Python"),
             ("gmail connect", "Python"), ("gmail read", "Python"), ("gmail analyze", "Python"),
             ("gmail draft", "Python")]

    def __init__(self):
        self.rows = {n: {"service": s, "calls": 0, "errors": 0, "ms": None} for n, s in self.NAMES}

    def start(self, name):
        began = time.monotonic()

        def done(ok=True):
            row = self.rows[name]
            row["calls"] += 1
            row["errors"] += 0 if ok else 1
            row["ms"] = int((time.monotonic() - began) * 1000)
        return done


class Engine(QObject):
    """One JSON line per request in, one JSON line per event out."""

    def __init__(self, parent=None):
        super().__init__(parent)
        self.process = None
        self.pending = {}
        self.buffer = b""
        self.next_id = 0
        self.closing = False

    def running(self):
        return self.process is not None and self.process.state() != QProcess.NotRunning

    def start(self):
        if self.running():
            return True
        binary = settings.engine_binary()
        if not binary:
            return False
        os.environ["ENV_FILE"] = str(settings.ENV_FILE)
        self.buffer = b""
        self.process = QProcess(self)
        self.process.setProcessChannelMode(QProcess.ForwardedErrorChannel)
        self.process.readyReadStandardOutput.connect(self._read)
        self.process.finished.connect(self._died)
        self.process.start(binary, [])
        return self.process.waitForStarted(3000)

    def request(self, command, on_event, **data):
        self.next_id += 1
        request_id = self.next_id
        if not self.start():
            self._fail(on_event, command, "ENGINE IS MISSING. RUN ./install.sh AGAIN")
            return request_id
        self.pending[request_id] = (command, on_event)
        line = json.dumps({"id": request_id, "cmd": command, **data}) + "\n"
        self.process.write(line.encode())
        return request_id

    def cancel(self, request_id):
        if self.pending.pop(request_id, None) and self.running():
            self.process.write((json.dumps({"cmd": "cancel", "target": request_id}) + "\n").encode())

    def stop(self):
        self.closing = True
        self.pending.clear()
        if self.running():
            self.process.closeWriteChannel()
            if not self.process.waitForFinished(2000):
                self.process.kill()
                self.process.waitForFinished(1000)

    def _read(self):
        self.buffer += bytes(self.process.readAllStandardOutput())
        *lines, self.buffer = self.buffer.split(b"\n")
        for line in lines:
            try:
                event = json.loads(line)
            except ValueError:
                continue
            entry = self.pending.get(event.get("id"))
            if not entry:
                continue
            if event["type"] == "done":
                del self.pending[event["id"]]
            entry[1](event)

    def _died(self):
        if self.closing:
            return
        pending, self.pending = self.pending, {}
        for command, on_event in pending.values():
            self._fail(on_event, command, "THE ENGINE STOPPED. TRY AGAIN")

    @staticmethod
    def _fail(on_event, command, message):
        if command == "chat":
            on_event({"type": "text", "text": f"\n[ERROR: {message}]"})
        else:
            on_event({"type": "result", "data": {"ok": False, "message": message}})
        on_event({"type": "done"})


class Tasks(QObject):
    """Run a function in a thread; callbacks arrive on the UI thread."""
    _deliver = Signal(object, object)

    def __init__(self, parent=None):
        super().__init__(parent)
        self._deliver.connect(lambda callback, value: callback(value))

    def run(self, work, on_done, on_progress=None):
        def progress(value):
            self._deliver.emit(on_progress, value)

        def target():
            try:
                result = work(progress) if on_progress else work()
            except Exception as error:  # shown to the user, never swallowed
                result = {"ok": False, "message": str(error).upper()}
            try:
                self._deliver.emit(on_done, result)
            except RuntimeError:
                pass  # the window was closed meanwhile

        threading.Thread(target=target, daemon=True).start()
