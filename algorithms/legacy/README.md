# <picture><source media="(prefers-color-scheme: dark)" srcset="../../docs/images/pqhedge-icon.svg"><img src="../../docs/images/pqhedge-icon-light.svg" alt="pqhedge" height="32" align="absmiddle"></picture> Legacy (pre-standard) code, kept for comparison

These folders preserve earlier versions of the algorithms so you can compare their test results with newer implementations. Use the standalone instructions below for archived Kyber, Dilithium and SPHINCS+ code. The Haraka families have separate Make targets listed in the table.

| Folder | What it is | Replaced by | Build targets |
|---|---|---|---|
| `Kyber-round3/ml-kem-{512,768,1024}` | CRYSTALS-Kyber round-3 reference (`pqcrystals_kyber*_ref`), previously labelled "ML-KEM" | `../kem/ML-KEM` (mlkem-native, FIPS 203) | none |
| `Dilithium-round3/ML-DSA-{2,3,5}` | CRYSTALS-Dilithium round-3 reference, previously labelled "ML-DSA" (`ML-DSA-2/3/5` are the Dilithium 2/3/5 parameter sets, the round-3 counterparts of ML-DSA-44/65/87 in security level; the sizes and KATs differ from FIPS 204) | `../signatures/standard/ML-DSA` (mldsa-native, FIPS 204) | none |
| `SPHINCSplus-round3-SHAKE/` | SPHINCS+ SHAKE reference, previously labelled "SLH-DSA" (`simple` and `robust`; the `s` sizes used an early Saarinen FIPS 205 adapter without a context string) | `../signatures/standard/SLH-DSA` (slhdsa-c, FIPS 205) | none |
| `SPHINCSplus-round3-SHA2/` | same, SHA-2 instantiation | same | none |
| `SLH-DSA-Haraka/` | SPHINCS+ with Haraka (`simple`/`robust`, `f` sizes). Haraka is **not** in FIPS 205 | none (no standard) | `make test-slhdsa-haraka`, `gen-slhdsa-haraka` |
| `SLH-DSA-Haraka-AES/` | SPHINCS+ with Haraka-AES and RISC-V `aes64esm` accelerated paths. **Not** in FIPS 205 | none | `make test-slhdsa-haraka-aes` (RISC-V host only, skipped elsewhere) |

## Sizes of the Haraka variants (generated)

<!-- BEGIN sizes:legacy -->
| Variant | pk (B) | sk (B) | ct / sig (B) |
|---|---:|---:|---:|
| HARAKAp128fsimple | 32 | 64 | 17088 |
| HARAKAp128frobust | 32 | 64 | 17088 |
| HARAKAp192fsimple | 48 | 96 | 35664 |
| HARAKAp192frobust | 48 | 96 | 35664 |
| HARAKAp256fsimple | 64 | 128 | 49856 |
| HARAKAp256frobust | 64 | 128 | 49856 |
| HARAKAAESp128fsimple | 32 | 64 | 17088 |
| HARAKAAESp128frobust | 32 | 64 | 17088 |
| HARAKAAESp192fsimple | 48 | 96 | 35664 |
| HARAKAAESp192frobust | 48 | 96 | 35664 |
| HARAKAAESp256fsimple | 64 | 128 | 49856 |
| HARAKAAESp256frobust | 64 | 128 | 49856 |
<!-- END sizes:legacy -->

## Running the archived standalone tests

In 18 of the 24 archived folders, `main.c` runs the test and `include/test_vectors_*.h` supplies its inputs and expected answers. From the repository root, run this example with a C11 compiler and a shell. The build creates a program named `test` in the variant folder.

```sh
cd algorithms/legacy/Kyber-round3/ml-kem-512
cc -O2 -std=c11 -Iinclude -I. main.c src/*.c -o test -lm
./test
```

Look for `Test Successful` at the end. The program checked the answers saved with that version. You can use the same compile and run commands inside any archived variant folder that includes `main.c`.

The `SPHINCS+-128s-simple`, `SPHINCS+-192s-simple` and `SPHINCS+-256s-simple` folders in each of the SHA2 and SHAKE trees contain source and headers for comparison, without a standalone test. For the license details of those six folders, see [`UPSTREAM.md`](UPSTREAM.md).

The standalone results are historical. The maintained Makefile checks cover the newer [ML-KEM](../kem/ML-KEM) and [standard signature](../signatures/standard/README.md) implementations and the Haraka targets listed above.

## Notes
- The archived vectors belong to these earlier implementations. The final FIPS 203, 204 and 205 implementations use different hashing or inputs and have their own expected answers.
- Haraka and Haraka-AES results and their static tests are legacy material: they are no longer part of the
  "standardized" set (`test-all`, `static-test-ds`, `tools/run_all_static_kat.sh` default expansion); they
  run only under their own targets and as extra families in `run_all_static_kat.sh`.
