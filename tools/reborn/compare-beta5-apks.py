"""Compare compiled APK content without exposing credentials or signing material."""
import hashlib, json, pathlib, re, zipfile
root = pathlib.Path("apk-audit")
def inventory(path):
    result = {}
    with zipfile.ZipFile(path) as z:
        for entry in z.infolist():
            if entry.is_dir():
                continue
            # No contents, URL strings, configuration values, or credentials in reports.
            h = hashlib.sha256()
            with z.open(entry) as f:
                for chunk in iter(lambda: f.read(1024*1024), b""):
                    h.update(chunk)
            result[entry.filename] = {"size": entry.file_size, "sha256": h.hexdigest(), "compressed": entry.compress_size}
    return result
official, control = [inventory(root / name) for name in ("official.apk", "control.apk")]
def group(name):
    if name.startswith("lib/"): return "native"
    if re.fullmatch(r"classes\d*\.dex",name): return "dex"
    if name.startswith("META-INF/"): return "metadata"
    if name.startswith("assets/"): return "assets"
    return "other"
different = []
counts = {}
for name in sorted(set(official) | set(control)):
    a,b = official.get(name),control.get(name)
    status = "same" if a and b and a["sha256"] == b["sha256"] else ("only control" if a is None else "only official" if b is None else "different")
    g = group(name)
    counts.setdefault(g,{}).setdefault(status,0)
    counts[g][status]+=1
    if status != "same":
        different.append({"name":name,"group":g,"status":status,"official":a,"control":b})
report = {"official_apk_bytes":(root/"official.apk").stat().st_size,"control_apk_bytes":(root/"control.apk").stat().st_size,"counts":counts,"native_inventory":[{"name":n,"official":official.get(n),"control":control.get(n)} for n in sorted(set(official)|set(control)) if n.startswith("lib/")],"differences":different}
(root/"report.json").write_text(json.dumps(report,indent=2))
print(json.dumps(counts,indent=2))
for x in different:
    if x["group"]=="native" or x["name"]=="AndroidManifest.xml":
        print(x["status"],x["name"],x["official"]["size"] if x["official"] else "-",x["control"]["size"] if x["control"] else "-")
print("Binary differences do not by themselves establish playback causality.")
