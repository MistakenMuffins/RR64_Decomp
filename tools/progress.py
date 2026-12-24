"""Write docs/progress.html (interactive) and docs/progress.svg (for the README): a treemap
of every function, coloured by match status.

    python -I tools/progress.py

Reads symbol_addrs.txt (names, addresses, sizes), roadrash64.yaml (which ROM ranges are C)
and src/**/*.c (INCLUDE_ASM = parked). The page holds only names, addresses and sizes: no ROM data.
Run it after each batch and commit both files.
"""
import json, re
from datetime import date
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAIN_VRAM = 0x7FFFF400          # main segment: vram = rom + this
LIB_START = 0x800878B0          # libultra / libc from here on (sqrtf, gu*, os*)
STUB = (0x80008630, 0x8000D0C0)  # SN Systems' debugger stub: not game code either
LIB_NAME = re.compile(r"^(os|__|gu|al[A-Z]|_)")


def pieces():
    """(vram start, vram end, kind, name) for each code piece of the main segment."""
    text = (ROOT / "roadrash64.yaml").read_text(encoding="utf-8")
    rows = re.findall(r"^\s*- \[(0x[0-9A-Fa-f]+), (\w+)(?:, ([\w/]+))?\]", text, re.M)
    out = []
    started = False
    for i, (rom, kind, name) in enumerate(rows):
        if kind == "asm" and int(rom, 16) == 0x9230:
            started = True
        if not started or kind in ("rodata", ".rodata", "hasm"):
            continue
        if kind in ("data", ".data"):
            break
        end = int(rows[i + 1][0], 16)
        out.append((int(rom, 16) + MAIN_VRAM, end + MAIN_VRAM, kind, name))
    return out


def parked():
    names = set()
    for f in (ROOT / "src").glob("**/*.c"):
        names |= set(re.findall(r'INCLUDE_ASM\("[^"]+",\s*(\w+)\)', f.read_text(encoding="utf-8")))
    return names


def functions():
    out = []
    for line in (ROOT / "symbol_addrs.txt").read_text(encoding="utf-8").splitlines():
        m = re.match(r"(\w+) = 0x([0-9A-Fa-f]+);.*type:func size:0x([0-9A-Fa-f]+)", line)
        if m:
            out.append((m.group(1), int(m.group(2), 16), int(m.group(3), 16)))
    return out


def main():
    ps, park = pieces(), parked()
    groups = {}
    order = []
    for name, vram, size in functions():
        piece = next((p for p in ps if p[0] <= vram < p[1]), None)
        if piece is None:
            continue                      # entry stub etc.
        if vram >= LIB_START or (piece[2] != "c" and LIB_NAME.match(name)):   # our C counts whatever its name (__MusInt...)
            status, group = "lib", "library (libultra, libc)"
        elif STUB[0] <= vram < STUB[1] and piece[2] == "asm":
            status, group = "lib", "SN Systems' debugger stub"
        elif piece[2] == "c":
            status = "parked" if name in park else "matched"
            group = "n_audio" if "/n_audio/" in piece[3] else piece[3].split("/")[-1]   # physics/bike -> bike
        else:
            status = "asm"
            group = f"asm {piece[0]:08X}"
        if group not in groups:
            groups[group] = []
            order.append(group)
        groups[group].append({"n": name, "a": f"{vram:08X}", "s": size, "t": status})

    game = [f for g in order for f in groups[g] if f["t"] != "lib"]
    tot = {k: sum(f["s"] for f in game if f["t"] == k) for k in ("matched", "parked", "asm")}
    cnt = {k: sum(1 for f in game if f["t"] == k) for k in ("matched", "parked", "asm")}
    data = {
        "date": date.today().isoformat(),
        "bytes": tot, "count": cnt,
        "groups": [{"g": g, "f": groups[g]} for g in order],
    }
    all_bytes = sum(tot.values())
    pct = 100 * tot["matched"] / all_bytes
    html = PAGE.replace("/*DATA*/", json.dumps(data, separators=(",", ":")))
    (ROOT / "docs" / "progress.html").write_text(html, encoding="utf-8", newline="\n")
    svg = make_svg(data, pct)
    (ROOT / "docs" / "progress.svg").write_text(svg, encoding="utf-8", newline="\n")
    print(f"game code: {percent(pct)} matched ({tot['matched']:#x} of {all_bytes:#x} bytes), "
          f"{cnt['matched']} of {sum(cnt.values())} functions; {cnt['parked']} parked")


def percent(pct):
    """Two decimals, rounded down, so that it only says 100% when nothing is missing."""
    return "100%" if pct == 100 else f"{int(pct * 100) / 100:.2f}%"


def squarify(vals, x, y, w, h):
    """Squarified treemap: vals sorted descending; returns (x, y, w, h) per value."""
    out, total = [], sum(vals)
    scale = w * h / total
    i = 0
    while i < len(vals):
        side = min(w, h)
        row, row_sum, best = [], 0.0, float("inf")
        while i + len(row) < len(vals):
            v = vals[i + len(row)] * scale
            t = row_sum + v
            worst = max(side * side * max(row + [v]) / (t * t), t * t / (side * side * min(row + [v])))
            if worst > best:
                break
            best, row, row_sum = worst, row + [v], t
        thick = row_sum / side
        off = 0.0
        for v in row:
            ln = v / thick
            out.append((x, y + off, thick, ln) if w >= h else (x + off, y, ln, thick))
            off += ln
        if w >= h:
            x, w = x + thick, w - thick
        else:
            y, h = y + thick, h - thick
        i += len(row)
    return out


SVG_COLOURS = {"matched": "#3fb950", "parked": "#d29922", "asm": "#30363d"}


def make_svg(data, pct):
    """A static treemap (game code only) that GitHub can show as an image in the README."""
    W, H, TOP = 1000, 600, 64
    b, c = data["bytes"], data["count"]
    total = sum(b.values())
    groups = [g for g in data["groups"] if g["f"][0]["t"] != "lib"]
    groups.sort(key=lambda g: -sum(f["s"] for f in g["f"]))
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" '
           'font-family="system-ui, -apple-system, Segoe UI, sans-serif">',
           f'<rect width="{W}" height="{H}" fill="#0d1117"/>',
           f'<text x="12" y="26" fill="#e6edf3" font-size="18" font-weight="600">'
           f'Road Rash 64 decomp: {percent(pct)} of game code matched</text>',
           f'<text x="12" y="46" fill="#8b949e" font-size="12">{c["matched"]:,} of '
           f'{sum(c.values()):,} functions matched, {c["parked"]} parked · {data["date"]} · '
           'not included, kept as assembly: libultra and libc, SN Systems\' debugger stub</text>']
    bx = 12
    for k in ("matched", "parked"):
        bw = (W - 24) * b[k] / total
        out.append(f'<rect x="{bx:.1f}" y="52" width="{bw:.1f}" height="6" fill="{SVG_COLOURS[k]}"/>')
        bx += bw
    out.append(f'<rect x="{bx:.1f}" y="52" width="{W - 12 - bx:.1f}" height="6" fill="#30363d"/>')
    rects = squarify([sum(f["s"] for f in g["f"]) for g in groups], 0, TOP, W, H - TOP)
    labels = []
    for g, (x, y, w, h) in zip(groups, rects):
        fs = sorted(g["f"], key=lambda f: -f["s"])
        for f, (fx, fy, fw, fh) in zip(fs, squarify([f["s"] for f in fs], x + 1, y + 1, w - 2, h - 2)):
            out.append(f'<rect x="{fx:.1f}" y="{fy:.1f}" width="{fw:.1f}" height="{fh:.1f}" '
                       f'fill="{SVG_COLOURS[f["t"]]}" stroke="#0d1117" stroke-width="0.5"/>')
        out.append(f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" fill="none" '
                   'stroke="#0d1117" stroke-width="2"/>')
        if w > 70 and h > 16:
            labels.append(f'<text x="{x + 4:.1f}" y="{y + 13:.1f}" fill="#fff" font-size="11" '
                          f'font-weight="600" stroke="#0d1117" stroke-width="3" paint-order="stroke">{g["g"]}</text>')
    out += labels
    out.append("</svg>\n")
    return "\n".join(out)


PAGE = r"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Road Rash 64 decomp progress</title>
<style>
  :root { --matched:#3fb950; --parked:#d29922; --asm:#30363d; --lib:#30363d; --bg:#0d1117; --fg:#e6edf3; --dim:#8b949e; }
  * { box-sizing: border-box; }
  body { margin:0; background:var(--bg); color:var(--fg); font:14px/1.4 system-ui, sans-serif; }
  header { padding:16px 20px 8px; }
  h1 { font-size:20px; margin:0 0 4px; }
  .sub { color:var(--dim); }
  .bar { display:flex; height:14px; border-radius:7px; overflow:hidden; margin:10px 0 6px; background:var(--asm); max-width:900px; }
  .bar div { height:100%; }
  .legend { display:flex; gap:18px; flex-wrap:wrap; color:var(--dim); font-size:13px; }
  .legend span::before { content:""; display:inline-block; width:10px; height:10px; border-radius:2px; margin-right:6px; background:var(--c); vertical-align:-1px; }
  label { color:var(--dim); font-size:13px; cursor:pointer; }
  #map { position:relative; margin:8px 20px 20px; height:calc(100vh - 150px); min-height:420px; }
  .grp { position:absolute; border:1px solid var(--bg); overflow:hidden; }
  .grp > b { position:absolute; left:3px; top:1px; font-size:11px; font-weight:600; color:#fff; text-shadow:0 0 3px #000, 0 0 3px #000; pointer-events:none; z-index:1; white-space:nowrap; }
  .fn { position:absolute; border:1px solid rgba(13,17,23,.55); }
  .fn:hover { outline:2px solid #fff; z-index:2; }
  .matched { background:var(--matched); } .parked { background:var(--parked); }
  .asm { background:var(--asm); } .lib { background:var(--lib); }
  #tip { position:fixed; pointer-events:none; background:#161b22; border:1px solid #30363d; border-radius:6px; padding:6px 9px; font-size:12px; display:none; z-index:9; white-space:nowrap; }
</style>
</head>
<body>
<header>
  <h1>Road Rash 64 decomp: <span id="pct"></span> of game code matched</h1>
  <div class="sub" id="sub"></div>
  <div class="bar" id="bar"></div>
  <div class="legend">
    <span style="--c:var(--matched)">matched C</span>
    <span style="--c:var(--parked)">parked (asm inside a C file)</span>
    <span style="--c:#484f58">not started (asm)</span>
    <span style="--c:var(--lib)">not game code (assembly)</span>
    <label><input type="checkbox" id="showlib"> show it</label>
  </div>
</header>
<div id="map"></div>
<div id="tip"></div>
<script>
const D = /*DATA*/;
const fmt = n => n.toLocaleString("en-US");
const B = D.bytes, C = D.count, total = B.matched + B.parked + B.asm;
document.getElementById("pct").textContent = B.matched === total ? "100%" :
  (Math.floor(1e4 * B.matched / total) / 100).toFixed(2) + "%";
document.getElementById("sub").textContent =
  `${fmt(C.matched)} of ${fmt(C.matched + C.parked + C.asm)} functions matched, ${C.parked} parked · ` +
  `${fmt(B.matched)} of ${fmt(total)} bytes · updated ${D.date} · ` +
  "not included, kept as assembly: libultra and libc, SN Systems' debugger stub";
document.getElementById("bar").innerHTML = ["matched", "parked"].map(k =>
  `<div class="${k}" style="width:${100 * B[k] / total}%"></div>`).join("");

// Squarified treemap: lays out sizes (descending) inside a rect, returns [x, y, w, h] per item.
function squarify(items, x, y, w, h) {
  const out = new Array(items.length), sum = items.reduce((a, b) => a + b.v, 0);
  const scale = w * h / sum;
  let i = 0;
  while (i < items.length) {
    const side = Math.min(w, h);
    let row = [], rowSum = 0, best = Infinity;
    while (i + row.length < items.length) {
      const v = items[i + row.length].v * scale, s = rowSum + v;
      const mx = Math.max(v, ...row.map(r => r)), mn = Math.min(v, ...row.map(r => r));
      const worst = Math.max(side * side * mx / (s * s), s * s / (side * side * mn));
      if (worst > best) break;
      best = worst; row.push(v); rowSum = s;
    }
    const thick = rowSum / side;
    let off = 0;
    row.forEach((v, k) => {
      const len = v / thick;
      out[i + k] = w >= h ? [x, y + off, thick, len] : [x + off, y, len, thick];
      off += len;
    });
    if (w >= h) { x += thick; w -= thick; } else { y += thick; h -= thick; }
    i += row.length;
  }
  return out;
}

const map = document.getElementById("map"), tip = document.getElementById("tip");
const label = { matched: "matched", parked: "parked", asm: "not started", lib: "not game code, kept as assembly" };
function draw() {
  const lib = document.getElementById("showlib").checked;
  const groups = D.groups.filter(g => lib || g.f[0].t !== "lib")
    .map(g => ({ g, v: g.f.reduce((a, f) => a + f.s, 0) })).sort((a, b) => b.v - a.v);
  const W = map.clientWidth, H = map.clientHeight;
  let html = "";
  squarify(groups, 0, 0, W, H).forEach(([x, y, w, h], gi) => {
    const g = groups[gi].g, fs = g.f.map((f, i) => ({ v: f.s, i })).sort((a, b) => b.v - a.v);
    html += `<div class="grp" style="left:${x}px;top:${y}px;width:${w}px;height:${h}px">`;
    if (w > 40 && h > 14) html += `<b>${g.g}</b>`;
    squarify(fs, 0, 0, w - 2, h - 2).forEach(([fx, fy, fw, fh], k) => {
      const f = g.f[fs[k].i];
      html += `<div class="fn ${f.t}" data-g="${gi}" data-f="${fs[k].i}" style="left:${fx}px;top:${fy}px;width:${fw}px;height:${fh}px"></div>`;
    });
    html += "</div>";
  });
  map.innerHTML = html;
  map.onmousemove = e => {
    const el = e.target.closest(".fn");
    if (!el) { tip.style.display = "none"; return; }
    const g = groups[el.dataset.g].g, f = g.f[el.dataset.f];
    tip.innerHTML = `<b>${f.n}</b><br>0x${f.a} · ${fmt(f.s)} bytes<br>${g.g} · ${label[f.t]}`;
    tip.style.display = "block";
    tip.style.left = Math.min(e.clientX + 14, innerWidth - tip.offsetWidth - 8) + "px";
    tip.style.top = Math.min(e.clientY + 14, innerHeight - tip.offsetHeight - 8) + "px";
  };
  map.onmouseleave = () => tip.style.display = "none";
}
document.getElementById("showlib").onchange = draw;
addEventListener("resize", draw);
draw();
</script>
</body>
</html>
"""

if __name__ == "__main__":
    main()
