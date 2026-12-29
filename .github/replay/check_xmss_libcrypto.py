"""Verify linkage and compare the two XMSS SHA-256 backends on one saved vector."""
import json
from pathlib import Path
import runpy
from statistics import median
import subprocess
from time import perf_counter

repo = Path.cwd()
helper = repo / ".github/replay"
suite = runpy.run_path(str(helper / "run_xmss_libcrypto.py"))
variant = "XMSS-SHA2_10_256"
compiler = {"portable": "gcc", "libcrypto": str(helper / "gcc-xmss-libcrypto")}
with suite["pinned_source"](repo) as (scratch, source):
    binaries = {}
    for name, command in compiler.items():
        work = scratch / name
        work.mkdir()
        binaries[name] = suite["build_drivers"](work, source, ["xmss"], "fast", command, False)
    native = binaries["libcrypto"]["xmss", "test"]
    links = subprocess.check_output(["ldd", native], text=True)
    symbols = subprocess.check_output(["nm", "-D", native], text=True)
    if "libcrypto.so" not in links or "U SHA256@" not in symbols:
        raise SystemExit("The test binary is not linked to libcrypto SHA-256.")

    vectors = {}
    for name, driver in binaries.items():
        path = scratch / f"{name}.rsp"
        subprocess.run([driver["xmss", "gen"], variant, path], check=True)
        vectors[name] = path.read_bytes()
        suite["validate_vector"](vectors[name], variant)
    if vectors["portable"] != vectors["libcrypto"]:
        raise SystemExit("Portable and native smoke vectors differ.")

    vector = scratch / "portable.rsp"
    times = {name: [] for name in binaries}
    for rep in range(3):
        order = list(binaries) if rep % 2 == 0 else list(reversed(binaries))
        for name in order:
            start = perf_counter()
            log = subprocess.check_output([binaries[name]["xmss", "test"], variant, vector])
            times[name].append(perf_counter() - start)
            suite["validate_replay"](log, variant)

report = {
    "variant": variant,
    "vector_sha256": suite["sha256"](vectors["portable"]),
    "openssl": subprocess.check_output(["openssl", "version"], text=True).strip(),
    "median_seconds": {name: median(samples) for name, samples in times.items()},
}
median_times = report["median_seconds"]
report["speedup"] = median_times["portable"] / median_times["libcrypto"]
print(json.dumps(report, indent=2))
if report["speedup"] < 1.03:
    raise SystemExit("The native backend did not demonstrate a speedup on this worker.")
output = repo / "replay-results"
output.mkdir(exist_ok=True)
(output / "backend-check.json").write_text(json.dumps(report, indent=2) + "\n")
