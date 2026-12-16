#!/usr/bin/env python3
"""Copy app/signals.json into app/dashboard.html, so the dashboard stays one self-contained file
that the ESP32 can serve. Run it after every change to signals.json:  python app/embed_signals.py"""
import json, pathlib, re

here = pathlib.Path(__file__).resolve().parent
sig = json.loads((here / "signals.json").read_text(encoding="utf-8"))
blob = json.dumps(sig, ensure_ascii=False, separators=(",", ":")).replace("</", "<\\/")
page = here / "dashboard.html"
html = page.read_text(encoding="utf-8")
html, n = re.subn(r'(<script type="application/json" id="signals">).*?(</script>)',
                  lambda m: m.group(1) + "\n" + blob + "\n" + m.group(2), html, count=1, flags=re.S)
if n != 1:
    raise SystemExit("signals block not found in dashboard.html")
page.write_text(html, encoding="utf-8")
print(f"embedded {len(sig['signals'])} signals into {page.name}")
