# <picture><source media="(prefers-color-scheme: dark)" srcset="../docs/images/pqhedge-icon.svg"><img src="../docs/images/pqhedge-icon-light.svg" alt="pqhedge" height="32" align="absmiddle"></picture> `harness/` — KAT parser, generators and test runners

The framework code shared by every algorithm family. It never contains algorithm code; each family under
[`../algorithms/`](../algorithms/README.md) is compiled *together with* the files here.

```
harness/
├── kat_parser.h / kat_parser.c   dependency-free reader/writer for NIST-style .rsp files
└── gen/
    ├── rng.c / rng.h             NIST AES-256-CTR DRBG (deterministic seed expansion; randombytes_init/randombytes)
    ├── PQCgenKAT_<kind>_<family>.c   generators: run keygen → sign/encaps → verify/decaps, write the .rsp
    └── main_<family>.c           test runners: read the .rsp, replay every operation, compare byte for byte
```

The two-phase generate/test model and the `.rsp` format are described in [`../docs/kat-format.md`](../docs/kat-format.md);
the Makefile rules that compile these files with each variant are in [`../Makefile`](../Makefile).

## `kat_parser`

- Reads one blank-line-separated block at a time into a `kat_entry_t` (up to `KAT_MAX_FIELDS` fields, each a hex-decoded
  byte string or an integer).
- `kat_entry_get()` / `kat_get_bytes()` / `kat_get_long()` look a field up by name (`"pk"`, `"sign_rnd"`, `"enc_coins"`, …)
  regardless of which algorithm wrote it, which is what lets one parser serve every signature and KEM family.
- `KAT_DATA_MAX` (4 MB per field) sizes the largest field seen across all variants; the header notes that it covers the
  classic UOV-V expanded public key (about 2.87 MB).
- `kat_fprint_comment/int/hex()` are the write-side helpers the generators use to produce `.rsp` files in the same format.

## Generators and runners by API shape

The shape names are the ones used in [`../tools/algo_registry.json`](../tools/algo_registry.json); a "shape" is the way a family
exposes randomness to the harness.

| Shape | Generator / runner | Families |
|---|---|---|
| `kem_derand` | `PQCgenKAT_kem_mlkem.c` / `main_mlkem.c` | ML-KEM |
| `kem_prng_reseed` | `PQCgenKAT_kem_hqc2025.c` / `main_hqc2025.c` | HQC |
| `ds_derand_ctx` | `PQCgenKAT_sign_mldsa.c` / `main_mldsa.c` | ML-DSA |
| `ds_derand_rnd` | `PQCgenKAT_sign_slhdsa.c` / `main_slhdsa.c` | SLH-DSA (FIPS 205), legacy Haraka SPHINCS+ |
| `ds_derand_rnd_nonce` | `PQCgenKAT_sign_falcon.c` / `main_falcon.c` | Falcon, experimental FN-DSA, experimental fixed-point Falcon |
| `ds_derand_seed` | `PQCgenKAT_sign_{xmss,lms,hss}.c` / `main_{xmss,lms,hss}.c` | XMSS, LMS, HSS |
| `ds_drbg_*`, `ds_drbg_official` | `PQCgenKAT_sign_<family>[_r3].c` / `main_<family>[_r3].c` | the on-ramp candidates (CROSS, LESS, HAWK, FAEST, MAYO, UOV, QR-UOV, SNOVA, SDitH, SQIsign, MQOM and their Round-3 ports) |
| `aead_direct`, `hash_direct` | `PQCgenKAT_{aead,hash}_ascon.c` / `main_ascon_{aead,hash}.c` | ASCON |

For FIPS-final and FN-DSA code the algorithm's own API is wrapped by a small per-variant compatibility header
(`include/api.h`, `kem.h`, `sign.h`, …) so these generators and runners stay unchanged; each family's `UPSTREAM.md`
documents the mapping.

## Parsing rules and edge cases

One test case is stored in each block of a vector file. Blank lines separate the blocks.
Field names and values are separated by `=`. Files with either LF or CRLF line endings
can be read, and the final block can be read without a trailing blank line.

| Input | How it is read |
|---|---|
| Up to 18 decimal digits | An integer, even when the digits could also be a short hexadecimal byte string |
| Other nonempty values | Hexadecimal bytes |
| Empty value | An empty byte string |
| Comment, line without `=`, or field name with at least 64 characters | Skipped |
| More than 32 fields, an odd-length hexadecimal value, or an invalid hexadecimal character | Parse error |

## Generated and reference vectors

Repeatable vectors are written by `make gen-*` and then used to check whether the
same answers are produced on replay. Extra randomness fields are stored where
needed so the operations can be replayed with the same inputs independently
of a live random number generator.

For an independent comparison, the expected output is taken from a separate
reference. The two `test-falcon-<size>-official` targets replay the published
Falcon round-3 files. Other independent comparisons and their sources are
recorded in the [validation record](../results/validation.md).

## Verifying the harness

### Parser and writer

From the repository root, compile the self-test with a C11 compiler, then run
it. The inputs and expected output were written separately from the parser and
writer. Checks are listed as `ok` or `not ok`, and a nonzero exit status is
returned if any check fails.

```sh
test_dir=$(mktemp -d)
cc -O2 -std=c11 -Wall -Wextra -o "$test_dir/test_kat_parser" \
   harness/test_kat_parser.c harness/kat_parser.c
(cd "$test_dir" && ./test_kat_parser)
```

### Reproducible generation

```sh
harness/check_determinism.sh -n 5 mlkem  # short sample
harness/check_determinism.sh             # 100 vectors per variant in the default families
```

Two sets of vectors are generated from scratch in separate directories. The
check is passed when the requested number of records is found in each file
and the two sets are byte-identical. The generated files can be kept with
`-k`. Files and logs are kept automatically if a comparison fails.

## Coverage of `make test-all`

The aggregate covers 23 variants of ML-KEM, ML-DSA, SLH-DSA, Falcon and HQC,
plus two official Falcon replays. At the default of 100 vectors per test,
2,500 vectors are expected. Separate targets are provided for other groups
and the stateful parameter sweeps. See [Makefile flags and targets](../docs/makefile-flags.md).
