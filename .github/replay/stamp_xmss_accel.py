"""Replace the reused driver's libcrypto label with the backend actually used."""
import argparse
import json
from pathlib import Path

LABELS = {
    "shake128": "xmss-xkcp-opt64",
    "shake256": "xmss-xkcp-opt64",
    "sha512": "xmss-native-sha512",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--folder", type=Path, required=True)
    parser.add_argument("--kind", required=True, choices=tuple(LABELS))
    parser.add_argument("--pin", help="XKCP revision, for the opt64 label")
    args = parser.parse_args()

    backend = LABELS[args.kind]
    stamped = []
    # The fallback receipt is the driver's own vector.json / passed.json pair;
    # its "accel" field is hard-coded to the libcrypto label, so relabel here
    # rather than editing the shared driver the libcrypto workflow depends on.
    for name in ("vector.json", "passed.json"):
        path = args.folder / name
        if not path.is_file():
            continue
        document = json.loads(path.read_text())
        document["accel"] = backend
        # The pin describes the XKCP build only; the native path vendors nothing.
        if args.pin and backend == "xmss-xkcp-opt64":
            document["backend_pin"] = args.pin
        path.write_text(json.dumps(document, indent=2) + "\n")
        stamped.append(name)

    if not stamped:
        raise SystemExit(f"No receipt found in {args.folder} to stamp.")
    print(f"{args.folder}: stamped {', '.join(stamped)} with accel={backend}")


if __name__ == "__main__":
    main()
