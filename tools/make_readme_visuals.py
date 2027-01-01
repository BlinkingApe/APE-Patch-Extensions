"""Draw the readme's visuals for Torpedo Faults: APE README source/torpedo-*.svg.

    python tools/make_readme_visuals.py

The chances come from src/mods/torpedo_faults/rates.hpp, and "est." there becomes a *. Run this
after changing a rate, then tools/build_readme_pdf.py. Distances and angles in the captions are
the PRD's, typed in here. One blue in light and dark, so that they also work in black and white.
"""
import math
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "APE README source"
RATE, EST = {}, set()
for line in (ROOT / "src/mods/torpedo_faults/rates.hpp").read_text(encoding="utf-8").splitlines():
    if m := re.match(r"\s*double (\w+) = ([\d.]+);(.*)", line):
        RATE[m[1]] = float(m[2])
        if "est." in m[3]: EST.add(m[1])

INK, DIM, NAVY, PALE, GRID, SEA = "#262626", "#5c6570", "#00437f", "#bcd3ea", "#d8dce1", "#eef3f9"
W = 674


def num(x): return f"{x:g}"
def t(x, y, s, size=12, anchor="start", fill=INK, weight="normal"):
    return f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" text-anchor="{anchor}" fill="{fill}" font-weight="{weight}">{s}</text>'
def rect(x, y, w, h, fill=NAVY, stroke="none", rx=0):
    return f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" fill="{fill}" stroke="{stroke}" rx="{rx}"/>'
def line(x1, y1, x2, y2, stroke=GRID, w=1, dash=""):
    return f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{stroke}" stroke-width="{w}" stroke-dasharray="{dash}"/>'
def path(pts, stroke=NAVY, w=2.5, dash=""):
    d = "M" + " L".join(f"{x:.1f},{y:.1f}" for x, y in pts)
    return f'<path d="{d}" fill="none" stroke="{stroke}" stroke-width="{w}" stroke-dasharray="{dash}" stroke-linejoin="round"/>'
def arrow(pts, stroke=NAVY):
    (x0, y0), (x1, y1) = pts[-4 if len(pts) > 4 else 0], pts[-1]
    a = math.atan2(y1 - y0, x1 - x0)
    p = [(x1 + 5 * math.cos(a), y1 + 5 * math.sin(a))] + [(x1 + 9 * math.cos(a + s), y1 + 9 * math.sin(a + s)) for s in (2.5, -2.5)]
    return f'<polygon points="{" ".join(f"{x:.1f},{y:.1f}" for x, y in p)}" fill="{stroke}"/>'
def svg(name, h, parts):
    s = (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {h}" width="{W}" height="{h}" '
         f'font-family="Segoe UI, DejaVu Sans, Arial, sans-serif">{"".join(parts)}</svg>')
    (OUT / f"{name}.svg").write_text(s + "\n", encoding="utf-8", newline="\n")
    # For README.md: on white with a margin, or the dark text is lost in GitHub's dark mode.
    m = 16
    box = f'viewBox="0 0 {W} {h}" width="{W}" height="{h}"'
    wide = f'viewBox="{-m} {-m} {W + 2 * m} {h + 2 * m}" width="{W + 2 * m}" height="{h + 2 * m}"'
    white = f'<rect x="{-m}" y="{-m}" width="{W + 2 * m}" height="{h + 2 * m}" fill="#ffffff"/>'
    s = s.replace(box, wide, 1).replace("sans-serif\">", "sans-serif\">" + white, 1)
    (OUT.parent / "images" / f"{name}.svg").write_text(s + "\n", encoding="utf-8", newline="\n")


# ---- the Expected Failure Rate: a square hit, calm, outside winter, normal depth setting
def expected(period, g7a, magnetic, pattern=False, rough=False):
    fam = "_g7a" if g7a else "_g7e"
    names = ["circular_run", "turns_back", "veers_off", "surface_runner", "dead_torpedo", "launch_failure"]
    if period != "early": names.append("too_deep")
    launch = sum(RATE[f"{n}_{period}"] for n in names)
    launch += RATE["erratic_run_early" + fam] if period == "early" else RATE[f"erratic_run_{period}"]
    if pattern: launch += RATE["program_failure_late"]
    spoil = RATE["dud_early_above_50" if period == "early" else f"dud_{period}_above_10"]
    if magnetic and period != "middle":
        launch += RATE["premature_early"] if period == "early" else RATE["premature_late" + fam + ("_rough" if rough else "")]
        # A torpedo set to magnetic goes for the keel; that takes the place of the impact dud.
        spoil = RATE[f"no_keel_explosion_{period}"]
    return 100 - (100 - launch) * (1 - spoil / 100)


# What the PRD and the readme's text say, so that a change in the rates stops this script.
for got, want in [(("early", True, False), 26), (("early", True, True), 39), (("early", False, False), 23),
                  (("early", False, True), 35), (("middle", True, False), 12), (("late", True, False), 5),
                  (("late", True, True), 7), (("late", False, True), 6)]:
    assert round(expected(*got)) == want, (got, expected(*got), want)
assert round(expected("late", False, True, rough=True)) == 11
assert [round(expected("late", g, m, pattern=True)) for g, m in ((True, False), (True, True), (False, True))] == [6, 8, 7]
HOMING = sum(RATE[k + "_homing"] for k in ("homing_failure", "surface_runner", "premature", "dead_torpedo", "launch_failure"))
T4 = sum(RATE[k + "_t4"] for k in ("homing_failure", "surface_runner", "dead_torpedo", "launch_failure"))
T7 = RATE["stops_early_t7"] + sum(RATE[k + "_late"] for k in ("circular_run", "turns_back", "veers_off", "erratic_run",
     "surface_runner", "too_deep", "dead_torpedo", "launch_failure"))
assert (round(HOMING, 2), round(T4, 2), round(T7, 2)) == (9.6, 7.6, 9.25)


# ---- how many torpedoes fail
def how_often():
    p, y, x0, k = [], 8, 252, 9.0
    p.append(t(0, y + 12, "Out of 100 well-aimed torpedoes, this many fail", 14, weight="bold"))
    y += 32
    def bar(label, v, fill):
        nonlocal y
        p.append(t(x0 - 10, y + 13, label, 12, "end"))
        p.append(rect(x0, y, v * k, 17, fill, NAVY))
        p.append(t(x0 + v * k + 7, y + 13, str(round(v)), 13, weight="bold"))
        y += 22
    for head, per in (("Until 31 May 1940", "early"), ("June 1940 to January 1942", "middle"), ("From February 1942", "late")):
        p.append(t(0, y + 13, head, 12, weight="bold", fill=NAVY)); y += 20
        if per == "middle":
            bar("Impact, and magnetic (withdrawn)", expected(per, True, False), PALE)
        else:
            bar("T I, impact", expected(per, True, False), PALE)
            bar("T I, magnetic", expected(per, True, True), NAVY)
            bar("T II and T III, impact", expected(per, False, False), PALE)
            bar("T II and T III, magnetic", expected(per, False, True), NAVY)
        if per == "late":
            bar("T V and T XI (homing)", HOMING, PALE)
            bar("T VII", T7, PALE)
            bar("T IV (homing)", T4, PALE)
        y += 8
    p.insert(0, line(x0, 38, x0, y - 6, DIM))
    p.append(t(0, y + 8, "Square hit, calm weather, outside the northern winter, normal depth setting, Fault rate 1.0. Mostly estimates.", 11, fill=DIM))
    p.append(t(0, y + 23, "FAT and LUT: about one more. Magnetic: only while it is not withdrawn (see below); otherwise it fails like impact.", 11, fill=DIM))
    svg("torpedo-how-often", y + 32, p)


# ---- sketches: seen from above, and from the side
def cell(p, x, y, w, h, title, sub, fill="#ffffff"):
    p += [rect(x, y, w, h, fill, GRID, 4), t(x, y + h + 15, title, 12.5, weight="bold")]
    for i, s in enumerate(sub): p.append(t(x, y + h + 29 + 13 * i, s, 11, fill=DIM))


def paths():
    p = [t(0, 20, "Seen from above: how a torpedo goes astray", 14, weight="bold")]
    w, h, gx, gy = 210, 116, 22, 176
    def boat(x, y): return f'<ellipse cx="{x}" cy="{y}" rx="15" ry="4.5" fill="{INK}"/>'
    def ship(x, y): return f'<path d="M{x-6},{y-24} L{x+6},{y-24} L{x+6},{y+16} L{x},{y+26} L{x-6},{y+16} Z" fill="{SEA}" stroke="{DIM}"/>'
    circ = [(36, 74), (100, 74)] + [(100 + 30 * math.sin(i * .15), 44 + 30 * math.cos(i * .15)) for i in range(1, 39)]
    back = [(36, 74), (112, 74)] + [(112 + 24 * math.sin(i * .15), 50 + 24 * math.cos(i * .15)) for i in range(1, 23)] + [(34, 38)]
    veer = [(36, 74), (92, 74), (100, 73), (108, 69), (168, 28)]
    snake = [(36, 74)] + [(48 + i * 2, 74 - 10 * math.sin(i / 7)) for i in range(0, 66)]
    fat = [(36, 88), (84, 88)]
    def ladder(s): return [(36, 58), (86, 58)] + [(86 + 9 * math.sin(i * .2), 58 - s * (9 - 9 * math.cos(i * .2))) for i in range(1, 16)] \
        + [(62, 58 - s * 18)] + [(62 - 9 * math.sin(i * .2), 58 - s * (27 - 9 * math.cos(i * .2))) for i in range(1, 16)] + [(118, 58 - s * 36)]
    right, wrong = ladder(1), ladder(-1)
    home = [(36, 74), (104, 74)] + [(104 + 20 * math.sin(i * .2), 54 + 20 * math.cos(i * .2)) for i in range(1, 18)] + [(76, 42), (58, 51), (46, 60), (39, 67)]
    items = [("Circular run", ["Circles until its range is up,", "95 to 170 m in radius"], circ, None),
             ("Turns back", ["One swing of 120 to 200°, then", "straight on, perhaps at you"], back, None),
             ("Veers off course", ["One turn of 10 to 60°, then", "straight on"], veer, None),
             ("Erratic run: snaking", ["Weaves 5 to 15° to either side;", "may still hit"], snake, None),
             ("FAT and LUT: mirrored pattern", ["Turns to the wrong side.", "Others circle or run straight on"], wrong, right),
             ("T V, T XI, T IV: homes on you", ["Dive deep to escape. Others", "circle, veer off or miss the depth"], home, None)]
    for i, (title, sub, pts, ghost) in enumerate(items):
        x, y = (i % 3) * (w + gx), 34 + (i // 3) * gy
        cell(p, x, y, w, h, title, sub)
        g = lambda q: [(x + a, y + b) for a, b in q]
        base = pts[0][1]
        if ghost: p.append(path(g(ghost), DIM, 1.5, "4 4"))
        else: p += [line(x + 36, y + base, x + 186, y + base, DIM, 1.5, "4 4"), ship(x + 192, y + base)]
        p += [path(g(pts)), arrow(g(pts)), boat(x + 20, y + base)]
    y = 46 + 2 * gy
    p += [line(0, y - 4, 26, y - 4, DIM, 1.5, "4 4"), t(32, y, "as ordered", 11, fill=DIM), line(104, y - 4, 130, y - 4, NAVY, 2.5), t(136, y, "what it does", 11, fill=DIM),
          t(W, y, "Not to scale. Except for the mirrored pattern, either side is equally likely.", 11, "end", DIM)]
    svg("torpedo-paths", y + 8, p)


def depths():
    p = [t(0, 20, "Seen from the side: wrong depth", 14, weight="bold")]
    w, h, gx, gy, surf, m = 210, 104, 22, 164, 24, 5.0     # m: pixels per metre, exaggerated
    n = 60; X = lambda i: 14 + i * 2.55
    order = 4
    prof = lambda f: [(X(i), surf + m * f(i / n)) for i in range(n + 1)]
    ease = lambda u, a, b: a + (b - a) * min(1, u / .3)
    def leap(u):
        if u < .7: return 1.4 + 2.6 * math.cos(u / .7 * 5 * math.pi)     # out of the water twice, then down
        return -1.2 + 13.7 * (1 - math.cos(min(1, (u - .7) / .25) * math.pi)) / 2
    items = [("Depth error", ["Most torpedoes. Until May 1940: 0 to", "2.7 m too deep; later up to 1.5 m off"], lambda u: ease(u, order, 6)),
             ("Runs far too deep", ["Another 1 to 3 m deeper, from", "June 1940. May pass under the ship"], lambda u: ease(u, order, 7.8)),
             ("Surface runner", ["Runs along the surface, 0 to 2 m", "deep. Can still hit"], lambda u: ease(u, order, .6) + .3 * math.sin(u * 30) * (u > .3)),
             ("Surface runner that leaps", ["Jumps out of the water 1 to 3 times,", "then dives to 10 to 15 m"], leap),
             ("Erratic run: hunting", ["Swings 1 to 2.5 m above and", "below its depth"], lambda u: order + 2 * math.sin(u * 22) * min(1, u * 8)),
             ("Dead torpedo", ["The motor fails: it coasts about", "17 m and sinks"], None)]
    for i, (title, sub, f) in enumerate(items):
        x, y = (i % 3) * (w + gx), 34 + (i // 3) * gy
        cell(p, x, y, w, h, title, sub)
        p += [rect(x + 1, y + surf, w - 2, h - surf - 1, SEA), line(x, y + surf, x + w, y + surf, DIM, 1.5)]
        hx = x + 176
        p.append(f'<path d="M{hx-7},{y+surf-8} L{hx+17},{y+surf-8} L{hx+14},{y+surf+30} L{hx-4},{y+surf+30} Z" fill="#ffffff" stroke="{DIM}"/>')
        p.append(line(x + 14, y + surf + m * order, x + 168, y + surf + m * order, DIM, 1.5, "4 4"))
        pts = prof(f) if f else [(14, surf + 20), (30, surf + 21), (42, surf + 28), (50, surf + 44), (54, surf + 66)]
        pts = [(x + a, y + b) for a, b in pts]
        p += [path(pts), arrow(pts)]
    y = 46 + 2 * gy
    p += [line(0, y - 4, 26, y - 4, DIM, 1.5, "4 4"), t(32, y, "depth as set", 11, fill=DIM), line(110, y - 4, 136, y - 4, NAVY, 2.5), t(142, y, "what it does", 11, fill=DIM),
          t(W, y, "Not to scale. How the leaper ends is our own guess.", 11, "end", DIM)]
    svg("torpedo-depths", y + 8, p)


# ---- the main faults, by group and period (T I, T II, T III, FAT, LUT)
def main_faults():
    def r(*keys): return [(RATE[k], k in EST) for k in keys] if keys else None
    three = lambda n: [r(f"{n}_{s}") for s in ("early", "middle", "late")]
    groups = [("Course", [("Circular run", three("circular_run")), ("Turns back", three("turns_back")), ("Veers off course", three("veers_off"))]),
              ("Depth", [("Erratic run", [r("erratic_run_early_g7e", "erratic_run_early_g7a"), r("erratic_run_middle"), r("erratic_run_late")]),
                         ("Surface runner", three("surface_runner")), ("Runs far too deep", [None, r("too_deep_middle"), r("too_deep_late")])]),
              ("Pistol", [("Explodes early (magnetic)", [r("premature_early"), None, r("premature_late_g7e", "premature_late_g7a")]),
                          ("No keel explosion (magnetic)", [r("no_keel_explosion_early"), None, r("no_keel_explosion_late")]),
                          ("Dud on a square hit", [r("dud_early_above_50"), r("dud_middle_above_10"), r("dud_late_above_10")])]),
              ("Pattern", [("Pattern goes wrong (FAT, LUT)", [None, None, r("program_failure_late")])]),
              ("Propulsion and launch", [("Dead torpedo", three("dead_torpedo")), ("Doesn't leave the tube", three("launch_failure"))])]
    cols, k = (212, 372, 532), 6.6
    p = [t(0, 20, "What goes wrong, and how often: percent of torpedoes", 14, weight="bold")]
    for x, s in zip(cols, ("Until May 1940", "June 1940 to Jan 1942", "From February 1942")): p.append(t(x, 42, s, 12, weight="bold", fill=NAVY))
    y = 50
    for g, rows in groups:
        p += [line(0, y, W, y), t(0, y + 16, g, 12, weight="bold", fill=NAVY)]; y += 22
        for name, cells in rows:
            p.append(t(10, y + 12, name, 12))
            for x, c in zip(cols, cells):
                p.append(line(x, y - 2, x, y + 18, DIM))
                if c is None: p.append(t(x + 6, y + 12, "–", 12, fill=DIM)); continue
                lo, hi = c[0][0], c[-1][0]
                p.append(rect(x, y + 1, hi * k, 13, PALE if hi > lo else NAVY, NAVY))
                if hi > lo: p.append(rect(x, y + 1, lo * k, 13, NAVY))
                s = (num(lo) + " to " + num(hi) if hi > lo else num(hi)) + ("*" if any(e for _, e in c) else "")
                p.append(t(x + hi * k + 6, y + 12, s, 12, weight="bold"))
            y += 20
        y += 4
    p.append(line(0, y, W, y))
    for i, s in enumerate(("T I, T II, T III, FAT and LUT at Fault rate 1.0, calm weather outside winter. * Estimate, at least in part. – None.",
              "Two numbers: the lower one is for the T II and T III, the higher for the T I. Magnetic: only while it is not withdrawn, so from",
              "1 December 1942 again for the T II and T III, and from 1 August 1943 for the T I.",
              f"Not shown: T II and T III on magnetic explode early in {num(RATE['premature_late_g7e_rough'])} % of cases in rough weather until 31 July 1943; duds at a",
              "glancing angle; explosions at the end of the run or set off by another torpedo; the T IV, T V, T VII and T XI.")):
        p.append(t(0, y + 17 + 15 * i, s, 11, fill=DIM))
    svg("torpedo-main-faults", y + 88, p)


if __name__ == "__main__":
    for draw in (paths, depths, main_faults, how_often): draw()
