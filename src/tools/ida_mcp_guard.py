#!/usr/bin/env python3
"""Safety guard for the ida-pro MCP server: a stdio proxy between the MCP client and idalib-mcp.

usage (MCP server command): python3 -I src/tools/ida_mcp_guard.py

Enforced here, not by convention (CLAUDE.md "Decompilers"):
- the server runs with an isolated IDAUSR (private-reference/ida-bench/idausr-clean: ida.reg only, no user plugins);
- idb_open accepts only an existing .i64 whose real path is inside private-reference/ida-bench/db/ (the approved
  working copies); executables, canonical databases and anything else are refused, so the protector's entry
  point can never be autoanalysed through MCP;
- idb_open always runs with run_auto_analysis=false and mode=force_headless, whatever the client asks;
- idb_save, patch and patch_asm are refused and hidden from tools/list; idb_close always gets save=false.
Protected Windows code: the native database holds no bytes for ineligible relocated bodies, so they cannot be
decompiled through MCP either. Refusals come back as MCP tool errors naming the rule.
"""
import json
import os
import subprocess
import sys
import threading
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
ALLOWED_DIR = (REPO / "private-reference" / "ida-bench" / "db").resolve()
IDAUSR = REPO / "private-reference" / "ida-bench" / "idausr-clean"
SERVER = [os.path.expanduser("~/Applications/ida-mcp/venv/bin/idalib-mcp"), "--stdio", "--max-workers", "1"]
BLOCKED = {"idb_save", "patch", "patch_asm"}


def check_open(args):
    """Return (args, None) with forced safe options, or (None, reason)."""
    raw = args.get("input_path")
    if not raw:
        return None, "input_path required"
    p = Path(raw).expanduser()
    try:
        real = p.resolve(strict=True)
    except OSError:
        return None, "%s does not exist" % raw
    if real.suffix.lower() != ".i64":
        return None, "only .i64 working copies may be opened (got %s); never an executable" % real.name
    if ALLOWED_DIR not in real.parents:
        return None, "only copies under %s may be opened (got %s)" % (ALLOWED_DIR, real)
    safe = dict(args, input_path=str(real), run_auto_analysis=False, mode="force_headless")
    return safe, None


def guard(msg):
    """Return (message to forward or None, error reply or None)."""
    if msg.get("method") != "tools/call":
        return msg, None
    params = msg.get("params") or {}
    name, args = params.get("name"), dict(params.get("arguments") or {})
    reason = None
    if name in BLOCKED:
        reason = "%s is disabled by ida_mcp_guard (databases are views of db/; never save or patch)" % name
    elif name == "idb_open":
        args, reason = check_open(args)
    elif name == "idb_close":
        args["save"] = False
    if reason:
        return None, {"jsonrpc": "2.0", "id": msg.get("id"), "result": {
            "content": [{"type": "text", "text": json.dumps({"error": "refused: " + reason})}], "isError": True}}
    return dict(msg, params=dict(params, arguments=args)), None


def main():
    if not (IDAUSR / "ida.reg").exists():
        sys.exit("ida_mcp_guard: isolated IDAUSR %s missing (needs ida.reg only)" % IDAUSR)
    env = dict(os.environ, IDAUSR=str(IDAUSR), IDADIR="/Applications/IDA Professional 9.5.app/Contents/MacOS")
    child = subprocess.Popen(SERVER, stdin=subprocess.PIPE, stdout=subprocess.PIPE, env=env, text=True, bufsize=1)
    lists, lock = set(), threading.Lock()

    def out(obj):
        with lock:
            sys.stdout.write(json.dumps(obj) + "\n")
            sys.stdout.flush()

    def pump():
        for line in child.stdout:
            try:
                d = json.loads(line)
            except ValueError:
                continue
            if d.get("id") in lists and isinstance(d.get("result"), dict) and "tools" in d["result"]:
                lists.discard(d["id"])
                d["result"]["tools"] = [t for t in d["result"]["tools"] if t.get("name") not in BLOCKED]
            out(d)
        os._exit(0)

    threading.Thread(target=pump, daemon=True).start()
    for line in sys.stdin:
        try:
            msg = json.loads(line)
        except ValueError:
            continue
        if msg.get("method") == "tools/list":
            lists.add(msg.get("id"))
        fwd, err = guard(msg)
        if err:
            out(err)
            continue
        child.stdin.write(json.dumps(fwd) + "\n")
        child.stdin.flush()
    child.terminate()


if __name__ == "__main__":
    main()
