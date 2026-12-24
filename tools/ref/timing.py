"""timing.py TIMING.BIN: what the reference's timing log (reference/oo2ref_timing.c) says about pacing the host.

The port times each sound in game tics (the owner's decision on #6, 2026-12-23, "1a"; docs/w1-host-plan.md,
section 3): a sound asked for in a demo step whose tic is T (lasttimecount) starts on tic T + 1 and plays 2 samples
a tic, so a sound of len samples is over once TimeCount >= T + 1 + ceil(len/2), and playing while
TimeCount < T + 1 + ceil(len/2). The logic sees TimeCount at a step's tic (4 tics a step). This replays the log's
sounds by that rule and compares, at every point where the
logic reads the sound (UpdateFace, and SD_PlaySound's priority check), what the model says is playing with what the
reference found. It prints, per demo, the steps' lateness and drawing times, and for each chaingun pickup sound
(GETGATLINGSND) where it started and ended, in the reference and in the model, and how far its end was from the
nearest UpdateFace on either side.

The logic reads the sound in one place a demo reaches: UpdateFace's look for GETGATLINGSND, before its two US_RndT
calls. (ClipMove's "if (!SD_SoundPlaying ())" only starts HITWALLSND; PlaySoundLocGlobal's use of SD_PlaySound's
answer only places a sound; MM_SortMem's only locks memory; SD_WaitSoundDone and WL_INTER's waits are outside a
demo's steps.) Exits 1 if the rule and the reference disagree on what UpdateFace finds, or on a priority decision
that involves the chaingun's sound; the other priority decisions, which only decide what is heard, are listed as
"heard only". Standard library only.
"""
import struct
import sys

GETGATLINGSND = 38      # AUDIOWL6.H
STEP = 40               # interrupts a step: DEMOTICS (4) tics of 10 interrupts (700 Hz, AdLib music on)
TICS = 4                # tics a step (DEMOTICS)


def records(path):
    data = open(path, "rb").read()
    if len(data) % 10:
        sys.exit("timing: %s is not whole records" % path)
    demo = None
    last = None
    t = 0
    for i in range(0, len(data), 10):
        typ, h, a, b, c = struct.unpack_from("<5H", data, i)
        typ = chr(typ)
        if last is None:
            t = h
        else:
            t += (h - last) & 0xFFFF         # HackCount is 16 bits; records come at least once a step
        last = h
        if typ == "B":
            demo = a
        yield demo, typ, t, a, b, c


def split(path):
    demos = {}
    for demo, typ, t, a, b, c in records(path):
        if demo is None:
            sys.exit("timing: a record before the first demo")
        demos.setdefault(demo, []).append((typ, t, a, b, c))
    return demos


def analyse(demo, recs):
    """Replays one demo; returns (problems, report lines)."""
    out = []
    problems = []
    notes = []
    lengths = {}                         # sound -> length in samples, from the starts the log saw
    for i, (typ, t, a, b, c) in enumerate(recs):
        if typ == "L" and i and recs[i - 1][0] == "P":
            lengths.setdefault(recs[i - 1][2] & 0xFF, b | (c << 16))

    step = 0                             # the step whose logic is running (0: before the first wait)
    steps = []                           # per step: [start, draw end, lateness]
    model = None                         # (sound, priority, end tic) of the model's AdLib sound
    actual = None                        # (sound, start, step) of the reference's chaingun sound
    gat = []                             # the chaingun sounds: dicts
    flushes = 0
    lastu = {}                           # time of the last U record with a given verdict, in this sound

    def mplaying(mt):
        return model[0] if model and mt < model[2] else 0

    for i, (typ, t, a, b, c) in enumerate(recs):
        mt = step * TICS                 # TimeCount at this step's logic, in tics
        if typ == "F":
            flushes += 1
        elif typ == "S":
            step += 1
            steps.append([t, None, a if a < 0x8000 else a - 0x10000])
        elif typ == "D":
            if steps:
                steps[-1][1] = t
        elif typ == "E":
            if a == GETGATLINGSND and gat and gat[-1]["end"] is None:
                gat[-1]["end"] = t
                gat[-1]["how"] = "ran out"
        elif typ == "P":
            sound, before = a & 0xFF, a >> 8
            digi, prio = bool(b & 0x8000), b & 0x7FFF
            started = i + 1 < len(recs) and recs[i + 1][0] == "L"
            mb = mplaying(mt)
            # Only the chaingun's sound reaches the logic (UpdateFace); a priority decision about any other sound
            # decides only what is heard, and is noted, not failed.
            seen = problems if GETGATLINGSND in (sound, before, mb) else notes
            if mb != before:
                seen.append("demo %d step %d: SD_PlaySound (%d) found %d playing, the model %d"
                                % (demo, step, sound, before, mb))
            mstart = not digi and prio >= (model[1] if mb else 0)
            if mstart != started:
                seen.append("demo %d step %d: SD_PlaySound (%d) %s in the reference, %s in the model"
                                % (demo, step, sound, "started" if started else "didn't start",
                                   "starts" if mstart else "doesn't"))
            if started and gat and gat[-1]["end"] is None:
                gat[-1]["end"] = t
                gat[-1]["how"] = "cut by sound %d" % sound
            if mstart:
                if sound not in lengths:
                    problems.append("demo %d step %d: sound %d's length is not in the log" % (demo, step, sound))
                model = (sound, prio, mt + 1 + (lengths.get(sound, 0) + 1) // 2)
            if started and sound == GETGATLINGSND:
                k = steps[-1][0] if steps else None
                gat.append({"step": step, "start": t, "stepstart": k, "end": None, "how": None,
                            "length": lengths.get(sound), "mstart": mt, "mend": model[2] if mstart else None,
                            "u": []})
        elif typ == "U":
            mp = mplaying(mt)
            if (a == GETGATLINGSND) != (mp == GETGATLINGSND):
                problems.append("demo %d step %d: UpdateFace found %d playing, the model %d" % (demo, step, a, mp))
            if gat:
                gat[-1]["u"].append((step, t, a == GETGATLINGSND, mp == GETGATLINGSND))

    # A step the model has the chaingun playing in must have a U record (one is logged while anything plays).
    useen = {}
    for g in gat:
        for s, _, _, _ in g["u"]:
            useen[s] = True
    for g in gat:
        if g["mend"] is None:
            continue
        for s in range(g["step"] + 1, g["step"] + 1 + (g["mend"] - g["mstart"] + TICS - 1) // TICS):
            if s <= len(steps) and s not in useen:
                problems.append("demo %d step %d: the model has the chaingun playing, and no UpdateFace logged it"
                                % (demo, s))

    late = [s[2] for s in steps]
    draws = [s[1] - s[0] for s in steps if s[1] is not None]
    nlate = sum(1 for x in late if x > 0)
    out.append("demo %d: %d steps; %d late (most %d tics); a step's logic and drawing took %d to %d interrupts "
               "(mean %.1f) of the %d a step has%s"
               % (demo, len(steps), nlate, max(late) if late else 0, min(draws), max(draws),
                  sum(draws) / len(draws), STEP, "; %d buffer flushes mid-demo" % flushes if flushes else ""))
    for g in gat:
        u38 = [t for s, t, p, _ in g["u"] if p]
        u0 = [t for s, t, p, _ in g["u"] if not p]
        delay = g["start"] - g["stepstart"] if g["stepstart"] is not None else None
        line = ("  chaingun sound at step %d: %d samples; started %s interrupts into the step, %s after %d "
                "interrupts" % (g["step"], g["length"] or 0, delay, g["how"] or "still playing",
                                (g["end"] - g["start"]) if g["end"] is not None else -1))
        if g["end"] is not None:
            before = g["end"] - max(u38) if u38 else None
            after = min(u0) - g["end"] if u0 else None
            line += ("; UpdateFace saw it %d times, its end came %s interrupts after the last and %s before the "
                     "next" % (len(u38), before, after))
        if g["mend"] is not None:
            msteps = [s for s, _, _, m in g["u"] if m]
            mrel = g["mend"] - g["mstart"]
            line += ("; the model ends it %d tics after its step's tic (%d steps of UpdateFace), %d tics from "
                     "the nearest step" % (mrel, len(msteps), min(mrel % TICS, TICS - mrel % TICS)))
        out.append(line)
    return problems, notes, out


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    demos = split(sys.argv[1])
    allp = []
    alln = []
    for d in sorted(demos):
        p, n, lines = analyse(d, demos[d])
        print("\n".join(lines))
        allp += p
        alln += n
    for n in alln:
        print("timing: (heard only) " + n)
    if sorted(demos) != [0, 1, 2, 3]:
        allp.append("the log has demos %s, not 0 to 3" % sorted(demos))
    for p in allp:
        print("timing: " + p)
    if allp:
        print("timing: the sound in game tics differs from the reference in %d places" % len(allp))
        sys.exit(1)
    print("timing: the sound in game tics agrees with the reference at every point the logic reads the sound")


if __name__ == "__main__":
    main()
