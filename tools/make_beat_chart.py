#!/usr/bin/env python3
"""Draws the beat chart that Real Hydrophones shows at the hydrophone station, in
the manner of OAE's OKA charts (data/Menu/Gui/OKACharts, above all Vg II).

    python tools/make_beat_chart.py <folder with the fonts> [preview.png [preview-kc.png]]

Writes data/charts/beat-chart.tga (OAE) and beat-chart-kc.tga (GWX-KC), which CMake
puts into ape.act. The fonts aren't
in the repo, so this is run by hand when the chart changes:
  frak.ttf                          UnifrakturMaguntia (SIL OFL)
  tab.ttf                           Noto Sans (SIL OFL), for the tabs
  schola-bold.otf, schola-regular.otf   TeX Gyre Schola (GUST Font License)

The figures. A column of speeds is a ship that makes one speed at 30 beats; the
other rows follow from the rule that speed + 0.5 is in proportion to beats less
12.5 (merchants, every beat in 15 s) or less 11.8 (warships, strong beats in 30 s).
  Merchants, "meist" and "9 von 10": not by that rule, but the speeds at which
    merchants sail in OAE 1.5.2's campaign, by the count they give there.
    At 49 the range reaches down to 7, so that it also holds in TEST_3's campaign.
  Warships: each column stands for the ships of a kind in OAE's own files.
Worked out in the studies of 2027-01-02, one for merchants and one for warships.
KC's sheet follows the same rule with its own recordings, ships and campaign (KC 2.7).
"""
import struct
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

FASTEST = 35  # no warship goes faster: a dash
DASH = "\u2013"

PAPER, INK, TINT = (176, 171, 153), (59, 57, 50), (160, 155, 137)
TAB, TAB_EDGE, TAB_INK = (94, 94, 94), (64, 64, 64), (0, 0, 0)
WIDTH, HEIGHT = 420, 686     # and the tab's height: also in src/ape_act/beat_chart.cpp
TAB_WIDTH, TAB_HEIGHT = 74, 28
OUT = Path(__file__).resolve().parent.parent / "data" / "charts"


LEFT, RIGHT, ROW, NOTE = 20, 400, 21, 17


def speed(beats, at_30, still):
    """In knots, to the nearest half."""
    return round(2 * ((at_30 + .5) * (beats - still) / (30 - still) - .5)) / 2


class Table:
    """edges: where the columns begin and end. heads: first and last column, words, their size.
    rows: the beats, and what stands in each column: a speed or words."""
    def __init__(self, title, count, seconds, edges, heads, head_height, shaded, heavy, rows, notes):
        self.__dict__.update(locals())


UNKNOWN = {30: (7.5, "5\u201310"), 35: (8, "6\u201311"), 40: (8.5, "7\u201312"), 45: (9, "7\u201312"), 49: (10, "7\u201314")}
MERCHANT_COLUMNS, WARSHIP_COLUMNS = (3, 4, 5, 6.5, 8), (8.5, 11, 14, 18, 26, 30)


def merchant_row(beats):
    # 49 is the fastest the game plays: no telling how far above it a measured ship is.
    return [*UNKNOWN.get(beats, (DASH, DASH)), *(DASH if beats == 49 else speed(beats, c, 12.5) for c in MERCHANT_COLUMNS)]


def warship_row(beats):
    return [v if v <= FASTEST else DASH for v in (speed(beats, c, 11.8) for c in WARSHIP_COLUMNS)]


MERCHANTS = Table(
    "Handels\u017fchiffe", "jeden Schlag z\u00e4hlen", 15, (98, 146, 210, 248, 286, 324, 362, RIGHT),
    ((0, 0, ("mei\u017ft",), 17), (1, 1, ("9 von 10", "Schiffen"), 13), (2, 6, ("nur nach geme\u017f\u017fener Fahrt",), 13)),
    34, (0,), (1, 2), {b: merchant_row(b) for b in (25, 30, 35, 40, 45, 49)}, (
        "Gegner unbekannt: Spalte \u201emei\u017ft\u201c.",
        "49 i\u017ft der \u017fchnell\u017fte Schlag, auch bei h\u00f6herer Fahrt."))
WARSHIPS = Table(
    "Kriegs\u017fchiffe", "nur die \u017ftarken Schl\u00e4ge z\u00e4hlen", 30, (106, 155, 204, 253, 302, 351, RIGHT),
    ((0, 0, ("Kor-", "vette"), 13), (1, 1, ("Fre-", "gatte"), 13), (2, 2, ("Geleit-,", "alter", "Zer\u017ft\u00f6rer"), 12),
     (3, 3, ("neuer", "Zer\u017ft\u00f6rer", "mei\u017ft"), 12), (4, 4, ("neuer", "Zer\u017ft\u00f6rer", "\u017felten"), 12), (5, 5, ("leichter", "Kreuzer"), 13)),
    50, (), (), {b: warship_row(b) for b in (22, 25, 30, 35, 40, 45)}, (
        "Schlacht\u017fchiff: altes wie Fregatte, \u017fchnelles wie Geleit-",
        "zer\u017ft\u00f6rer; eben\u017fo Flottentr\u00e4ger. Nicht f\u00fcr Geleittr\u00e4ger.",
        "Unter 22: lang\u017famer als Zeile 22. \u00dcber 45: nicht verwendbar."))
BOTH = ("Fahrt einmal geme\u017f\u017fen (beide Tafeln): in der\u017felben Spalte",
        "weiterle\u017fen, n\u00f6tigenfalls zwi\u017fchen zwei Spalten.")


# GWX-KC. Its recordings beat evenly, 12 times a loop, and up to five times a second,
# so every fourth beat is counted, for 30 s, on all ships.
KC_COUNT = "jeden vierten Schlag z\u00e4hlen"
KC_UNKNOWN = {15: (5.5, "4\u20139"), 18: (6.5, "5\u20139"), 21: (7, "5\u201310"), 24: (7.5, "5\u201311"), 27: (8.5, "6\u201311"), 30: (9, "6\u201312")}
KC_MERCHANT_COLUMNS, KC_WARSHIP_COLUMNS = (3, 4, 5.5, 7.5, 9.5), (9, 10.5, 15, 18.5, 28.5)


def kc_speed(count, at, mark, still):
    """The same rule; a column is named by its speed at `mark`."""
    return round(2 * ((at + .5) * (count - still) / (mark - still) - .5)) / 2


KC_MERCHANTS = Table(
    "Handels\u017fchiffe", KC_COUNT, 30, MERCHANTS.edges, MERCHANTS.heads, 34, (0,), (1, 2),
    {n: [*KC_UNKNOWN[n], *(kc_speed(n, c, 21, 7.87) for c in KC_MERCHANT_COLUMNS)] for n in KC_UNKNOWN}, (
        "Gegner unbekannt: Spalte \u201emei\u017ft\u201c.",
        "Unter 15: nicht verwendbar. Ab 30: Fahrt auch h\u00f6her."))
KC_WARSHIPS = Table(
    "Kriegs\u017fchiffe", KC_COUNT, 30, (105, 164, 223, 282, 341, RIGHT),
    ((0, 0, ("Kor-", "vette"), 13), (1, 1, ("Fre-", "gatte"), 13), (2, 2, ("Geleit-,", "alter", "Zer\u017ft\u00f6rer"), 13),
     (3, 3, ("neuer", "Zer\u017ft\u00f6rer"), 13), (4, 4, ("leichter", "Kreuzer"), 13)),
    50, (), (), {n: [v if v <= FASTEST else DASH for v in (kc_speed(n, c, 26, 9.83) for c in KC_WARSHIP_COLUMNS)] for n in (18, 22, 26, 30, 34, 38)}, (
        "Schlacht\u017fchiff: altes wie Fregatte, \u017fchnelles wie Geleit-",
        "zer\u017ft\u00f6rer. Nicht f\u00fcr Flugzeugtr\u00e4ger.",
        "Unter 18: lang\u017famer als Zeile 18. \u00dcber 38: nicht verwendbar."))
CHARTS = {"beat-chart": (MERCHANTS, WARSHIPS), "beat-chart-kc": (KC_MERCHANTS, KC_WARSHIPS)}


def german(v):
    return ("%g" % v).replace(".", ",")


def draw(fonts, merchants, warships):
    frak = lambda size: ImageFont.truetype(str(fonts / "frak.ttf"), size)
    bold = ImageFont.truetype(str(fonts / "schola-bold.otf"), 16)
    plain = ImageFont.truetype(str(fonts / "schola-regular.otf"), 15)
    im = Image.new("RGB", (WIDTH, HEIGHT), PAPER)
    d = ImageDraw.Draw(im)
    text = lambda x, y, s, f, anchor="mm", ink=INK: d.text((x, y), s, ink, f, anchor)
    line = lambda x0, y0, x1, y1, w=1: d.rectangle((x0, y0, x1 + (w - 1 if x0 == x1 else 0), y1 + (w - 1 if y0 == y1 else 0)), INK)

    def table(t, y):
        text(WIDTH / 2, y, t.title + ": " + t.count, frak(18))
        top, units = y + 15, y + 37
        body = units + t.head_height
        bottom = body + 2 + ROW * len(t.rows)
        first, middle_of = t.edges[0], lambda i, k: (t.edges[i] + t.edges[k + 1]) / 2 + 1
        for i in t.shaded:
            d.rectangle((t.edges[i], units, t.edges[i + 1], bottom), TINT)
        line(LEFT, top, RIGHT, top, 2)
        line(first, units, RIGHT, units)
        line(LEFT, body, RIGHT, body, 2)
        line(LEFT, bottom, RIGHT, bottom, 2)
        line(first, top, first, bottom, 2)
        begins = {head[0] for head in t.heads}
        for i in range(1, len(t.edges) - 1):
            line(t.edges[i], units if i in begins else body, t.edges[i], bottom, 2 if i in t.heavy else 1)
        middle = (top + body) / 2
        text((LEFT + first) / 2, middle - 9, "Schl\u00e4ge", frak(17))
        text((LEFT + first) / 2, middle + 9, "in %d Sek." % t.seconds, frak(17))
        text((first + RIGHT) / 2 - 18, top + 12, "Gegnerfahrt in", frak(17))
        text((first + RIGHT) / 2 + 53, top + 10, "sm/h", plain)
        for i, k, words, size in t.heads:
            for n, word in enumerate(words):
                text(middle_of(i, k), (units + body) / 2 + 1 + 15 * (n - (len(words) - 1) / 2), word, frak(size))
        for r, (beats, cells) in enumerate(t.rows.items()):
            at = body + 2 + ROW * r + ROW / 2
            text((LEFT + first) / 2, at, str(beats), bold)
            for c, v in enumerate(cells):
                x = middle_of(c, c)
                if isinstance(v, str):
                    text(x, at, v, bold)
                    continue
                # The comma's place is fixed, as in the OKA charts.
                whole, _, half = german(v).partition(",")
                text(x + 3, at, whole, bold, "rm")
                if half:
                    text(x + 3, at, "," + half, bold, "lm")
        return notes(t.notes, bottom + 14)

    def notes(lines, y):
        for i, s in enumerate(lines):
            assert d.textlength(s, frak(16)) <= RIGHT - LEFT + 4, s
            text(LEFT, y + NOTE * i, s, frak(16), "lm")
        return y + NOTE * len(lines)

    text(WIDTH / 2, 20, "Be\u017ftimmung der Gegnerfahrt", frak(21))
    text(WIDTH / 2, 42, "aus der Zahl der Schrauben\u017fchl\u00e4ge", frak(21))
    y = table(warships, table(merchants, 69) + 10)
    line(LEFT, y - 3, RIGHT, y - 3)
    end = notes(BOTH, y + 9) - NOTE / 2
    assert end <= HEIGHT - TAB_HEIGHT, end
    # The tabs, at both lower corners like the OKA charts'.
    sans = ImageFont.truetype(str(fonts / "tab.ttf"), 16)
    for x in (0, WIDTH - TAB_WIDTH):
        d.rectangle((x, HEIGHT - TAB_HEIGHT, x + TAB_WIDTH - 1, HEIGHT - 1), TAB, TAB_EDGE)
        text(x + TAB_WIDTH / 2, HEIGHT - TAB_HEIGHT / 2, "Schl\u00e4ge", sans, ink=TAB_INK)
    return im


def tga(im):
    """Uncompressed, 32 bits, bottom row first, like the OKA charts."""
    b, g, r = reversed(im.split())
    pixels = Image.merge("RGBA", (r, g, b, Image.new("L", im.size, 255)))
    raw = pixels.transpose(Image.FLIP_TOP_BOTTOM).tobytes("raw", "BGRA")
    return struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, im.width, im.height, 32, 8) + raw


if __name__ == "__main__":
    for i, (name, tables) in enumerate(CHARTS.items()):
        chart = draw(Path(sys.argv[1]), *tables)
        (OUT / (name + ".tga")).write_bytes(tga(chart))
        if len(sys.argv) > 2 + i:
            chart.save(sys.argv[2 + i])
