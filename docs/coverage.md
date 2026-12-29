# <picture><source media="(prefers-color-scheme: dark)" srcset="images/pqhedge-icon.svg"><img src="images/pqhedge-icon-light.svg" alt="pqhedge" height="32" align="absmiddle"></picture> What is covered

Every algorithm family in the repository, its standardization status, upstream pin, inclusion in `make test-all`, and results from separate runs.
Per-family detail: [`../algorithms/README.md`](../algorithms/README.md).


| Family | Category | Spec and status | Variants | Upstream (pinned) | In `test-all`? | Separate verification |
|---|---|---|---:|---|---| --- |
| ML-KEM | [KEM](../algorithms/kem/README.md) | FIPS 203, **final** | 3 | [mlkem-native](https://github.com/pq-code-package/mlkem-native) `v2.0.0` (`d1b2fe78`) | yes | — |
| ML-DSA | [standard signatures](../algorithms/signatures/standard/README.md) | FIPS 204, **final** | 3 | [mldsa-native](https://github.com/pq-code-package/mldsa-native) `v2.0.0` (`834a90d5`) | yes | — |
| SLH-DSA | standard signatures | FIPS 205, **final** | 12 | [slhdsa-c](https://github.com/pq-code-package/slhdsa-c) `174c02e4` | yes | — |
| HQC | KEM | selected 2025, **standard pending** (no draft number confirmed) | 3 | [pqc-hqc/hqc](https://gitlab.com/pqc-hqc/hqc) `v5.0.0` (`f46e542`) | yes (labelled pending) | — |
| Falcon | standard signatures | round 3, **basis of FN-DSA (FIPS 206, not final)** | 2 | [falcon-round3](https://falcon-sign.info/falcon-round3.zip) (package SHA-256 `d625407d`) | yes (labelled pending) | — |
| Falcon fixed-point (experimental) | standard signatures | fixed-point prototype, not FN-DSA, not wire-compatible with round-3 Falcon | 2 | artifact of the fixed-point Falcon paper (URL / commit not recorded) | no | **2/2 dynamic** in each of the fixed-point and native-double modes |
| FN-DSA (experimental) | standard signatures | pre-standard best guess, **not FIPS 206** | 2 | [c-fn-dsa](https://github.com/pornin/c-fn-dsa) `1b858880` | no | **2/2 dynamic and static** |
| FAEST, MAYO, MQOM, QR-UOV, SDitH, SNOVA, SQIsign, UOV | [on-ramp](../algorithms/signatures/onramp/README.md) | NIST additional signatures: **round-3 candidates** | 232 across all on-ramp rows (+ 12 FAEST-decoupled) | per family, see the on-ramp README | no | **232/232 dynamic and static** (Apple Clang for static) in the on-ramp suite, plus **12/12 dynamic** FAEST-decoupled |
| HAWK | on-ramp | round-3 candidate, **withdrawn by its team** (NIST page) | 3 | [hawk-sign/dev](https://github.com/hawk-sign/dev) (closest match `1b9fef52`) | no | Included in the 232-variant on-ramp suite result above |
| CROSS, LESS | on-ramp, `round2-only/` | round 2 only (not among the nine round-3 candidates) | 18 + 7 | [CROSS](https://github.com/CROSS-signature/CROSS-implementation) (closest match `v2.0`), [LESS](https://github.com/less-sig/LESS) (closest match `v2.0.0`) | no | Included in the 232-variant on-ramp suite result above |
| XMSS, LMS, HSS | [stateful](../algorithms/signatures/stateful/README.md) | NIST SP 800-208, final | 3 defaults (+134 via sweeps) | [xmss-reference](https://github.com/XMSS/xmss-reference), Cisco [hash-sigs](https://github.com/cisco/hash-sigs) (closest matches, not verified pins) | no | [**137/137 dynamic sweep sets** (106 portable, 31 accelerated)](../results/validation.md#2026-12-29-snapshot-137137-mixed-revision-coverage) (XMSS 77/77, LMS 20/20, HSS 40/40) |
| ASCON | [symmetric](../algorithms/symmetric/README.md) | Ascon **v1.2** code; SP 800-232 (final) defines different functions | 7 | [ascon-c](https://github.com/ascon/ascon-c) (closest match `v1.2.5`) | no | **7/7 dynamic and static** for Ascon v1.2 |
| Kyber, Dilithium, SPHINCS+ round 3; SPHINCS+ Haraka and Haraka-AES | [legacy](../algorithms/legacy/README.md) | pre-standard, kept for comparison | 24 archived, 12 maintained legacy | [Closest upstream versions](../algorithms/legacy/UPSTREAM.md) | no | **6/6 dynamic and static** for ordinary Haraka, plus **6/6 in each mode** for Haraka-AES under RISC-V functional emulation. **18/24** archived trees built and self-verified standalone; 6 are source-only. |

`make test-all` covers exactly 23 variants: ML-KEM 3, ML-DSA 3, SLH-DSA 12, Falcon 2, HQC 3 (plus the two replays of the official Falcon round-3 KAT files).
The [validation record](../results/validation.md) gives the tested revisions, environments and limits of each result.

For maintained families outside `test-all`, see the [aggregate targets and flags](makefile-flags.md). The [legacy guide](../algorithms/legacy/README.md) covers archived code and the separate Haraka targets.
