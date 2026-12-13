#!/usr/bin/env python3
"""
lxr_snd_to_lxkick.py - turn the kick (drum voice 1) of LXR-02 kit files
(*.SND) into lxkick presets (*.lxkick).

Part of lxkick by byte. SPDX-License-Identifier: GPL-3.0-only

Kit file layout (presetManager.c of the LXR firmware): 8 bytes kit name,
then one byte per sound parameter, in the order of enum ParamEnums
(Parameters.h): byte 8 + n holds parameter n.

usage: lxr_snd_to_lxkick.py OUTPUT_DIR FILE.SND [FILE.SND ...]
"""
import os, re, sys

# lxkick symbol -> (LXR parameter number, highest value)
PARAMS = [
    ("coarse", 8, 127), ("fine", 9, 127), ("osc_wave", 1, 5), ("pwm", 228, 127),
    ("attack", 49, 127), ("decay", 50, 127), ("amp_slope", 62, 127),
    ("pitch_decay", 70, 127), ("pitch_slope", 78, 127), ("mod_amount", 74, 127),
    ("vel_dest", 149, None), ("vel_amount", 143, 127), ("vel_vol", 137, 1),
    ("fm_amount", 82, 127), ("fm_freq", 83, 127), ("mod_wave", 20, 5), ("fm_mode", 134, 1),
    ("trans_wave", 203, 13), ("trans_vol", 197, 127), ("trans_freq", 209, 127),
    ("filter_freq", 37, 127), ("filter_reso", 43, 127), ("filter_type", 191, 7), ("filter_drive", 128, 127),
    ("lfo_freq", 115, 127), ("lfo_sync", 179, 11), ("lfo_amount", 121, 127), ("lfo_wave", 155, 7),
    ("lfo_retrig", 173, None), ("lfo_offset", 185, 127), ("lfo_target", 167, None),
    ("volume", 88, 127), ("pan", 94, 127), ("sample_rate", 108, 127), ("drive", 102, 127),
]

def target_to_lxkick(t):
    """modTargets[] index of the firmware (Cc2Text.c, voice 1 = 2..39) ->
       lxkick target index (kick_params.c), 0 = off"""
    if 2 <= t <= 11:  return t - 1          # Coarse .. P.Amt
    if 13 <= t <= 35: return t - 2          # V.Amt .. Drive (12 = velocity destination)
    return 0                                # other voices, FX, none

def convert(data):
    if len(data) < 8 + 230:
        raise ValueError("file too short for an LXR kit (%d bytes)" % len(data))
    name = data[:8].split(b"\0")[0].decode("latin-1").strip() or "LXR kit"
    par = lambda n: data[8 + n] if 8 + n < len(data) else 0
    out = {}
    for sym, n, mx in PARAMS:
        v = par(n)
        if sym == "vel_dest":
            v = target_to_lxkick(v)
        elif sym == "lfo_target":
            # the target number alone decides the voice; keep it only on the kick
            v = target_to_lxkick(v)
        elif sym == "lfo_retrig":
            v = 1 if v == 1 else 0          # retriggered by voice 1 = the kick
        elif sym in ("vel_vol", "fm_mode"):
            v = 1 if v else 0
        else:
            v = min(v, mx)
        out[sym] = v
    return name, out

def safe(name):
    return re.sub(r'[\\/:*?"<>|]', "_", name).strip() or "LXR kit"

def main():
    if len(sys.argv) < 3:
        print(__doc__); return 1
    outdir = sys.argv[1]
    os.makedirs(outdir, exist_ok=True)
    used = set()
    for path in sys.argv[2:]:
        try:
            name, vals = convert(open(path, "rb").read())
        except Exception as e:
            print("skipped %s: %s" % (path, e)); continue
        base = safe(name); fn = base; k = 2
        while fn.lower() in used:
            fn = "%s %d" % (base, k); k += 1
        used.add(fn.lower())
        with open(os.path.join(outdir, fn + ".lxkick"), "w", newline="\n") as f:
            f.write("lxkick-preset 1\n")
            for sym, _, _ in PARAMS:
                f.write("%s=%d\n" % (sym, vals[sym]))
        print("%-30s -> %s.lxkick" % (os.path.basename(path), fn))
    return 0

if __name__ == "__main__":
    sys.exit(main())
