#!/usr/bin/env python3
"""Draws and synthesises DRUM ROLL, the hideout's slot machine (Docs/Hideout-and-Progression.md →
The slot machine):

  Assets/UI/img/slots/<Symbol>.png      the nine symbols of the page (Assets/UI/Slots.rml), 192 px
  Assets/Hideout/Textures/Slot*.png     the cabinet's attract screen, marquee and side art
  Assets/Hideout/Sounds/Slots/*.wav     the machine's sounds (mono 44.1 kHz 16-bit)

    python3 Tools/Hideout/make_slots.py

ImageMagick draws, ffmpeg synthesises; both are in the Nix dev shell. The symbol names are
SlotMachine::Name's (Game/Source/CoreGame/SlotMachine.cpp): the page asks for them by name.
"""
import os
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SYMBOLS = os.path.join(ROOT, "Assets", "UI", "img", "slots")
TEXTURES = os.path.join(ROOT, "Assets", "Hideout", "Textures")
SOUNDS = os.path.join(ROOT, "Assets", "Hideout", "Sounds", "Slots")
MARKER = os.path.join(ROOT, "Assets", "Fonts", "PermanentMarker-Regular.ttf")
BOLD = os.path.join(ROOT, "Engine", "Assets", "Fonts", "Inter-Bold.ttf")
RATE = 44100
S = 192     # a symbol's size, px


def magick(args, path):
    cmd = ["magick", *args, "-strip", "-define", "png:exclude-chunks=date,time", path]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit(f"magick failed: {' '.join(cmd)}\n{r.stderr}")
    print("wrote", os.path.relpath(path, ROOT))


def tile(name, colour, dark, draws, extra=()):
    """A symbol: a rounded tile in the symbol's colour (lighter at the top), its picture drawn over
    it in the given draw commands (192 x 192 space)."""
    args = ["-size", f"{S}x{S}", "xc:none",
            # The tile, its darker foot, a highlight along the top.
            "-fill", dark, "-draw", f"roundrectangle 8,12 {S - 8},{S - 6} 30,30",
            "-fill", colour, "-draw", f"roundrectangle 8,6 {S - 8},{S - 14} 30,30",
            "-fill", "rgba(255,255,255,0.16)", "-draw", f"roundrectangle 16,12 {S - 16},70 24,24"]
    for d in draws:
        args += d
    args += list(extra)
    magick(args, os.path.join(SYMBOLS, name + ".png"))


def stroke(colour, width, shape, fill="none"):
    return ["-fill", fill, "-stroke", colour, "-strokewidth", str(width), "-draw", shape, "-stroke", "none"]


def fill(colour, shape):
    return ["-fill", colour, "-stroke", "none", "-draw", shape]


INK = "#1b1630"
WHITE = "#fff8ea"


def drum(cx, top, width, depth, shell, hoop=WHITE, lugs=4):
    """A drum seen from a little above: the head's ellipse over a shell, with lugs down it."""
    half = width / 2
    rim = max(10, width * 0.17)
    out = []
    out += fill(INK, f"roundrectangle {cx - half - 5},{top - 2} {cx + half + 5},{top + depth + rim + 5} 14,14")
    out += fill(shell, f"rectangle {cx - half},{top} {cx + half},{top + depth}")
    out += fill(shell, f"ellipse {cx},{top + depth} {half},{rim} 0,360")
    for i in range(lugs):
        x = cx - half + width * (i + 0.5) / lugs
        out += fill(hoop, f"roundrectangle {x - 4},{top + depth * 0.3} {x + 4},{top + depth * 0.82} 3,3")
    out += fill(INK, f"ellipse {cx},{top} {half + 5},{rim + 5} 0,360")
    out += fill(hoop, f"ellipse {cx},{top} {half},{rim} 0,360")
    out += fill("#f3ead6", f"ellipse {cx},{top} {half - 7},{rim - 5} 0,360")
    return out


def symbols():
    os.makedirs(SYMBOLS, exist_ok=True)
    # Sticks: a crossed pair.
    tile("Sticks", "#3aa7a0", "#1f6d68", [
        stroke(INK, 22, "line 46,150 146,44"), stroke(INK, 22, "line 146,150 46,44"),
        stroke("#f2c98a", 13, "line 46,150 146,44"), stroke("#f2c98a", 13, "line 146,150 46,44"),
        fill(INK, "circle 148,42 160,42"), fill(INK, "circle 44,42 56,42"),
        fill("#fff1d0", "circle 148,42 156,42"), fill("#fff1d0", "circle 44,42 52,42"),
    ])
    # Hi-hat: two cymbals on a stand.
    tile("HiHat", "#3d8fe0", "#225a96", [
        stroke(INK, 12, "line 96,60 96,164"), stroke("#d8dde6", 5, "line 96,60 96,164"),
        stroke(INK, 10, "line 66,166 126,166"),
        fill(INK, "ellipse 96,98 72,19 0,360"), fill("#e7c35a", "ellipse 96,98 66,14 0,360"),
        fill(INK, "ellipse 96,78 72,19 0,360"), fill("#ffe08a", "ellipse 96,78 66,14 0,360"),
        fill("#fff6cf", "ellipse 86,74 34,5 0,360"),
        fill(INK, "circle 96,56 105,56"), fill("#d8dde6", "circle 96,56 101,56"),
    ])
    # Snare: shallow, red, with its snare wires showing.
    tile("Snare", "#e0524b", "#992f2b", [drum(96, 76, 124, 48, "#c9ccd6", lugs=5),
                                           stroke(INK, 3, "line 54,150 138,150")])
    # Tom: deeper, green shell.
    tile("Tom", "#4fb35a", "#2c7335", [drum(96, 62, 104, 78, "#7a3fb8", lugs=3)])
    # Kick: face on, with its spurs.
    tile("Kick", "#f08a34", "#a85314", [
        stroke(INK, 12, "line 52,150 34,172"), stroke(INK, 12, "line 140,150 158,172"),
        fill(INK, "circle 96,98 96,30"), fill("#2a2540", "circle 96,98 96,37"),
        fill(WHITE, "circle 96,98 96,46"), fill("#f3ead6", "circle 96,98 96,52"),
        fill(INK, "circle 118,112 118,96"), fill("#3a3450", "circle 118,112 118,101"),
        fill(INK, "circle 96,98 96,92"),
    ])
    # Crash: a tilted cymbal, struck.
    tile("Crash", "#9b5fe0", "#613799", [
        stroke(INK, 12, "line 96,96 96,170"), stroke("#d8dde6", 5, "line 96,96 96,170"),
        stroke(INK, 10, "line 70,170 122,170"),
        ["-fill", INK, "-draw", "translate 96,92 rotate -14 ellipse 0,0 78,22 0,360"],
        ["-fill", "#ffd76a", "-draw", "translate 96,92 rotate -14 ellipse 0,0 72,17 0,360"],
        ["-fill", "#fff3bf", "-draw", "translate 90,86 rotate -14 ellipse 0,0 40,6 0,360"],
        ["-fill", INK, "-draw", "translate 96,92 rotate -14 ellipse 0,0 12,6 0,360"],
        stroke(WHITE, 6, "line 34,40 48,56"), stroke(WHITE, 6, "line 96,24 96,44"), stroke(WHITE, 6, "line 158,40 144,56"),
    ])
    # Cowbell.
    tile("Cowbell", "#f2c230", "#a57f10", [
        fill(INK, "polygon 62,52 130,52 156,150 36,150"),
        fill("#c97b2a", "polygon 68,58 124,58 148,144 44,144"),
        fill("#e8a457", "polygon 68,58 96,58 96,144 44,144"),
        fill(INK, "roundrectangle 78,34 114,58 6,6"), fill("#c97b2a", "roundrectangle 84,40 108,58 4,4"),
        fill(INK, "ellipse 96,146 56,10 0,360"), fill("#5a3410", "ellipse 96,146 48,6 0,360"),
    ])
    # A gold record.
    tile("Gold", "#262034", "#120e1c", [
        fill("#7a5a10", "circle 96,96 96,26"), fill("#ffcf3f", "circle 96,96 96,31"),
        stroke("#c99a1e", 3, "circle 96,96 96,42"), stroke("#c99a1e", 3, "circle 96,96 96,52"), stroke("#c99a1e", 3, "circle 96,96 96,62"),
        fill("#fff3bf", "polygon 96,96 60,40 78,34"), fill("#fff3bf", "polygon 96,96 132,152 114,158"),
        fill("#e0524b", "circle 96,96 96,74"), fill(INK, "circle 96,96 96,91"),
    ])
    # Wild: a star, and the word.
    star = "polygon 96,22 114,70 166,70 124,102 140,152 96,122 52,152 68,102 26,70 78,70"
    tile("Wild", "#ff4fa3", "#a81e63", [
        stroke(INK, 12, star, fill=INK), fill("#fff36b", star),
    ], extra=["-font", MARKER, "-pointsize", "42", "-gravity", "South", "-stroke", INK, "-strokewidth", "8", "-fill", INK, "-annotate", "+0+14", "WILD",
              "-stroke", "none", "-fill", WHITE, "-annotate", "+0+14", "WILD"])


def textures():
    os.makedirs(TEXTURES, exist_ok=True)
    order = ["Gold", "Kick", "Wild", "Snare", "Crash"]
    row = []
    for i, name in enumerate(order):
        row += ["(", os.path.join(SYMBOLS, name + ".png"), "-resize", "150x150", ")", "-gravity", "NorthWest", "-geometry", f"+{48 + i * 158}+250", "-composite"]
    # The screen while nobody is at it: the name, a row of symbols, the come-on. 4:3, as the screen is.
    magick(["-size", "880x660", "gradient:#2a1450-#0d0a1c", *row,
            "-gravity", "North", "-font", MARKER, "-pointsize", "116", "-fill", "#1b1630", "-annotate", "+6+56", "DRUM ROLL",
            "-fill", "#ffd23f", "-annotate", "+0+50", "DRUM ROLL",
            "-font", BOLD, "-pointsize", "33", "-fill", "#ff6fb5", "-annotate", "+0+440", "THREE TOUCHING POP · COMBOS MULTIPLY",
            "-pointsize", "54", "-fill", "#fff8ea", "-annotate", "+0+530", "STAKE THE BAND FUND"],
           os.path.join(TEXTURES, "SlotAttract.png"))
    # The marquee over the screen: lit from behind.
    magick(["-size", "768x192", "gradient:#ff5a36-#c2185b",
            "-fill", "none", "-stroke", "#ffd23f", "-strokewidth", "10", "-draw", "roundrectangle 10,10 757,181 30,30", "-stroke", "none",
            "-gravity", "Center", "-font", MARKER, "-pointsize", "100", "-fill", "#3a0a22", "-annotate", "+5+7", "DRUM ROLL",
            "-fill", "#fff36b", "-annotate", "+0+2", "DRUM ROLL"],
           os.path.join(TEXTURES, "SlotMarquee.png"))
    # The cabinet's side: stripes and a big star, a little worn.
    star = "polygon 256,300 300,420 428,420 326,498 364,620 256,548 148,620 186,498 84,420 212,420"
    magick(["-size", "512x1024", "xc:#2b1a4a",
            "-fill", "#ff4fa3", "-draw", "polygon 0,120 512,0 512,90 0,210", "-fill", "#ffd23f", "-draw", "polygon 0,230 512,110 512,160 0,280",
            "-fill", "#38c6c0", "-draw", "polygon 0,780 512,900 512,960 0,840",
            "-fill", "#1b1630", "-draw", star.replace("256,300", "262,308"), "-fill", "#fff36b", "-draw", star,
            "-gravity", "South", "-font", MARKER, "-pointsize", "70", "-fill", "#fff8ea", "-annotate", "+0+60", "25¢ A ROLL",
            "-attenuate", "0.25", "+noise", "Gaussian"],
           os.path.join(TEXTURES, "SlotSide.png"))


def ffmpeg(expr, seconds, name, chain="anull"):
    path = os.path.join(SOUNDS, name + ".wav")
    cmd = ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "lavfi", "-i", f"aevalsrc='{expr}':d={seconds}:s={RATE}",
           "-af", f"{chain},afade=t=out:st={max(seconds - 0.02, 0):.3f}:d=0.02", "-ac", "1", "-ar", str(RATE), "-c:a", "pcm_s16le",
           "-map_metadata", "-1", "-fflags", "+bitexact", "-flags:a", "+bitexact", path]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit(f"ffmpeg failed: {' '.join(cmd)}\n{r.stderr}")
    print("wrote", os.path.relpath(path, ROOT))


def note(freq, start, length, level=0.3, decay=6.0):
    """A plucked tone starting at start: a sine and its octave, dying away."""
    t = f"(t-{start})"
    return (f"{level}*gte(t,{start})*lt(t,{start + length})*exp(-{decay}*{t})"
            f"*(sin(2*PI*{freq}*{t})+0.35*sin(2*PI*{freq * 2}*{t}))")


def sounds():
    os.makedirs(SOUNDS, exist_ok=True)
    # Spin: the lever's clunk, then the reels' whirr falling away.
    ffmpeg("0.5*exp(-60*t)*sin(2*PI*90*t)+0.18*sin(2*PI*(520-900*t)*t)*exp(-7*t)*gte(t,0.03)+0.1*(random(0)*2-1)*exp(-30*t)", 0.32, "Spin")
    # Land: a symbol hitting the floor of its column.
    ffmpeg("0.6*exp(-55*t)*sin(2*PI*(150-300*t)*t)+0.12*(random(0)*2-1)*exp(-120*t)", 0.11, "Land")
    # Win: a bright bell (played higher with each cascade).
    ffmpeg("exp(-9*t)*(0.32*sin(2*PI*784*t)+0.2*sin(2*PI*1568*t)+0.12*sin(2*PI*2352*t)+0.08*sin(2*PI*1176*t))", 0.42, "Win")
    # Pop: the paying symbols going.
    ffmpeg("0.4*exp(-28*t)*sin(2*PI*(380+2600*t)*t)", 0.12, "Pop")
    # Cowbell: two detuned square-ish tones, as the drum machines made it.
    ffmpeg("exp(-13*t)*(0.22*(2*gt(sin(2*PI*540*t),0)-1)+0.2*(2*gt(sin(2*PI*800*t),0)-1))", 0.3, "Cowbell", chain="bandpass=f=900:w=1400,volume=1.6")
    # Solo: a run up into a held note.
    ffmpeg("+".join([note(523.25, 0.0, 0.14), note(659.25, 0.1, 0.14), note(783.99, 0.2, 0.14), note(1046.5, 0.3, 0.5, 0.34, 3.5)]), 0.85, "Solo")
    # Big: a fanfare for a big win.
    ffmpeg("+".join([note(523.25, 0.0, 0.2), note(523.25, 0.16, 0.14), note(659.25, 0.3, 0.2), note(783.99, 0.44, 0.2),
                     note(1046.5, 0.6, 0.7, 0.3, 3.0), note(1318.5, 0.6, 0.7, 0.18, 3.0)]), 1.3, "Big")
    # Double: called it.
    ffmpeg("+".join([note(659.25, 0.0, 0.12), note(987.77, 0.1, 0.3, 0.32, 5.0)]), 0.4, "Double")
    # Lose: a sad trombone's first two notes.
    ffmpeg("0.3*lt(t,0.2)*sin(2*PI*233*t)*(0.6+0.4*sin(2*PI*466*t))+0.3*gte(t,0.2)*exp(-4*(t-0.2))*sin(2*PI*(196-40*(t-0.2))*t)", 0.6, "Lose", chain="lowpass=f=1800")
    # Click: a button.
    ffmpeg("0.4*exp(-140*t)*sin(2*PI*1200*t)", 0.05, "Click")


def main():
    symbols()
    textures()
    sounds()


if __name__ == "__main__":
    main()
