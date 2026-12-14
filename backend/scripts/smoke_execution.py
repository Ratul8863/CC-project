#!/usr/bin/env python3
"""Quick API smoke for execution semantics (trusted local)."""
import json
import urllib.request

BASE = "http://127.0.0.1:3001"


def post(path, source):
    req = urllib.request.Request(
        BASE + path,
        data=json.dumps({"source": source}).encode(),
        headers={"Content-Type": "application/json"},
        method="POST",
    )
    with urllib.request.urlopen(req, timeout=60) as res:
        return json.load(res)


def main():
    cases = [
        ("exit0", "int main(void) { return 0; }\n"),
        ("exit3", "int main(void) { return 3; }\n"),
        ("syntax", "int main(void) { return 0\n"),
    ]
    for name, src in cases:
        body = post("/api/compiler/run", src)
        r = body["result"]
        print(
            name,
            "ok=",
            body.get("ok"),
            "status=",
            r.get("status"),
            "runtime=",
            r.get("runtimeExit"),
            "outcome=",
            (r.get("execution") or {}).get("outcome"),
            "run_stage=",
            r["stages"]["run"]["status"],
            "stdout_len=",
            len((r.get("execution") or {}).get("stdout") or ""),
        )


if __name__ == "__main__":
    main()
