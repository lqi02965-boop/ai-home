"""Audit staged blobs and reachable Git history without printing secret values.

Heuristic check, not proof that all sensitive information has been removed.
Reads known secrets only from explicitly excluded local configuration files.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
KEY = re.compile(r"pass(?:word)?|secret|token|(?:^|_)sk$", re.I)
ASSIGN = re.compile(r'''(?im)["']?([\w.-]*(?:password|passwd|secret|token|iamPass|WIFI_PASS|MQTT_PASSWORD)[\w.-]*)["']?\s*(?::|=|\s)\s*["']([^"'\r\n]+)["']''')
PLACEHOLDER = re.compile(r"^(?:<.*>|\$\{.*\}|your[-_ ].*|replace.*|change.*|example.*|placeholder.*|test.*|dummy.*|random-local-gateway-token|local-test-token|.*_HERE|.*_PLACEHOLDER)$", re.I)
TOKEN = re.compile(r"(?:gh[pousr]_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{30,}|AKIA[0-9A-Z]{16}|-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----)")


def git(*args):
    return subprocess.check_output(["git", "-c", "core.quotepath=false", *args], cwd=ROOT)


def known_secrets():
    result = set()
    for relative in ("firmware/User/secret_config.h", "server/config.local.json", "miniprogram/utils/cloud.local.js"):
        path = ROOT / relative
        if not path.is_file():
            continue
        text = path.read_text(encoding="utf-8-sig")
        if path.suffix == ".json":
            values = [(key, value) for key, value in json.loads(text).items() if isinstance(value, str)]
        else:
            values = ASSIGN.findall(text)
            values += re.findall(r'^\s*#define\s+(\w+)\s+"([^"\r\n]+)"', text, re.M)
        for key, value in values:
            if KEY.search(key) and len(value) >= 8 and not PLACEHOLDER.fullmatch(value):
                result.add(value.encode("utf-8"))
    return result


def blobs(history):
    objects = {}
    for record in git("ls-files", "--stage", "-z").split(b"\0"):
        if not record:
            continue
        fields, path = record.split(b"\t", 1)
        sha = fields.split()[1].decode("ascii")
        objects.setdefault(sha, set()).add("index:" + path.decode("utf-8"))
    if history:
        for record in git("rev-list", "--objects", "--all").splitlines():
            parts = record.split(b" ", 1)
            if len(parts) == 2:
                objects.setdefault(parts[0].decode("ascii"), set()).add("history:" + parts[1].decode("utf-8"))
    return objects


def audit(history):
    secrets, findings, checked = known_secrets(), [], 0
    objects = blobs(history)
    process = subprocess.Popen(["git", "cat-file", "--batch"], cwd=ROOT,
                               stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    try:
        for sha, paths in objects.items():
            process.stdin.write((sha + "\n").encode("ascii"))
            process.stdin.flush()
            header = process.stdout.readline().split()
            if len(header) != 3:
                raise RuntimeError("Unable to read Git object " + sha)
            data = process.stdout.read(int(header[2]))
            process.stdout.read(1)
            if header[1] != b"blob":
                continue
            checked += 1
            reasons = set()
            if any(value in data for value in secrets):
                reasons.add("known-local-secret")
            if b"\0" not in data:
                text = data.decode("utf-8", errors="replace")
                if TOKEN.search(text):
                    reasons.add("credential-or-private-key-pattern")
                # Mock test fixtures are checked for real secrets above, but
                # their synthetic passwords must not be treated as production secrets.
                test_fixture = all("test" in path.lower() for path in paths)
                if not test_fixture:
                    for key, value in ASSIGN.findall(text):
                        if len(value) >= 16 and not PLACEHOLDER.fullmatch(value):
                            reasons.add("review-assignment:" + key)
            if reasons:
                findings.append({"object": sha[:12], "paths": sorted(paths), "reasons": sorted(reasons)})
    finally:
        process.stdin.close()
        process.stdout.close()
        process.wait()
    return {"scope": "index+history" if history else "index", "blobs_checked": checked,
            "findings": findings, "note": "No secret values are included; heuristic audit is not a security guarantee."}


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--history", action="store_true")
    args = parser.parse_args()
    report = audit(args.history)
    print(json.dumps(report, ensure_ascii=True, indent=2))
    sys.exit(bool(report["findings"]))
