<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/pqhedge-logo-dark.svg">
    <img src="docs/images/pqhedge-logo-light.svg" alt="pqhedge logo" width="400">
  </picture>
</p>

# pqhedge

**Post-quantum KAT golden model and bare-metal test suite**

pqhedge provides reference answers for people building or testing post-quantum cryptography. A **known-answer test (KAT)** runs an operation with fixed inputs and checks whether each byte of the result matches the expected answer. A **test vector** is one set of inputs and expected answers. For example, a key exchange test can check that both parties arrive at the same shared secret.

- **Reference implementations** give you C code to run and compare with your own implementation.
- **The test harness** generates repeatable inputs and expected answers in `.rsp` files, then reads those files and compares the results byte for byte.
- **The static-test generator** embeds the vectors for supported tests in a standalone C program. The program can run on a bare-metal target, such as a processor without an operating system or filesystem.
- **The host benchmark** records how long operations take and how much memory and code space they use on the computer running the test.

Run the test and build commands from the repository root, where the `Makefile` lives. The host tests run on a regular computer. The generated static tests provide a starting point for checking other targets.

> **Status wording.** Only ML-KEM (FIPS 203), ML-DSA (FIPS 204) and SLH-DSA (FIPS 205) are final standards here. Falcon (→ FN-DSA, FIPS 206) and HQC are
> *selected, standard pending*; the NIST additional signatures are *candidates*. Status checked on NIST's CSRC pages on 2026-10-20.

## Quick start

Start with one build and replay using a C compiler and GNU Make. On a fresh checkout, this command generates 100 vectors for ML-KEM-512 and checks key generation and both sides of the key exchange.

```bash
make test-ml-kem-512
```

A successful run is reported as `100 vectors, 0 failures`. Compiled programs are saved in `build/` and vectors in `vectors/rsp/`. If a different vector count was used earlier, a fresh checkout or `make clean clean-rsp` can be used before testing again. Both the old programs and their vectors need to be cleared because the count is set when the generator is built.

```bash
make test-all                # 23 parameter sets and two official Falcon replays, 100 vectors each
make static-test-ml-kem-512  # generate C files under vectors/static/ml-kem-512/
make help                    # list the available targets
```

Install Python 3 to generate static tests or run the result tools. The static batch runner requires Bash 4 or newer, and the host benchmark uses Linux and GNU build tools. For commands for the other test groups, platform details, and help reading failures, see [`docs/running.md`](docs/running.md).

## What is in it

A key encapsulation mechanism (KEM) lets two parties establish a shared secret. A signature lets a recipient check a message against the sender's public key. Stateful signatures also update the signing key after each use. On-ramp means a candidate family in the NIST evaluation process.

| Group | Families | Status | In `test-all` | Separate verification |
|---|---|---|:---:| --- |
| [KEM](algorithms/kem/README.md) | ML-KEM (3 variants), HQC (3) | FIPS 203 final · HQC standard pending | yes | — |
| [Standard signatures](algorithms/signatures/standard/README.md) | ML-DSA (3), SLH-DSA (12), Falcon (2) | FIPS 204 / 205 final · Falcon → FN-DSA pending | yes | — |
| | FN-DSA experimental (2) | pre-standard guess, **not** FIPS 206 | no | **2/2 dynamic and static** |
| | Falcon fixed-point experiment (2) | experimental arithmetic implementation | no | **2/2 dynamic** in each of the fixed-point and native-double modes |
| [On-ramp signatures](algorithms/signatures/onramp/README.md) | FAEST, MAYO, MQOM, QR-UOV, SDitH, SNOVA, SQIsign, UOV, HAWK, CROSS, LESS (232 variants) | NIST additional signatures: candidates | no | **232/232 dynamic and static** (Apple Clang for static) in the on-ramp suite, plus **12/12 dynamic** FAEST-decoupled |
| [Stateful signatures](algorithms/signatures/stateful/README.md) | XMSS, LMS, HSS | NIST SP 800-208 | no | [**137/137 dynamic sweep sets** (106 portable, 31 accelerated)](results/validation.md#2026-12-29-snapshot-137137-mixed-revision-coverage) |
| [Symmetric](algorithms/symmetric/README.md) | ASCON v1.2 (7) | not PQC | no | **7/7 dynamic and static** for Ascon v1.2 |
| [Legacy](algorithms/legacy/README.md) | Kyber, Dilithium, SPHINCS+ (round 3, Haraka) | pre-standard, kept for comparison | no | **6/6 dynamic and static** for ordinary Haraka, plus **6/6 in each mode** for Haraka-AES under RISC-V functional emulation. **18/24** archived trees built and self-verified standalone; 6 are source-only. |

The [validation record](results/validation.md) lists the revisions, platforms and scope of these runs.

Upstream, pinned version and licence of every family: [`docs/coverage.md`](docs/coverage.md) and [`algorithms/README.md`](algorithms/README.md).

## Results at a glance

These times come from one historical run of the C reference code on an Intel Core Ultra 7 155H under WSL2, compiled with `-O2`. The columns show milliseconds per operation and the sizes in bytes of the public key (`pk`) and the ciphertext (`ct`) or signature (`sig`). See [`results/README.md`](results/README.md) for the measurement method and full tables, and [`results/validation.md`](results/validation.md) for correctness results and vector sources.

| Variant | keygen (ms) | sign / encaps (ms) | verify / decaps (ms) | pk (B) | ct / sig (B) |
|---|---:|---:|---:|---:|---:|
| ML-KEM-768 | 0.030 | 0.031 | 0.040 | 1184 | 1088 |
| HQC-3 | 3.364 | 10.1 | 11.8 | 4514 | 8978 |
| ML-DSA-65 | 0.098 | 0.277 | 0.097 | 1952 | 3309 |
| SLH-DSA-SHA2-128f | 0.838 | 22.9 | 1.427 | 32 | 17088 |
| Falcon-512 | 10.7 | 3.583 | 0.025 | 897 | 690 |

![Median time per operation and variant, log scale](docs/figures/time_per_operation.png)

## Repository layout

```
pqhedge/
├── Makefile           every build / test / bench target (see `make help`)
├── algorithms/        the implementations, by status: kem/ signatures/{standard,onramp,stateful}/ symmetric/ legacy/
├── harness/           framework shared by all families: .rsp parser, KAT generators (PQCgenKAT_*.c), test runners (main_*.c)
├── tools/             static-test generator + registry, batch runner, benchmark (bench/), table / figure / link-check scripts
├── results/           curated measured data: sizes, benchmark, validation record, tables
├── docs/              documentation, figures/
├── vectors/           generated .rsp and static tests         (git-ignored)
├── build/             compiled binaries                       (git-ignored)
└── bench/             raw benchmark runs                      (git-ignored)
```

## Documentation

| I want to… | Read |
|---|---|
| run tests, static tests, benchmarks | [`docs/running.md`](docs/running.md) |
| know every Makefile flag and aggregate target | [`docs/makefile-flags.md`](docs/makefile-flags.md) |
| understand the generate / test model and the `.rsp` format | [`docs/kat-format.md`](docs/kat-format.md) |
| build static (bare-metal) tests and profile cycle counts | [`docs/static-tests.md`](docs/static-tests.md) |
| add a new algorithm or variant | [`docs/adding-an-algorithm.md`](docs/adding-an-algorithm.md) |
| see what each family is, where it comes from, its licence | [`docs/coverage.md`](docs/coverage.md), [`algorithms/README.md`](algorithms/README.md), each family's `UPSTREAM.md` |
| understand the harness code | [`harness/README.md`](harness/README.md) |
| find the right script | [`tools/README.md`](tools/README.md) |
| see sizes, benchmark numbers, validation record | [`results/README.md`](results/README.md), [`results/validation.md`](results/validation.md) |
| know what changed in the FIPS migration | [`docs/changelog-fips-migration.md`](docs/changelog-fips-migration.md) |

## License

This repository follows the licensing terms of the reference implementations it contains; every family folder carries its upstream licence file or
states it in its `UPSTREAM.md` (CC0, MIT, Apache-2.0 / ISC / MIT, BSD-style, public domain, depending on the family). Two things are **unconfirmed**: the
licence of the early Saarinen FIPS 205 code inside the legacy `*-s-simple` SPHINCS+ folders, and the exact upstream versions of the vendored CROSS, LESS,
HAWK, XMSS, LMS, HSS and ASCON code. Details: [`algorithms/README.md`](algorithms/README.md).

## Authors

- Alessandra Dolmeta — alessandra.dolmeta@polito.it
- Valeria Piscopo — valeria.piscopo@polito.it
