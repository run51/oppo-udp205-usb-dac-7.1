"""One long task at a time (a flash, the patch, a reset…), followed by the page: its steps, its log, its outcome."""
import threading
import time

from .common import log


class Job:
    lock = threading.Lock()
    state = {"phase": "idle"}

    @classmethod
    def view(cls):
        with cls.lock:
            s = dict(cls.state)
            s["log"] = list(s.get("log") or [])
            return s

    @classmethod
    def start(cls, kind, work, **info):
        """work(job) runs in the background; job.add(line), job.set(**fields), job.progress(x) for the page."""
        with cls.lock:
            if cls.state.get("phase") in ("running", "waiting"):
                raise RuntimeError("busy")
            cls.state = dict(info, kind=kind, phase="running", log=[], started=int(time.time()), progress=None)

        def run():
            try:
                result = work(cls) or {}
                with cls.lock:
                    cls.state.update(result)
                    if cls.state.get("phase") in ("running", "waiting"):
                        cls.state["phase"] = "done"
                    cls.state["finished"] = int(time.time())
            except RuntimeError as ex:
                cls.fail(str(ex))
            except Exception as ex:          # noqa: BLE001
                log("job %s: %r" % (kind, ex))
                cls.fail("unexpected: %r" % ex)
        threading.Thread(target=run, daemon=True).start()
        return cls.view()

    @classmethod
    def add(cls, line):
        log("[job]", line)
        with cls.lock:
            cls.state.setdefault("log", []).append(str(line)[:300])

    @classmethod
    def set(cls, **fields):
        with cls.lock:
            cls.state.update(fields)

    @classmethod
    def progress(cls, x, label=None):
        with cls.lock:
            cls.state["progress"] = None if x is None else max(0.0, min(1.0, x))
            if label is not None:
                cls.state["progress_label"] = label

    @classmethod
    def fail(cls, error):
        log("job failed:", error)
        with cls.lock:
            cls.state.update(phase="failed", error=error, finished=int(time.time()))

    @classmethod
    def clear(cls):
        with cls.lock:
            if cls.state.get("phase") not in ("running", "waiting"):
                cls.state = {"phase": "idle"}
