#!/usr/bin/env python3
"""Report how much of private-reference's LFS content the Gitea server already holds.

usage: python3 -I src/tools/privref_lfs_progress.py
Lists the committed LFS objects (git lfs ls-files), asks the server's LFS batch API (download operation) which of them
exist, and prints objects and bytes present / total. Credentials come from `git credential fill` and are never printed.
"""
import base64, json, os, subprocess, sys, urllib.request

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import PRIVATE as PR  # noqa: E402

URL = subprocess.check_output(["git", "-C", PR, "remote", "get-url", "gitea"], text=True).strip()
host = URL.split("//")[1].split("/")[0]
cred = subprocess.run(["git", "credential", "fill"], input="protocol=http\nhost=%s\n\n" % host,
                      capture_output=True, text=True, check=True).stdout
kv = dict(l.split("=", 1) for l in cred.splitlines() if "=" in l)
auth = "Basic " + base64.b64encode(("%s:%s" % (kv["username"], kv["password"])).encode()).decode()

sizes = {}
data = json.loads(subprocess.check_output(["git", "-C", PR, "lfs", "ls-files", "--json"], text=True))
for f in data.get("files", []):
    sizes[f["oid"]] = f["size"]

have_n = have_b = 0
oids = list(sizes)
for i in range(0, len(oids), 100):
    body = json.dumps({"operation": "download", "transfers": ["basic"],
                       "objects": [{"oid": o, "size": sizes[o]} for o in oids[i:i + 100]]}).encode()
    req = urllib.request.Request(URL + "/info/lfs/objects/batch", data=body, method="POST", headers={
        "Authorization": auth, "Accept": "application/vnd.git-lfs+json", "Content-Type": "application/vnd.git-lfs+json"})
    for o in json.load(urllib.request.urlopen(req, timeout=60))["objects"]:
        if "error" not in o:
            have_n += 1
            have_b += o["size"]
tot_b = sum(sizes.values())
print("LFS on server: %d / %d objects, %.2f / %.2f GB (%.0f%%)" % (have_n, len(oids), have_b / 1e9, tot_b / 1e9,
                                                                 100.0 * have_b / tot_b if tot_b else 100))
