"""Windows: py measure-home.py reborn --serial TV_IP:PORT. Only aggregate timing and resource data leave memory."""
import argparse
import json
import math
import re
import shlex
import shutil
import statistics
import subprocess
import time
from pathlib import Path

PACKAGES = dict(legacy="space.nuvio.nativelegacy", official="com.nuvio.tv", reborn="com.nuvio.reborn")


def frames(lines):
    stamps = set()
    for line in lines.splitlines():
        parts = line.split()
        if len(parts) == 3 and all(x.isdigit() for x in parts):
            t = int(parts[1])
            if 0 < t < 2**63 - 1:
                stamps.add(t)
    return stamps


def distribution(stamps):
    ts = sorted(stamps)
    gaps = sorted((b-a)/1e6 for a, b in zip(ts, ts[1:]))
    if not gaps:
        return None
    return dict(intervals=len(gaps), p50_ms=round(statistics.median(gaps), 2),
                p95_ms=round(gaps[math.ceil(.95*len(gaps))-1], 2),
                over_25ms=sum(t > 25 for t in gaps), over_50ms=sum(t > 50 for t in gaps))


def measure(args):
    package = PACKAGES[args.app]
    exe = shutil.which("adb") or str(Path("adb.exe").resolve())
    command = [exe] + (["-s", args.serial] if args.serial else []) + ["shell"]

    def shell(line):
        proc = subprocess.run(command + [line], capture_output=True, timeout=15)
        if proc.returncode:
            raise SystemExit("ADB failed. Check adb devices and TV authorization.")
        return proc.stdout.decode("utf-8", errors="replace")

    def foreground():
        # Filter on TV. Never store window titles, intents, URLs or logcat.
        if not shell("dumpsys window windows | grep -F mCurrentFocus | grep -F -c " + package + "/ || true").strip().endswith("1"):
            raise SystemExit("Open the selected app on Home and check that the TV reports mCurrentFocus.")

    foreground()
    pid = shell("pidof " + package).split()
    if not pid or not pid[0].isdigit():
        raise SystemExit("No app process")
    pid = pid[0]
    layers = shell("dumpsys SurfaceFlinger --list | grep -F " + package + "/ || true").splitlines()
    layers = [x for x in layers if re.fullmatch(r"[ A-Za-z0-9_#.:/()$\[\]-]+", x)]
    layers.sort(key=lambda x: ("SurfaceView" in x, "BLAST" in x), reverse=True)
    latency = None
    initial = set()
    for layer in layers:
        candidate = "dumpsys SurfaceFlinger --latency " + shlex.quote(layer)
        sample = frames(shell(candidate))
        if sample:
            latency = candidate
            initial = sample
            break
    shell("dumpsys gfxinfo " + package + " reset")
    directions = [20] + [22]*9 + [21]*9 + [20]*5 + [19]*5
    times = set()
    cpu = []
    start = time.monotonic()
    print("Measuring Home. Keep the same remote sequence across apps.")
    for i in range(0, len(directions), 3):
        foreground()
        if args.manual:
            time.sleep(1)
        else:
            shell(" ".join("input keyevent %d; sleep 0.16;" % code for code in directions[i:i+3]))
        if latency:
            times.update(t for t in frames(shell(latency)) if t > max(initial))
        line = shell("dumpsys cpuinfo | grep -F '" + pid + "/" + package + ":' || true")
        match = re.search(r"([0-9.]+)%\s+" + pid + "/", line)
        if match:
            cpu.append(float(match[1]))
    elapsed = time.monotonic() - start
    gfx = shell("dumpsys gfxinfo " + package)
    mem = shell("dumpsys meminfo " + pid)
    def number(pattern, data):
        m = re.search(pattern, data)
        return int(m[1]) if m else None
    result = dict(app=args.app, manual=args.manual, seconds=round(elapsed, 2),
                  surface=distribution(times), hwui_frames=number(r"Total frames rendered:\s*(\d+)", gfx),
                  hwui_janky=number(r"Janky frames:\s*(\d+)", gfx),
                  pss_kb=number(r"TOTAL PSS:\s*(\d+)", mem),
                  cpu_samples=len(cpu), cpu_mean_pct=round(statistics.mean(cpu), 1) if cpu else None)
    path = Path(args.app + time.strftime("-%Y%m%d-%H%M%S.json"))
    path.write_text(json.dumps(result, indent=2), encoding="utf8")
    print(path, result)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", choices=PACKAGES)
    parser.add_argument("--serial")
    parser.add_argument("--manual", action="store_true", help="Drive the remote yourself for 10 sampling cycles.")
    measure(parser.parse_args())
