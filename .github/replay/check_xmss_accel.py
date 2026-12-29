"""Verify one XMSS accelerated backend: byte-identical KAT and a real speedup."""
import argparse
import json
import re
from pathlib import Path
from statistics import median
import subprocess
from time import perf_counter
import runpy

# Preflight runs on the height-10 member of each family: it exercises the same
# hash path as the height-20 replay target at a fraction of the keygen cost.
KINDS = {
    "shake128": {"wrapper": "gcc-xmss-xkcp", "variant": "XMSS-SHAKE_10_256",
                 "symbol": "SHAKE256"},
    "shake256": {"wrapper": "gcc-xmss-xkcp", "variant": "XMSS-SHAKE256_10_192",
                 "symbol": "SHAKE256"},
    "sha512": {"wrapper": "gcc-xmss-native", "variant": "XMSS-SHA2_10_512",
               "symbol": None},
}
MINIMUM_SPEEDUP = 1.03


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kind", required=True, choices=tuple(KINDS))
    parser.add_argument("--out", type=Path, default=Path("replay-results"))
    args = parser.parse_args()

    case = KINDS[args.kind]
    variant = case["variant"]
    repo = Path.cwd()
    helper = repo / ".github" / "replay"
    suite = runpy.run_path(str(helper / "run_xmss_libcrypto.py"))
    compilers = {"portable": "gcc", args.kind: str(helper / case["wrapper"])}

    with suite["pinned_source"](repo) as (scratch, source):
        binaries = {}
        for name, command in compilers.items():
            work = scratch / name
            work.mkdir()
            binaries[name] = suite["build_drivers"](
                work, source, ["xmss"], "fast", command, False)

        if case["symbol"]:
            defined = subprocess.check_output(["nm", binaries[args.kind]["xmss", "test"]], text=True)
            # Mach-O prefixes an underscore, ELF does not; accept either.
            present = re.search(rf"\b[Tt]\s+_?{re.escape(case['symbol'])}$", defined, re.M)
            if not present:
                raise SystemExit(
                    f"The {args.kind} binary does not carry XKCP's {case['symbol']}.")

        vectors = {}
        for name, driver in binaries.items():
            path = scratch / f"{name}.rsp"
            subprocess.run([driver["xmss", "gen"], variant, path], check=True)
            vectors[name] = path.read_bytes()
            suite["validate_vector"](vectors[name], variant)
        if vectors["portable"] != vectors[args.kind]:
            raise SystemExit(f"Portable and {args.kind} smoke vectors differ.")

        vector = scratch / "portable.rsp"
        times = {name: [] for name in binaries}
        for rep in range(3):
            order = list(binaries) if rep % 2 == 0 else list(reversed(binaries))
            for name in order:
                start = perf_counter()
                log = subprocess.check_output([binaries[name]["xmss", "test"], variant, vector])
                times[name].append(perf_counter() - start)
                suite["validate_replay"](log, variant)

    backend = "xmss-native-sha512" if args.kind == "sha512" else "xmss-xkcp-opt64"
    report = {
        "kind": args.kind,
        "backend": backend,
        "variant": variant,
        "vector_sha256": suite["sha256"](vectors["portable"]),
        "byte_identical": vectors["portable"] == vectors[args.kind],
        "median_seconds": {name: median(samples) for name, samples in times.items()},
    }
    medians = report["median_seconds"]
    report["speedup"] = medians["portable"] / medians[args.kind]
    if backend == "xmss-xkcp-opt64":
        # The pin describes the XKCP build; the native SHA-512 path vendors nothing.
        report["backend_pin"] = "79847d2922fff4470ca640dfa9de4fd9ea8be43a"
    print(json.dumps(report, indent=2))

    if report["speedup"] < MINIMUM_SPEEDUP:
        raise SystemExit(
            f"The {args.kind} backend did not demonstrate a speedup "
            f"({report['speedup']:.3f}x < {MINIMUM_SPEEDUP}x).")

    args.out.mkdir(exist_ok=True)
    (args.out / f"accel-{args.kind}.json").write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    main()
