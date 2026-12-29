#!/usr/bin/env python3
"""Run one-vector stateful signature KATs from the pinned pqhedge source."""

import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
from contextlib import contextmanager
import hashlib
import io
from itertools import zip_longest
import json
import os
from pathlib import Path
import platform
import re
import subprocess
import sys
import tempfile
import zipfile


REVISION = "341be9bf4a0615de9251b82484b82300ee652267"
BASE_REVISION = "07949beb47ccf75b9dc03e8e002f37f074dcff6d"
COUNTS = {"fast": {"lms": 8, "hss": 16, "xmss": 49},
          "slow": {"lms": 12, "hss": 24}}
CHECKPOINT_STREAMS = ("lead", "independent", "owner")
RESULT_SCHEMA = 1
RECORD_FIELDS = {
    b"count", b"seed", b"keypair_seed", b"mlen", b"msg", b"pk", b"sk", b"smlen", b"sm",
}

# The selectors are compiled in the same translation unit as the stock drivers.
# The Makefile supplies the original sources, include paths and sweep flags.
SELECTOR = r'''
#define main original_sweep_main
#include UPSTREAM_SOURCE
#undef main

#ifdef SELECT_XMSS
typedef const char *selected_variant;
#define VARIANT_NAME(variant) (variant)
#define AT_INDEX(i) VARIANT_TABLE[i]
#else
typedef const hss_named_variant_t *selected_variant;
#define VARIANT_NAME(variant) ((variant)->name)
#define AT_INDEX(i) (&VARIANT_TABLE[i])
#endif

int main(int argc, char **argv)
{
    int list = argc == 2 && strcmp(argv[1], "--list") == 0;
    if (!list && argc != 3) {
        fprintf(stderr, "usage: %s --list | VARIANT VECTOR.rsp\n", argv[0]);
        return 2;
    }
    for (int i = 0; i < VARIANT_COUNT; i++) {
        selected_variant variant = AT_INDEX(i);
        const char *name = VARIANT_NAME(variant);
        if (list) {
            char safe[64];
            if (strlen(name) >= sizeof safe)
                return 2;
            sanitize(safe, name);
            printf("%s\t%s\n", name, safe);
        } else if (strcmp(argv[1], name) == 0) {
#ifdef SELECT_GENERATOR
            FILE *fp = fopen(argv[2], "wx");
            if (fp == NULL) {
                perror(argv[2]);
                return 1;
            }
            int status = gen_one(variant, fp);
            return fclose(fp) == 0 ? status : 1;
#else
            return test_one(variant, argv[2]);
#endif
        }
    }
    if (list)
        return 0;
    fprintf(stderr, "unknown variant: %s\n", argv[1]);
    return 2;
}
'''


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def atomic_write(path, data):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as handle:
        temporary = Path(handle.name)
        try:
            handle.write(data)
            handle.close()
            temporary.replace(path)
        finally:
            temporary.unlink(missing_ok=True)


def write_json(path, document):
    atomic_write(path, (json.dumps(document, indent=2) + "\n").encode())


def read_json(path):
    if path.is_file():
        return json.loads(path.read_text())
    return {}


def clean_make_environment():
    env = os.environ.copy()
    for key in ("MAKEFLAGS", "MFLAGS", "GNUMAKEFLAGS", "MAKEOVERRIDES", "CFLAGS"):
        env.pop(key, None)
    env["LC_ALL"] = "C"
    return env


@contextmanager
def pinned_source(repo):
    with tempfile.TemporaryDirectory(prefix="pqhedge-variant-") as temporary:
        work = Path(temporary).resolve()
        source = work / "source"
        source.mkdir()
        git = ["git", "-C", str(repo)]
        entries = subprocess.check_output(
            [*git, "ls-tree", "-r", "-z", REVISION, "Makefile", "harness", "algorithms/signatures/stateful"],
        ).split(b"\0")
        items = []
        for entry in filter(None, entries):
            meta, name = entry.split(b"\t", 1)
            mode, object_type, oid = meta.split()
            if mode != b"100644" or object_type != b"blob":
                raise RuntimeError(f"Unexpected source file type for {os.fsdecode(name)}")
            items.append((oid, name))
        objects = io.BytesIO(subprocess.check_output(
            [*git, "cat-file", "--batch"], input=b"".join(oid + b"\n" for oid, _ in items),
        ))
        for oid, name in items:
            fields = objects.readline().split()
            if len(fields) != 3 or fields[:2] != [oid, b"blob"]:
                raise RuntimeError(f"Missing pinned source file {os.fsdecode(name)}")
            size = int(fields[2])
            content = objects.read(size)
            if len(content) != size or objects.read(1) != b"\n":
                raise RuntimeError(f"Incomplete Git blob for {os.fsdecode(name)}")
            path = source / os.fsdecode(name)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(content)
        yield work, source


def build_drivers(work, source, families, tier, cc, lists_only):
    overlay = work / "gen"
    overlay.mkdir()
    for name in ("rng.h", "rng.c"):
        (overlay / name).symlink_to(source / "harness" / "gen" / name)
    drivers = {}
    targets = []
    suffix = "check_slow" if tier == "slow" else "check"
    for family in families:
        table = f"{family}_variant_{tier}"
        table_symbol = table + "_names" if family == "xmss" else table
        for mode, filename in (("gen", f"PQCgenKAT_sign_{family}.c"), ("test", f"main_{family}.c")):
            if lists_only and mode == "test":
                continue
            wrapper = (
                f'#define UPSTREAM_SOURCE "{source / "harness" / "gen" / filename}"\n'
                f"#define VARIANT_TABLE {table_symbol}\n"
                f"#define VARIANT_COUNT {table}_count\n"
            )
            if family == "xmss":
                wrapper += "#define SELECT_XMSS 1\n"
            if mode == "gen":
                wrapper += "#define SELECT_GENERATOR 1\n"
            (overlay / filename).write_text(wrapper + SELECTOR)
            executable = work / "build" / f"{mode}_{family}_{suffix}"
            targets.append(str(executable))
            drivers[family, mode] = executable
    built = subprocess.run(
        ["make", "-s", "-C", str(source), f"GENDIR={overlay}", f"BUILD={work / 'build'}",
         f"RSPDIR={work / 'vectors'}", f"CC={cc}", "CFLAGS=-O3 -std=gnu11 -msha -msse4.1 -mssse3 -DHSS_USE_PTHREADS -pthread", "CHECK_KATNUM=1", "KATNUM=1", "MLEN=33",
         "RUN_KEYGEN=1", "RUN_SIGN=1", "RUN_VERIFY=1", *targets],
        env=clean_make_environment(), stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
    )
    if built.returncode:
        raise RuntimeError(built.stdout.decode(errors="replace"))
    if built.stdout:
        print(built.stdout.decode(errors="replace"), end="", file=sys.stderr, flush=True)
    if not lists_only:
        for family in families:
            disassembly = subprocess.check_output(["objdump", "-d", drivers[family, "test"]])
            if b"sha256rnds2" not in disassembly:
                raise RuntimeError(f"SHA-NI instructions were not emitted for {family}")
    return drivers


def list_cases(drivers, families, tier):
    selections = []
    for family in families:
        lines = subprocess.check_output([drivers[family, "gen"], "--list"], text=True).splitlines()
        cases = []
        for line in lines:
            name, safe = line.split("\t")
            if not re.fullmatch(r"[A-Za-z0-9_.-]+", safe):
                raise RuntimeError(f"Invalid result directory name for {name}")
            cases.append((family, name, safe))
        if len(cases) != COUNTS[tier][family] or len({case[2] for case in cases}) != len(cases):
            raise RuntimeError(f"Unexpected {family} {tier} variant table")
        selections.append(cases)
    return [case for row in zip_longest(*selections) for case in row if case is not None]


def validate_vector(data, name):
    fields = re.findall(rb"^([a-z_]+) = ([^\r\n]*)$", data, re.MULTILINE)
    values = dict(fields)
    if (not data.startswith(f"# {name}\n\n".encode()) or not data.endswith(b"\n\n")
        or len(fields) != len(RECORD_FIELDS) or set(values) != RECORD_FIELDS
        or values[b"count"] != b"0" or values[b"mlen"] != b"33"):
        raise ValueError(f"{name} does not contain one complete sweep vector")
    for field in (b"seed", b"keypair_seed", b"msg", b"pk", b"sk", b"sm"):
        if not re.fullmatch(rb"(?:[0-9A-Fa-f]{2})+", values[field]):
            raise ValueError(f"{name} contains an invalid hexadecimal {field.decode()} field")
    if (len(values[b"seed"]) != 96 or len(values[b"msg"]) != 66
        or len(values[b"sm"]) != 2 * int(values[b"smlen"])):
        raise ValueError(f"{name} contains a vector with incorrect lengths")


def validate_replay(data, name):
    expected = (
        f"=== Results for {name} ===\n"
        "  Keygen : 1 pass, 0 fail\n"
        "  Sign   : 1 pass, 0 fail\n"
        "  Verify : 1 pass, 0 fail\n"
        "  Total  : 1 vectors, 0 failures\n"
    ).encode()
    if data.count(expected) != 1:
        raise ValueError(f"{name} did not produce one passing keygen, sign and verify replay")


def checkpoint_entries(checkpoint):
    if checkpoint is None:
        return {}
    with zipfile.ZipFile(checkpoint) as archive:
        manifest = json.loads(archive.read("manifest.json"))
    if manifest["revision"] != REVISION or manifest["check_katnum"] != 1:
        raise ValueError("Checkpoint revision or vector count differs from the runner")
    files = manifest["files"]
    entries = {entry["path"]: entry["sha256"] for entry in files if entry["records"] == 1}
    if len(entries) != len(files):
        raise ValueError("Checkpoint includes duplicate paths or records other than one per case")
    return entries


def run_command(argv, log_path):
    result = subprocess.run(argv, env={**os.environ, "LC_ALL": "C", "KATNUM": "1"},
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    atomic_write(log_path, result.stdout)
    if result.returncode:
        raise RuntimeError(f"Exit {result.returncode}. See {log_path}")
    return result.stdout


def run_case(case, tier, drivers, settings):
    family, name, safe = case
    folder = settings["output"] / tier / family / safe
    folder.mkdir(parents=True, exist_ok=True)
    vector = folder / f"{safe}.rsp"
    replay_log = folder / "replay.log"
    receipt_path = folder / "vector.json"
    result_path = folder / "passed.json"
    expected = {"schema": RESULT_SCHEMA, "revision": REVISION, "tier": tier,
                "family": family, "variant": name, "records": 1,
                "base_revision": BASE_REVISION, "accel": "sha-ni+pthread"}
    receipt = read_json(receipt_path)
    receipt_ok = all(receipt.get(key) == value for key, value in expected.items())
    if vector.is_file() and receipt_ok:
        data = vector.read_bytes()
        validate_vector(data, name)
        if sha256(data) != receipt["vector_sha256"]:
            raise ValueError(f"{vector} differs from its saved checksum")
        result = read_json(result_path)
        if all(result.get(key) == value for key, value in expected.items()):
            if result["vector_sha256"] != receipt["vector_sha256"] or not replay_log.is_file():
                raise ValueError(f"{folder} is missing its original replay evidence")
            log = replay_log.read_bytes()
            if sha256(log) != result["replay_sha256"]:
                raise ValueError(f"{replay_log} differs from its saved checksum")
            validate_replay(log, name)
            return "already verified"
    else:
        member = f"{settings['checkpoint_stream']}/{family}/{safe}.rsp"
        if tier == "slow" and member in settings["checkpoint_entries"]:
            with zipfile.ZipFile(settings["checkpoint"]) as archive:
                data = archive.read(member)
            if sha256(data) != settings["checkpoint_entries"][member]:
                raise ValueError(f"Checkpoint checksum mismatch for {member}")
            origin = {"checkpoint_member": member}
        else:
            print(f"{name}: generating one test vector.", flush=True)
            with tempfile.TemporaryDirectory(prefix="pqhedge-vector-") as scratch:
                generated = Path(scratch) / f"{safe}.rsp"
                run_command([drivers[family, "gen"], name, generated], folder / "generate.log")
                data = generated.read_bytes()
            origin = {"generated_on": settings["environment"]}
        validate_vector(data, name)
        receipt = {**expected, **origin, "vector_sha256": sha256(data)}
        atomic_write(vector, data)
        write_json(receipt_path, receipt)

    print(f"{name}: replaying the saved test vector.", flush=True)
    log = run_command([drivers[family, "test"], name, vector], replay_log)
    validate_replay(log, name)
    write_json(result_path, {**receipt, "replayed_on": settings["environment"],
                             "replay_sha256": sha256(log)})
    return "verified"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, required=True, help="Git repository containing the pinned SHA")
    parser.add_argument("--out", type=Path, help="Persistent result directory")
    parser.add_argument("--family", action="append", choices=tuple(COUNTS["slow"]))
    parser.add_argument("--variant", action="append", help="Exact variant name, repeated as needed")
    parser.add_argument("--tier", choices=tuple(COUNTS), default="slow")
    parser.add_argument("--jobs", type=int, default=1, help="Maximum simultaneous CPU replays")
    parser.add_argument("--cc", default="cc")
    parser.add_argument("--list", action="store_true", help="List case names without generating vectors")
    parser.add_argument("--checkpoint", type=Path, help="Previously saved sweep checkpoint ZIP")
    parser.add_argument("--checkpoint-stream", choices=CHECKPOINT_STREAMS, default="lead")
    args = parser.parse_args()
    if args.jobs < 1 or not args.list and args.out is None:
        parser.error("Pass a positive --jobs and an --out directory for a sweep.")
    if args.tier != "slow" or not args.family or any(family not in ("hss", "lms") for family in args.family):
        parser.error("Select LMS or HSS slow cases for the SHA-NI build.")
    families = list(dict.fromkeys(args.family))
    with pinned_source(args.repo.resolve()) as (work, source):
        drivers = build_drivers(work, source, families, args.tier, args.cc, args.list)
        cases = list_cases(drivers, families, args.tier)
        if args.variant:
            missing = set(args.variant) - {case[1] for case in cases}
            if missing:
                parser.error(f"Unknown {args.tier} variants: {', '.join(sorted(missing))}")
            cases = [case for case in cases if case[1] in args.variant]
        if args.list:
            for family, name, _ in cases:
                print(f"{family}\t{name}")
            return 0

        settings = {
            "output": args.out.resolve(),
            "checkpoint": args.checkpoint,
            "checkpoint_stream": args.checkpoint_stream,
            "checkpoint_entries": checkpoint_entries(args.checkpoint),
            "environment": {
                "platform": platform.platform(),
                "compiler": subprocess.check_output([args.cc, "--version"], text=True).splitlines()[0],
            },
        }
        passed = 0
        with ThreadPoolExecutor(max_workers=args.jobs) as workers:
            pending = {workers.submit(run_case, case, args.tier, drivers, settings): case for case in cases}
            for task in as_completed(pending):
                _, name, _ = pending[task]
                try:
                    print(f"{name}: {task.result()}", flush=True)
                    passed += 1
                except (OSError, ValueError, RuntimeError, KeyError) as error:
                    print(f"{name}: failed: {error}", flush=True)
        print(f"{passed}/{len(cases)} selected {args.tier} cases passed replay.", flush=True)
        return 0 if passed == len(cases) else 1


if __name__ == "__main__":
    raise SystemExit(main())
