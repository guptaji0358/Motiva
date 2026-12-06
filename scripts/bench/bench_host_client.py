"""Starts one MotivaBenchHost process and exchanges messages with it (bounded waits only)."""
import json
import os
import queue
import subprocess
import threading
import time

from bench_win import pump

CONFIGS = {
    # Same binary; the baseline switches the occlusion optimisation off.
    "baseline": {"MOTIVA_NO_OCCLUSION": "1", "MOTIVA_NO_REGION_CLIP": "1"},
    "optimized": {},
}


class HostError(RuntimeError):
    pass


class Host:
    def __init__(self, exe, video, config, muted, volume, log_path, path_prefix):
        env = dict(os.environ)
        env.pop("MOTIVA_NO_OCCLUSION", None)
        env.pop("MOTIVA_NO_REGION_CLIP", None)
        env.update(CONFIGS[config])
        env["PATH"] = path_prefix + os.pathsep + env["PATH"]
        self.messages = queue.Queue()
        self.log = open(log_path, "w", encoding="utf-8", errors="replace")
        self.proc = subprocess.Popen([exe, video, "1" if muted else "0", str(volume)], env=env,
                                     stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=self.log,
                                     text=True, encoding="utf-8", creationflags=subprocess.CREATE_NO_WINDOW)
        threading.Thread(target=self._read, daemon=True).start()
        self.last = None

    def _read(self):
        for line in self.proc.stdout:
            try:
                self.messages.put(json.loads(line))
            except json.JSONDecodeError:
                pass

    def drain(self):
        out = []
        while True:
            try:
                message = self.messages.get_nowait()
            except queue.Empty:
                return out
            if message["type"] in ("sample", "fast"):
                self.last = message
            if message["type"] == "error":
                raise HostError(message.get("message", "host error"))
            out.append(message)

    def wait_for(self, kind, timeout):
        end = time.perf_counter() + timeout
        while time.perf_counter() < end:
            for message in self.drain():
                if message["type"] == kind:
                    return message
            if self.proc.poll() is not None:
                raise HostError(f"host exited with {self.proc.returncode} while waiting for '{kind}'")
            pump(0.01)
        raise HostError(f"timed out after {timeout}s waiting for '{kind}'")

    def send(self, command):
        if self.proc.poll() is not None:
            raise HostError(f"host exited with {self.proc.returncode} before '{command}'")
        self.proc.stdin.write(command + "\n")
        self.proc.stdin.flush()

    def fresh_sample(self, timeout=3.0):
        self.drain()
        return self.wait_for("sample", timeout)

    def clock_check(self):
        """The host's QPC time must fall between our send and receive times."""
        before = time.perf_counter_ns()
        self.send("ping")
        pong = self.wait_for("pong", 5)
        after = time.perf_counter_ns()
        if not before - 1_000_000 <= pong["t"] <= after + 1_000_000:
            raise HostError(f"clock mismatch: {before} {pong['t']} {after}")
        return (after - before) / 1e6

    def close(self):
        """Returns the exit status; kills only our own child if it will not quit."""
        killed = False
        if self.proc.poll() is None:
            try:
                self.send("quit")
            except (HostError, OSError):
                pass
            end = time.perf_counter() + 20
            while self.proc.poll() is None and time.perf_counter() < end:
                pump(0.05)
            if self.proc.poll() is None:
                self.proc.kill()
                self.proc.wait(10)
                killed = True
        self.log.close()
        return {"returncode": self.proc.returncode, "killed": killed}
